#include "geoback/loader_shapefile.h"

#include <cpl_conv.h>
#include <gdal_priv.h>
#include <ogrsf_frmts.h>
#include <mapbox/earcut.hpp>
#include <iostream>

#include <array>
#include <stdexcept>
#include <utility>

namespace geoback {

ShapeData ShapefileLoader::load(const std::string& path) {
    GDALAllRegister();

    GDALDatasetUniquePtr dataset(GDALDataset::Open(path.c_str(), GDAL_OF_VECTOR));
    if (!dataset) throw std::runtime_error("Impossible d'ouvrir : " + path);

    OGRLayer* layer = dataset->GetLayer(0);
    if (!layer) throw std::runtime_error("Aucune couche : " + path);

    OGREnvelope extent;
    if (layer->GetExtent(&extent, TRUE) != OGRERR_NONE) {
        throw std::runtime_error("Couche vide : " + path);
    }

    data_ = ShapeData{};  // repart de zéro à chaque chargement

    // Origine au centre de l'emprise (précision des float)
    data_.origin[0] = (extent.MinX + extent.MaxX) / 2.0;
    data_.origin[1] = (extent.MinY + extent.MaxY) / 2.0;
    data_.halfWidth = static_cast<float>((extent.MaxX - extent.MinX) / 2.0);
    data_.halfHeight = static_cast<float>((extent.MaxY - extent.MinY) / 2.0);


    // Système de coordonnées
    if (const OGRSpatialReference* srs = layer->GetSpatialRef()) {
        char* wkt = nullptr;
        if (srs->exportToWkt(&wkt) == OGRERR_NONE) data_.crsWkt = wkt;
        CPLFree(wkt);


        const char* name = srs->GetName();
        const char* code = srs->GetAuthorityCode(nullptr);
        std::cout << name <<" ie "<< code << "\n";

    }

    // Noms des colonnes
    OGRFeatureDefn* defn = layer->GetLayerDefn();
    const int fieldCount = defn->GetFieldCount();
    for (int i = 0; i < fieldCount; ++i) {
        data_.table.fields.emplace_back(defn->GetFieldDefn(i)->GetNameRef());
    }

    // Attributs et géométrie de chaque objet
    for (const auto& feature : *layer) {
        std::vector<std::string> row;
        row.reserve(fieldCount);
        for (int i = 0; i < fieldCount; ++i) {
            row.emplace_back(feature->IsFieldSetAndNotNull(i)
                                 ? feature->GetFieldAsString(i)
                                 : "");
        }
        data_.table.rows.push_back(std::move(row));

        // la ligne est ajoutée avant : addVertex l'utilise comme identifiant
        if (const OGRGeometry* geom = feature->GetGeometryRef()) {
            addGeometry(geom);
        }
    }

    return std::move(data_);
}

void ShapefileLoader::addGeometry(const OGRGeometry* geom) {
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
        for (const OGRGeometry* part : *geom->toGeometryCollection()) {
            addGeometry(part);
        }
        break;
    default:
        break;  // type non géré
    }
}

void ShapefileLoader::addLine(const OGRLineString* line) {
    const int n = line->getNumPoints();
    if (n < 2) return;

    for (int i = 0; i < n; ++i) {
        const auto index = addVertex(data_.lines,
                                     line->getX(i), line->getY(i), line->getZ(i));
        if (i > 0) {  // un segment = 2 indices
            data_.lines.indices.push_back(index - 1);
            data_.lines.indices.push_back(index);
        }
    }
}

void ShapefileLoader::addPolygon(const OGRPolygon* polygon) {
    std::vector<std::vector<std::array<double, 2>>> rings;
    const auto base = static_cast<std::uint32_t>(data_.polygons.vertices.size() / 3);

    // r = -1 : contour extérieur, puis les trous
    for (int r = -1; r < polygon->getNumInteriorRings(); ++r) {
        const OGRLinearRing* ring =
            r < 0 ? polygon->getExteriorRing() : polygon->getInteriorRing(r);
        if (!ring) return;

        int n = ring->getNumPoints();
        if (n > 1 && ring->get_IsClosed()) --n;  // dernier point = premier
        if (n < 3) {
            if (r < 0) return;
            continue;
        }

        rings.emplace_back();
        for (int i = 0; i < n; ++i) {
            const double x = ring->getX(i);
            const double y = ring->getY(i);
            addVertex(data_.polygons, x, y, ring->getZ(i));
            rings.back().push_back({x - data_.origin[0], y - data_.origin[1]});
        }
    }

    // Triangulation
    for (const auto i : mapbox::earcut<std::uint32_t>(rings)) {
        data_.polygons.indices.push_back(base + i);
    }
}

std::uint32_t ShapefileLoader::addVertex(Mesh& mesh, double x, double y, double z) {
    const auto index = static_cast<std::uint32_t>(mesh.vertices.size() / 3);
    mesh.vertices.push_back(static_cast<float>(x - data_.origin[0]));
    mesh.vertices.push_back(static_cast<float>(y - data_.origin[1]));
    mesh.vertices.push_back(static_cast<float>(z - data_.origin[2]));
    // l'objet en cours est la dernière ligne de la table
    mesh.featureIds.push_back(
        static_cast<std::uint32_t>(data_.table.rows.size() - 1));
    return index;
}

}  // namespace geoback
