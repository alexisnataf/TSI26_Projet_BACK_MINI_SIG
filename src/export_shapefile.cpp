#include "export_shapefile.h"

#include <cpl_conv.h>
#include <gdal_priv.h>
#include <ogrsf_frmts.h>

#include <filesystem>
#include <map>
#include <memory>
#include <stdexcept>
#include <vector>

namespace fs = std::filesystem;

namespace geoback {

namespace {

std::string makeTypedPath(const std::string& basePath,
                          const std::string& suffix,
                          bool multipleTypes) {
    if (!multipleTypes) return basePath;
    fs::path p(basePath);
    return (p.parent_path() / (p.stem().string() + suffix + p.extension().string())).string();
}

}  // namespace

void ShapefileExporter::exportToFile(const VectorData& data, const std::string& path) {
    GDALAllRegister();

    const bool hasPoints   = !data.points.indices.empty();
    const bool hasLines    = !data.lines.indices.empty();
    const bool hasPolygons = !data.polygons.indices.empty();

    const int typeCount = (hasPoints ? 1 : 0) + (hasLines ? 1 : 0) + (hasPolygons ? 1 : 0);
    if (typeCount == 0) {
        throw std::runtime_error("Aucune géométrie à exporter.");
    }

    const bool multi = (typeCount > 1);

    if (hasPoints) {
        writeLayer(data, makeTypedPath(path, "_points", multi), wkbMultiPoint25D);
    }
    if (hasLines) {
        writeLayer(data, makeTypedPath(path, "_lines", multi), wkbMultiLineString25D);
    }
    if (hasPolygons) {
        writeLayer(data, makeTypedPath(path, "_polygons", multi), wkbMultiPolygon25D);
    }
}

void ShapefileExporter::writeLayer(const VectorData& data,
                                   const std::string& outPath,
                                   OGRwkbGeometryType geomType) {
    GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("ESRI Shapefile");
    if (!driver) {
        throw std::runtime_error("Pilote ESRI Shapefile indisponible.");
    }

    // Supprimer le shapefile existant s'il existe déjà (.shp, .shx, .dbf, .prj, .cpg)
    // if (fs::exists(outPath)) {
    //     driver->Delete(outPath.c_str());
    // }

    GDALDatasetUniquePtr dataset(
        driver->Create(outPath.c_str(), 0, 0, 0, GDT_Unknown, nullptr));
    if (!dataset) {
        throw std::runtime_error("Impossible de créer : " + outPath + " (" + CPLGetLastErrorMsg() + ")");
    }

    // Restaurer le système de coordonnées depuis le WKT sauvegardé
    OGRSpatialReference srs;
    OGRSpatialReference* pSrs = nullptr;
    if (!data.crsWkt.empty() && srs.importFromWkt(data.crsWkt.c_str()) == OGRERR_NONE) {
        srs.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
        pSrs = &srs;
    }

    // Option UTF-8 pour préserver les accents dans le .dbf
    char** layerOptions = nullptr;
    layerOptions = CSLSetNameValue(layerOptions, "ENCODING", "UTF-8");

    OGRLayer* layer = dataset->CreateLayer("export", pSrs, geomType, layerOptions);
    CSLDestroy(layerOptions);

    if (!layer) {
        throw std::runtime_error("Échec de création de la couche : " + outPath);
    }

    // Création des champs attributaires
    for (const auto& fieldName : data.table.fields) {
        OGRFieldDefn fieldDefn(fieldName.c_str(), OFTString);
        fieldDefn.SetWidth(254);
        if (layer->CreateField(&fieldDefn) != OGRERR_NONE) {
            throw std::runtime_error("Échec de création du champ : " + fieldName);
        }
    }

    // Regrouper les géométries par featureId
    std::map<std::uint32_t, std::unique_ptr<OGRGeometryCollection>> geomsByFeature;

    auto getVertex = [&](const Mesh& mesh, std::uint32_t idx) -> OGRPoint {
        const double x = static_cast<double>(mesh.vertices[idx * 3 + 0]) + data.origin[0];
        const double y = static_cast<double>(mesh.vertices[idx * 3 + 1]) + data.origin[1];
        const double z = static_cast<double>(mesh.vertices[idx * 3 + 2]) + data.origin[2];
        return OGRPoint(x, y, z);
    };

    if (geomType == wkbMultiPoint25D) {
        for (std::uint32_t idx : data.points.indices) {
            const std::uint32_t fid = data.points.featureIds[idx];
            auto& coll = geomsByFeature[fid];
            if (!coll) coll = std::make_unique<OGRMultiPoint>();

            OGRPoint pt = getVertex(data.points, idx);
            coll->addGeometry(&pt);
        }
    } else if (geomType == wkbMultiLineString25D) {
        for (std::size_t i = 0; i + 1 < data.lines.indices.size(); i += 2) {
            const std::uint32_t i0 = data.lines.indices[i];
            const std::uint32_t i1 = data.lines.indices[i + 1];
            const std::uint32_t fid = data.lines.featureIds[i0];

            auto& coll = geomsByFeature[fid];
            if (!coll) coll = std::make_unique<OGRMultiLineString>();

            OGRLineString seg;
            OGRPoint p0 = getVertex(data.lines, i0);
            OGRPoint p1 = getVertex(data.lines, i1);
            seg.addPoint(&p0);
            seg.addPoint(&p1);
            coll->addGeometry(&seg);
        }
    } else if (geomType == wkbMultiPolygon25D) {
        for (std::size_t i = 0; i + 2 < data.polygons.indices.size(); i += 3) {
            const std::uint32_t i0 = data.polygons.indices[i];
            const std::uint32_t i1 = data.polygons.indices[i + 1];
            const std::uint32_t i2 = data.polygons.indices[i + 2];
            const std::uint32_t fid = data.polygons.featureIds[i0];

            auto& coll = geomsByFeature[fid];
            if (!coll) coll = std::make_unique<OGRMultiPolygon>();

            OGRLinearRing ring;
            OGRPoint p0 = getVertex(data.polygons, i0);
            OGRPoint p1 = getVertex(data.polygons, i1);
            OGRPoint p2 = getVertex(data.polygons, i2);
            ring.addPoint(&p0);
            ring.addPoint(&p1);
            ring.addPoint(&p2);
            ring.addPoint(&p0);  // fermeture obligatoire de l'anneau

            OGRPolygon poly;
            poly.addRing(&ring);
            coll->addGeometry(&poly);
        }
    }

    // Écriture des features dans la couche
    const int fieldCount = static_cast<int>(data.table.fields.size());

    for (auto& [fid, geom] : geomsByFeature) {
        OGRFeatureUniquePtr feature(OGRFeature::CreateFeature(layer->GetLayerDefn()));

        if (fid < data.table.rows.size()) {
            const auto& row = data.table.rows[fid];
            for (int col = 0; col < fieldCount && col < static_cast<int>(row.size()); ++col) {
                if (!row[col].empty()) {
                    feature->SetField(col, row[col].c_str());
                }
            }
        }


        OGRGeometry* finalGeom = geom.get();
        OGRGeometryUniquePtr merged;
        if (geomType == wkbMultiPolygon25D) {
            merged.reset(geom->UnionCascaded());
            if (merged && !merged->IsEmpty()) {
                finalGeom = merged.get();
            }
        }

        feature->SetGeometry(finalGeom);



        if (layer->CreateFeature(feature.get()) != OGRERR_NONE) {
            throw std::runtime_error("Échec d'écriture d'une entité dans : " + outPath);
        }
    }

    // Fermeture
    dataset.reset();
}

}  // namespace geoback
