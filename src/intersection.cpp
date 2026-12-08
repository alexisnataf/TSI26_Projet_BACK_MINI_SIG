#include "../include/geoback/intersection.h"

#include "common/gdal_utils.h"
#include "geoback/error.h"
#include "vector/vector_loader.h"

#include <cpl_string.h>
#include <ogrsf_frmts.h>

#include <filesystem>
#include <vector>

namespace fs = std::filesystem;

namespace geoback {

namespace {

const char* const kParts[] = {".shp"};

using Geometries = std::vector<OGRGeometryUniquePtr>;  // une géométrie par ligne de table

// Sommet recentré (float) -> point en coordonnées réelles (double).
OGRPoint toPoint(const VectorData& d, const Mesh& mesh, std::uint32_t i) {
    return OGRPoint(d.origin[0] + mesh.vertices[3 * i], d.origin[1] + mesh.vertices[3 * i + 1]);
}

// Dimension de la couche : 2 = polygones, 1 = lignes, 0 = points.
int dimensionOf(const VectorData& d) {
    if (!d.polygons.empty()) return 2;
    if (!d.lines.empty()) return 1;
    return 0;
}

// Reconstruit les géométries à partir des maillages renvoyés par VectorLoader.
Geometries rebuild(const VectorData& d) {
    const int dim = dimensionOf(d);
    const Mesh& mesh = dim == 2 ? d.polygons : dim == 1 ? d.lines : d.points;
    const std::size_t step = static_cast<std::size_t>(dim) + 1;  // indices par primitive

    std::vector<OGRGeometryCollection*> parts(d.table.rows.size(), nullptr);
    Geometries owners(d.table.rows.size());
    for (std::size_t k = 0; k + step <= mesh.indices.size(); k += step) {
        const std::uint32_t row = mesh.featureIds[mesh.indices[k]];
        if (!parts[row]) {
            if (dim == 2) parts[row] = new OGRMultiPolygon();
            else if (dim == 1) parts[row] = new OGRMultiLineString();
            else parts[row] = new OGRMultiPoint();
            owners[row].reset(parts[row]);
        }
        if (dim == 2) {  // un triangle
            OGRLinearRing ring;
            for (std::size_t c = 0; c < 3; ++c) {
                const OGRPoint p = toPoint(d, mesh, mesh.indices[k + c]);
                ring.addPoint(p.getX(), p.getY());
            }
            ring.closeRings();
            OGRPolygon triangle;
            triangle.addRing(&ring);
            parts[row]->addGeometry(&triangle);
        } else if (dim == 1) {  // un segment
            OGRLineString segment;
            for (std::size_t c = 0; c < 2; ++c) {
                const OGRPoint p = toPoint(d, mesh, mesh.indices[k + c]);
                segment.addPoint(p.getX(), p.getY());
            }
            parts[row]->addGeometry(&segment);
        } else {
            const OGRPoint p = toPoint(d, mesh, mesh.indices[k]);
            parts[row]->addGeometry(&p);
        }
    }

    // Recolle les triangles d'un même objet pour retrouver ses polygones.
    if (dim == 2) {
        for (auto& geom : owners) {
            if (!geom) continue;
            geom.reset(geom->toMultiPolygon()->UnionCascaded());
            if (!geom) throw Error("Impossible de reconstruire un polygone (GEOS)");
        }
    }
    return owners;
}

// Ne garde que les morceaux de la bonne dimension (ex. pas le simple contact par un bord).
void collect(const OGRGeometry& geom, int dim, OGRGeometryCollection& out) {
    const OGRwkbGeometryType type = wkbFlatten(geom.getGeometryType());
    if (type == wkbMultiPoint || type == wkbMultiLineString || type == wkbMultiPolygon ||
        type == wkbGeometryCollection) {
        for (const OGRGeometry* part : *geom.toGeometryCollection()) collect(*part, dim, out);
    } else if (!geom.IsEmpty() && geom.getDimension() == dim) {
        out.addGeometry(&geom);
    }
}

// Ajoute les colonnes d'une table, avec un préfixe.
void addFields(OGRLayer& layer, const AttributeTable& table, const std::string& prefix) {
    for (const std::string& name : table.fields) {
        OGRFieldDefn field((prefix + name).c_str(), OFTString);
        field.SetWidth(254);
        if (layer.CreateField(&field) != OGRERR_NONE) {
            throw Error("Création de la colonne impossible : " + prefix + name);
        }
    }
}

}  // namespace

void Intersection::compute(const SourceDescriptor& input, const SourceDescriptor& mask,
                           const std::string& outPath) {
    if (fs::path(outPath).extension() != ".shp") {
        throw Error("Le fichier de sortie doit finir par .shp");
    }
    for (const char* ext : kParts) {  // jamais d'écrasement
        if (fs::exists(fs::path(outPath).replace_extension(ext))) {
            throw Error("Le fichier de sortie existe déjà : " + outPath);
        }
    }

    // Lecture des deux couches avec le chargeur existant.
    const VectorData a = VectorLoader().load(input.location, input.layerName);
    const VectorData b = VectorLoader().load(mask.location, mask.layerName);

    if (b.polygons.empty()) throw Error("La deuxième couche doit être une couche de polygones");

    OGRSpatialReference srsA, srsB;
    if (a.crsWkt.empty() || b.crsWkt.empty() ||
        srsA.importFromWkt(a.crsWkt.c_str()) != OGRERR_NONE ||
        srsB.importFromWkt(b.crsWkt.c_str()) != OGRERR_NONE || !srsA.IsSame(&srsB)) {
        throw Error("Les deux couches doivent avoir le même système de coordonnées (.prj)");
    }

    try {
        write(a, b, outPath);
    } catch (...) {  // aucun fichier à moitié écrit
        for (const char* ext : kParts) {
            std::error_code ignored;
            fs::remove(fs::path(outPath).replace_extension(ext), ignored);
        }
        throw;
    }
}

void Intersection::write(const VectorData& a, const VectorData& b, const std::string& outPath) {
    const int dim = dimensionOf(a);
    const Geometries geomsA = rebuild(a);
    const Geometries geomsB = rebuild(b);

    bool multiPoint = false;
    if (dim == 0) {
        for (const auto& g : geomsA) {
            if (g && g->toMultiPoint()->getNumGeometries() > 1) multiPoint = true;
        }
    }
    const OGRwkbGeometryType type = dim == 2 ? wkbPolygon
                                  : dim == 1 ? wkbLineString
                                  : multiPoint ? wkbMultiPoint : wkbPoint;

    ensureGdalRegistered();
    GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("ESRI Shapefile");
    if (!driver) throw Error("Pilote shapefile indisponible");
    GDALDatasetUniquePtr out(driver->Create(outPath.c_str(), 0, 0, 0, GDT_Unknown, nullptr));
    if (!out) throw Error("Création impossible : " + outPath);

    OGRSpatialReference srs;
    srs.importFromWkt(a.crsWkt.c_str());
    CPLStringList options;
    options.SetNameValue("ENCODING", "UTF-8");
    OGRLayer* layer = out->CreateLayer(fs::path(outPath).stem().string().c_str(), &srs, type,
                                       options.List());
    if (!layer) throw Error("Création de la couche impossible : " + outPath);
    addFields(*layer, a.table, "a_");
    addFields(*layer, b.table, "b_");

    std::size_t written = 0;
    for (std::size_t i = 0; i < geomsA.size(); ++i) {
        for (std::size_t j = 0; j < geomsB.size(); ++j) {
            if (!geomsA[i] || !geomsB[j] || !geomsA[i]->Intersects(geomsB[j].get())) continue;

            const OGRGeometryUniquePtr cut(geomsA[i]->Intersection(geomsB[j].get()));
            if (!cut) throw Error("Intersection impossible : " + lastGdalError("erreur GEOS"));

            OGRGeometryUniquePtr result;
            OGRGeometryCollection* container = nullptr;
            if (dim == 2) container = new OGRMultiPolygon();
            else if (dim == 1) container = new OGRMultiLineString();
            else container = new OGRMultiPoint();
            result.reset(container);
            collect(*cut, dim, *container);
            if (container->getNumGeometries() == 0) continue;
            if (container->getNumGeometries() == 1) {
                result.reset(container->getGeometryRef(0)->clone());
            }

            OGRFeatureUniquePtr feature(OGRFeature::CreateFeature(layer->GetLayerDefn()));
            feature->SetGeometry(result.get());
            int field = 0;
            for (const std::string& value : a.table.rows[i]) {
                feature->SetField(field++, value.c_str());
            }
            for (const std::string& value : b.table.rows[j]) {
                feature->SetField(field++, value.c_str());
            }
            if (layer->CreateFeature(feature.get()) != OGRERR_NONE) {
                throw Error("Écriture impossible : " + outPath);
            }
            ++written;
        }
    }
    if (written == 0) throw Error("Les deux couches ne se croisent pas : résultat vide");
    if (out->FlushCache() != CE_None) throw Error("Écriture impossible : " + outPath);
}

}  // namespace geoback