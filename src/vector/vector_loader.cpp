#include "vector/vector_loader.h"

#include "common/gdal_utils.h"
#include "geoback/error.h"

#include <cpl_conv.h>
#include <cpl_string.h>
#include <ogrsf_frmts.h>

#include "mapbox/earcut.hpp"

#include <array>
#include <utility>

namespace geoback {

VectorData VectorLoader::load(const std::string& path, const std::string& layerName) {
    GDALDatasetUniquePtr dataset = openVectorDataset(path);
    if (!dataset) {
        throw SourceError("Impossible d'ouvrir : " + path + " (" +
                          lastGdalError("fichier introuvable ou format non reconnu") + ")");
    }

    OGRLayer* layer = layerName.empty() ? dataset->GetLayer(0)
                                        : dataset->GetLayerByName(layerName.c_str());
    if (!layer) {
        throw SourceError(layerName.empty() ? "Aucune couche vectorielle : " + path
                                            : "Couche « " + layerName + " » absente de : " + path);
    }
    const OGRSpatialReference* source = layer->GetSpatialRef();
    if (!source) {
        return load(*layer, path);
    }

    OGRSpatialReference lambert93;
    if (lambert93.importFromEPSG(2154) != OGRERR_NONE) {
        throw SourceError("Impossible de définir le Lambert-93 pour : " + path);
    }
    lambert93.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
    if (source->IsSame(&lambert93)) {
        return load(*layer, path);
    }

    // Reprojette les géométries avant le calcul de l'emprise et de l'origine.
    CPLStringList args;
    args.AddString("-f");
    args.AddString("Memory");
    args.AddString("-t_srs");
    args.AddString("EPSG:2154");
    args.AddString(layer->GetName());
    GDALDatasetUniquePtr projected = translateVectorToMemory(*dataset, args);
    OGRLayer* projectedLayer = projected ? projected->GetLayer(0) : nullptr;
    if (!projectedLayer) {
        throw SourceError("Reprojection en Lambert-93 impossible : " + path + " (" +
                          lastGdalError("couche illisible") + ")");
    }
    return load(*projectedLayer, path);
}

VectorData VectorLoader::load(OGRLayer& layer, const std::string& sourceName) {
    OGREnvelope env;
    if (layer.GetExtent(&env, TRUE) != OGRERR_NONE) {
        throw SourceError("Couche vide : " + sourceName);
    }

    data_ = VectorData{};  // repart de zéro à chaque chargement

    // Origine au centre de l'emprise (précision des float)
    data_.origin[0] = (env.MinX + env.MaxX) / 2.0;
    data_.origin[1] = (env.MinY + env.MaxY) / 2.0;
    data_.halfWidth = static_cast<float>((env.MaxX - env.MinX) / 2.0);
    data_.halfHeight = static_cast<float>((env.MaxY - env.MinY) / 2.0);
    data_.extent[0] = env.MinX;
    data_.extent[1] = env.MinY;
    data_.extent[2] = env.MaxX;
    data_.extent[3] = env.MaxY;

    // Système de coordonnées
    if (const OGRSpatialReference* srs = layer.GetSpatialRef()) {
        char* wkt = nullptr;
        if (srs->exportToWkt(&wkt) == OGRERR_NONE && wkt) data_.crsWkt = wkt;
        CPLFree(wkt);
    }

    // Noms des colonnes
    OGRFeatureDefn* defn = layer.GetLayerDefn();
    const int fieldCount = defn->GetFieldCount();
    for (int i = 0; i < fieldCount; ++i) {
        data_.table.fields.emplace_back(defn->GetFieldDefn(i)->GetNameRef());
    }

    // Attributs et géométrie de chaque objet
    layer.ResetReading();
    for (const auto& feature : layer) {
        std::vector<std::string> row;
        row.reserve(fieldCount);
        for (int i = 0; i < fieldCount; ++i) {
            row.emplace_back(feature->IsFieldSetAndNotNull(i) ? feature->GetFieldAsString(i) : "");
        }
        data_.table.rows.push_back(std::move(row));

        // la ligne est ajoutée avant : addVertex l'utilise comme identifiant
        if (const OGRGeometry* geom = feature->GetGeometryRef()) {
            addGeometry(geom);
        }
    }

    // Un shapefile vide a quand même une emprise valide dans son en-tête :
    // GetExtent ne suffit pas, on vérifie qu'au moins un objet a été lu.
    if (data_.table.rows.empty()) {
        throw SourceError("Couche vide : " + sourceName);
    }

    return std::move(data_);
}

void VectorLoader::addGeometry(const OGRGeometry* geom) {
    switch (wkbFlatten(geom->getGeometryType())) {
    case wkbPoint: {
        const OGRPoint* p = geom->toPoint();
        if (!p->IsEmpty()) {
            data_.points.indices.push_back(
                addVertex(data_.points, p->getX(), p->getY(), p->getZ()));
        }
        break;
    }
    case wkbLineString:
        addLine(geom->toLineString());
        break;
    case wkbPolygon:
        addPolygon(geom->toPolygon());
        break;
    case wkbMultiPoint:
    case wkbMultiLineString:
    case wkbMultiPolygon:
    case wkbGeometryCollection:
        // chaque partie est rattachée au même objet (la dernière ligne de la table)
        for (const OGRGeometry* part : *geom->toGeometryCollection()) {
            addGeometry(part);
        }
        break;
    default:
        break;  // type non géré (courbes, TIN...) : ignoré
    }
}

void VectorLoader::addLine(const OGRLineString* line) {
    const int n = line->getNumPoints();
    if (n < 2) return;

    for (int i = 0; i < n; ++i) {
        const auto index = addVertex(data_.lines, line->getX(i), line->getY(i), line->getZ(i));
        if (i > 0) {  // un segment = 2 indices
            data_.lines.indices.push_back(index - 1);
            data_.lines.indices.push_back(index);
        }
    }
}

void VectorLoader::addPolygon(const OGRPolygon* polygon) {
    std::vector<std::vector<std::array<double, 2>>> rings;
    const auto base = static_cast<std::uint32_t>(data_.polygons.vertices.size() / 3);

    // r = -1 : contour extérieur, puis les trous
    for (int r = -1; r < polygon->getNumInteriorRings(); ++r) {
        const OGRLinearRing* ring = r < 0 ? polygon->getExteriorRing() : polygon->getInteriorRing(r);
        if (!ring) return;

        int n = ring->getNumPoints();
        if (n > 1 && ring->get_IsClosed()) --n;  // dernier point = premier
        if (n < 3) {
            if (r < 0) return;  // contour extérieur invalide : polygone ignoré
            continue;           // trou invalide : ignoré
        }

        rings.emplace_back();
        for (int i = 0; i < n; ++i) {
            const double x = ring->getX(i);
            const double y = ring->getY(i);
            addVertex(data_.polygons, x, y, ring->getZ(i));
            rings.back().push_back({x - data_.origin[0], y - data_.origin[1]});
        }
    }

    // Triangulation : earcut numérote à partir de 0, on décale du premier sommet du polygone
    for (const auto i : mapbox::earcut<std::uint32_t>(rings)) {
        data_.polygons.indices.push_back(base + i);
    }
}

std::uint32_t VectorLoader::addVertex(Mesh& mesh, double x, double y, double z) {
    const auto index = static_cast<std::uint32_t>(mesh.vertices.size() / 3);
    mesh.vertices.push_back(static_cast<float>(x - data_.origin[0]));
    mesh.vertices.push_back(static_cast<float>(y - data_.origin[1]));
    mesh.vertices.push_back(static_cast<float>(z - data_.origin[2]));
    // l'objet en cours est la dernière ligne de la table
    mesh.featureIds.push_back(static_cast<std::uint32_t>(data_.table.rows.size() - 1));
    return index;
}

}  // namespace geoback
