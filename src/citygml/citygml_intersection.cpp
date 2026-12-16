#include "citygml/citygml_intersection.h"

#include "citygml/citygml_loader.h"
#include "common/gdal_utils.h"
#include "geoback/error.h"

#include <ogrsf_frmts.h>

#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <memory>
#include <vector>

namespace geoback {
namespace {

OGRPolygon makeTriangle(const VectorData& data, const Mesh& mesh,
                        const std::uint32_t v0, const std::uint32_t v1,
                        const std::uint32_t v2) {
    OGRLinearRing ring;
    for (const std::uint32_t vertex : {v0, v1, v2}) {
        const std::size_t offset = static_cast<std::size_t>(vertex) * 3;
        ring.addPoint(data.origin[0] + mesh.vertices[offset],
                      data.origin[1] + mesh.vertices[offset + 1],
                      data.origin[2] + mesh.vertices[offset + 2]);
    }
    ring.closeRings();

    OGRPolygon polygon;
    if (polygon.addRing(&ring) != OGRERR_NONE) {
        throw Error("Impossible de construire un triangle du bâtiment.");
    }
    return polygon;
}

OGRPolygon makeFootprintTriangle(const VectorData& data, const Mesh& mesh,
                                 const std::uint32_t v0, const std::uint32_t v1,
                                 const std::uint32_t v2) {
    OGRLinearRing ring;
    for (const std::uint32_t vertex : {v0, v1, v2}) {
        const std::size_t offset = static_cast<std::size_t>(vertex) * 3;
        ring.addPoint(data.origin[0] + mesh.vertices[offset],
                      data.origin[1] + mesh.vertices[offset + 1]);
    }
    ring.closeRings();

    OGRPolygon polygon;
    if (polygon.addRing(&ring) != OGRERR_NONE) {
        throw Error("Impossible de construire un triangle d'emprise.");
    }
    return polygon;
}

}  // namespace

CityBuildingMesh intersectionGMLShp(const std::string& batimentsPath,
                                   const SourceDescriptor& inputShp,
                                   const std::string& GMLoutPath) {
    namespace fs = std::filesystem;

    if (inputShp.type != SourceType::File) {
        throw Error("La couche à comparer doit être un fichier vectoriel local.");
    }
    if (fs::path(GMLoutPath).extension() != ".gml") {
        throw Error("Le fichier de sortie doit avoir l'extension .gml.");
    }
    if (fs::exists(GMLoutPath)) {
        throw Error("Le fichier de sortie existe déjà : " + GMLoutPath);
    }
    if (fs::exists(fs::path(GMLoutPath).replace_extension(".xsd"))) {
        throw Error("Le schéma GML de sortie existe déjà.");
    }

    const VectorData buildings = loadCityGml(batimentsPath);
    const std::size_t buildingCount = buildings.table.rows.size();
    const Mesh& mesh = buildings.polygons;
    if (mesh.vertices.size() % 3 != 0 ||
        mesh.featureIds.size() != mesh.vertices.size() / 3 ||
        mesh.indices.size() % 3 != 0) {
        throw Error("Le maillage CityGML est incohérent.");
    }

    std::size_t idColumn = buildings.table.fields.size();
    for (std::size_t column = 0; column < buildings.table.fields.size(); ++column) {
        if (buildings.table.fields[column] == "gml_id") {
            idColumn = column;
            break;
        }
    }
    if (idColumn == buildings.table.fields.size()) {
        throw Error("Le champ gml_id est absent des attributs CityGML.");
    }
    std::size_t typeColumn = buildings.table.fields.size();
    for (std::size_t column = 0; column < buildings.table.fields.size(); ++column) {
        if (buildings.table.fields[column] == "type") {
            typeColumn = column;
            break;
        }
    }
    if (typeColumn == buildings.table.fields.size()) {
        throw Error("Le champ type est absent des attributs CityGML.");
    }
    std::vector<bool> isBuilding(buildingCount, false);
    for (const auto& row : buildings.table.rows) {
        if (idColumn >= row.size() || typeColumn >= row.size()) {
            throw Error("La table attributaire CityGML est incohérente.");
        }
    }
    for (std::size_t id = 0; id < buildingCount; ++id) {
        const std::string& type = buildings.table.rows[id][typeColumn];
        isBuilding[id] = type == "Building" || type == "BuildingPart";
    }

    ensureGdalRegistered();
    GDALDatasetUniquePtr shapeDataset = openVectorDataset(inputShp.location);
    if (!shapeDataset) {
        throw SourceError("Impossible d'ouvrir le shapefile : " + inputShp.location);
    }
    OGRLayer* shapeLayer = inputShp.layerName.empty()
        ? shapeDataset->GetLayer(0)
        : shapeDataset->GetLayerByName(inputShp.layerName.c_str());
    if (!shapeLayer) {
        throw SourceError("Couche shapefile introuvable : " + inputShp.layerName);
    }
    const OGRwkbGeometryType shapeType = wkbFlatten(shapeLayer->GetGeomType());
    if (shapeType != wkbPolygon && shapeType != wkbMultiPolygon) {
        throw Error("La couche shapefile doit contenir des polygones.");
    }
    const OGRSpatialReference* shapeSrs = shapeLayer->GetSpatialRef();
    if (!shapeSrs || buildings.crsWkt.empty()) {
        throw Error("Le système de coordonnées est absent d'une des couches.");
    }

    OGRSpatialReference buildingSrs;
    const char* wkt = buildings.crsWkt.c_str();
    if (buildingSrs.importFromWkt(&wkt) != OGRERR_NONE) {
        throw Error("Impossible de lire le CRS du CityGML.");
    }
    buildingSrs.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
    if (!buildingSrs.IsSame(shapeSrs)) {
        throw Error("Les couches doivent être dans le même système de coordonnées.");
    }

    const double toleranceZ = 0.01;
    std::vector<double> lowestHorizontalZ(
        buildingCount, std::numeric_limits<double>::infinity());
    std::vector<std::unique_ptr<OGRMultiPolygon>> fullGeometry(buildingCount);
    std::vector<std::unique_ptr<OGRMultiPolygon>> footprints(buildingCount);
    for (std::size_t i = 0; i < buildingCount; ++i) {
        fullGeometry[i] = std::make_unique<OGRMultiPolygon>();
        fullGeometry[i]->set3D(TRUE);
        footprints[i] = std::make_unique<OGRMultiPolygon>();
    }

    const auto coordinate = [&](const std::uint32_t vertex, const std::size_t axis) {
        const std::size_t offset = static_cast<std::size_t>(vertex) * 3 + axis;
        return buildings.origin[axis] + mesh.vertices[offset];
    };

    for (std::size_t t = 0; t < mesh.indices.size(); t += 3) {
        const std::uint32_t v0 = mesh.indices[t];
        const std::uint32_t v1 = mesh.indices[t + 1];
        const std::uint32_t v2 = mesh.indices[t + 2];
        if (v0 >= mesh.featureIds.size() || v1 >= mesh.featureIds.size() ||
            v2 >= mesh.featureIds.size()) {
            throw Error("Le maillage CityGML contient un indice invalide.");
        }

        const std::uint32_t id = mesh.featureIds[v0];
        if (id >= buildingCount || mesh.featureIds[v1] != id ||
            mesh.featureIds[v2] != id) {
            throw Error("Un triangle CityGML référence un bâtiment invalide.");
        }
        if (!isBuilding[id]) {
            continue;
        }
        const double z0 = coordinate(v0, 2);
        const double z1 = coordinate(v1, 2);
        const double z2 = coordinate(v2, 2);
        if (std::abs(z0 - z1) <= toleranceZ &&
            std::abs(z0 - z2) <= toleranceZ) {
            lowestHorizontalZ[id] = std::min(
                lowestHorizontalZ[id], (z0 + z1 + z2) / 3.0);
        }
    }

    for (std::size_t t = 0; t < mesh.indices.size(); t += 3) {
        const std::uint32_t v0 = mesh.indices[t];
        const std::uint32_t v1 = mesh.indices[t + 1];
        const std::uint32_t v2 = mesh.indices[t + 2];
        const std::uint32_t id = mesh.featureIds[v0];
        if (!isBuilding[id]) {
            continue;
        }

        OGRPolygon fullTriangle = makeTriangle(buildings, mesh, v0, v1, v2);
        if (fullGeometry[id]->addGeometry(&fullTriangle) != OGRERR_NONE) {
            throw Error("Impossible d'assembler la géométrie complète d'un bâtiment.");
        }

        const double z0 = coordinate(v0, 2);
        const double z1 = coordinate(v1, 2);
        const double z2 = coordinate(v2, 2);
        if (std::isfinite(lowestHorizontalZ[id]) &&
            std::abs(z0 - z1) <= toleranceZ &&
            std::abs(z0 - z2) <= toleranceZ &&
            std::abs((z0 + z1 + z2) / 3.0 - lowestHorizontalZ[id]) <= toleranceZ) {
            OGRPolygon footprintTriangle =
                makeFootprintTriangle(buildings, mesh, v0, v1, v2);
            if (footprints[id]->addGeometry(&footprintTriangle) != OGRERR_NONE) {
                throw Error("Impossible d'assembler l'emprise au sol d'un bâtiment.");
            }
        }
    }

    std::vector<bool> selected(buildingCount, false);
    for (std::size_t id = 0; id < buildingCount; ++id) {
        if (!isBuilding[id]) {
            continue;
        }
        if (footprints[id]->IsEmpty()) {
            std::cerr << "Avertissement : emprise au sol horizontale introuvable pour le "
                         "bâtiment "
                      << buildings.table.rows[id][idColumn] << " ; bâtiment ignoré.\n";
            continue;
        }

        shapeLayer->ResetReading();
        while (OGRFeature* rawShapeFeature = shapeLayer->GetNextFeature()) {
            OGRFeatureUniquePtr shapeFeature(rawShapeFeature);
            const OGRGeometry* shapeGeometry = shapeFeature->GetGeometryRef();
            if (shapeGeometry && !shapeGeometry->IsEmpty() &&
                footprints[id]->Intersects(shapeGeometry)) {
                selected[id] = true;
                break;
            }
        }
    }

    GDALDriver* gmlDriver = GetGDALDriverManager()->GetDriverByName("GML");
    if (!gmlDriver) {
        throw Error("Pilote GML indisponible.");
    }

    CityBuildingMesh result;
    result.origin = {buildings.origin[0], buildings.origin[1], buildings.origin[2]};
    for (std::size_t t = 0; t < mesh.indices.size(); t += 3) {
        const std::uint32_t v0 = mesh.indices[t];
        const std::uint32_t id = mesh.featureIds[v0];
        if (!selected[id]) {
            continue;
        }
        const std::size_t vertexCount = result.vertices.size() / 3;
        if (vertexCount > std::numeric_limits<std::uint32_t>::max() - 2) {
            throw Error("Le maillage de sortie dépasse la limite d'indices.");
        }
        const auto base = static_cast<std::uint32_t>(vertexCount);
        for (std::size_t corner = 0; corner < 3; ++corner) {
            const std::size_t offset =
                static_cast<std::size_t>(mesh.indices[t + corner]) * 3;
            result.vertices.push_back(mesh.vertices[offset]);
            result.vertices.push_back(mesh.vertices[offset + 1]);
            result.vertices.push_back(mesh.vertices[offset + 2]);
        }
        result.indices.insert(result.indices.end(), {base, base + 1, base + 2});
    }

    try {
        {
            std::unique_ptr<GDALDataset, decltype(&GDALClose)> output(
                gmlDriver->Create(GMLoutPath.c_str(), 0, 0, 0, GDT_Unknown, nullptr),
                &GDALClose);
            if (!output) {
                throw Error("Impossible de créer le GML de sortie : " + GMLoutPath);
            }

            OGRLayer* outputLayer = output->CreateLayer(
                "buildings", &buildingSrs, wkbMultiPolygon25D, nullptr);
            if (!outputLayer) {
                throw Error("Impossible de créer la couche GML de sortie.");
            }
            for (const std::string& fieldName : buildings.table.fields) {
                OGRFieldDefn field(fieldName.c_str(), OFTString);
                if (outputLayer->CreateField(&field) != OGRERR_NONE) {
                    throw Error("Impossible de créer le champ de sortie : " + fieldName);
                }
            }

            for (std::size_t id = 0; id < buildingCount; ++id) {
                if (!selected[id]) {
                    continue;
                }

                OGRFeatureUniquePtr outputFeature(
                    OGRFeature::CreateFeature(outputLayer->GetLayerDefn()));
                const auto& row = buildings.table.rows[id];
                for (std::size_t column = 0; column < row.size(); ++column) {
                    outputFeature->SetField(static_cast<int>(column), row[column].c_str());
                }
                if (outputFeature->SetGeometry(fullGeometry[id].get()) != OGRERR_NONE ||
                    outputLayer->CreateFeature(outputFeature.get()) != OGRERR_NONE) {
                    throw Error("Impossible d'écrire un bâtiment dans le GML de sortie.");
                }
            }

            if (output->FlushCache() != CE_None) {
                throw Error("Impossible de finaliser le GML de sortie.");
            }
        }
    } catch (...) {
        std::error_code ignored;
        fs::remove(GMLoutPath, ignored);
        fs::remove(fs::path(GMLoutPath).replace_extension(".xsd"), ignored);
        throw;
    }
    return result;
}

}  // namespace geoback
