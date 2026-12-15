// Vérifie le filtrage des bâtiments CityGML par une couche polygonale.
#include "citygml/citygml_intersection.h"
#include "test_utils.h"

#include "geoback/error.h"
#include "geoback/layer_manager.h"

#include <ogrsf_frmts.h>

#include <filesystem>
#include <memory>
#include <string>

using namespace testutils;
namespace fs = std::filesystem;

static void createMaskShapefile(const std::string& path) {
    GDALAllRegister();
    GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("ESRI Shapefile");
    if (!driver) throw std::runtime_error("Pilote shapefile indisponible.");

    std::unique_ptr<GDALDataset, decltype(&GDALClose)> dataset(
        driver->Create(path.c_str(), 0, 0, 0, GDT_Unknown, nullptr), &GDALClose);
    if (!dataset) throw std::runtime_error("Création du shapefile de test impossible.");

    OGRSpatialReference srs;
    if (srs.importFromEPSG(2154) != OGRERR_NONE) {
        throw std::runtime_error("Création du CRS de test impossible.");
    }
    srs.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
    OGRLayer* layer = dataset->CreateLayer("masque", &srs, wkbPolygon, nullptr);
    if (!layer) throw std::runtime_error("Création de la couche de test impossible.");

    // Recouvre seulement une partie du bâtiment BOITE (x = 0..10, y = 0..10).
    OGRLinearRing ring;
    ring.addPoint(8, -2);
    ring.addPoint(12, -2);
    ring.addPoint(12, 2);
    ring.addPoint(8, 2);
    ring.addPoint(8, -2);
    OGRPolygon polygon;
    if (polygon.addRing(&ring) != OGRERR_NONE) {
        throw std::runtime_error("Création du polygone masque impossible.");
    }

    OGRFeatureUniquePtr feature(OGRFeature::CreateFeature(layer->GetLayerDefn()));
    if (feature->SetGeometry(&polygon) != OGRERR_NONE ||
        layer->CreateFeature(feature.get()) != OGRERR_NONE) {
        throw std::runtime_error("Écriture du polygone masque impossible.");
    }
}

int main() {
    TempDir dir;
    const std::string maskPath = dir.file("masque.shp");
    const std::string outputPath = dir.file("batiments_intersectes.gml");
    createMaskShapefile(maskPath);

    const geoback::CityBuildingMesh selected = geoback::intersectionGMLShp(
        dataPath("citygml_lod1.gml"),
        geoback::SourceDescriptor::file(maskPath),
        outputPath);

    CHECK(fs::exists(outputPath));
    CHECK(selected.indices.size() == 12 * 3);
    CHECK(selected.vertices.size() == 12 * 3 * 3);

    GDALDatasetUniquePtr output(
        GDALDataset::Open(outputPath.c_str(), GDAL_OF_VECTOR));
    CHECK(output != nullptr);
    if (!output) return summary();

    OGRLayer* layer = output->GetLayer(0);
    CHECK(layer != nullptr);
    if (!layer) return summary();
    CHECK(layer->GetFeatureCount(TRUE) == 1);

    OGRFeatureUniquePtr feature(layer->GetNextFeature());
    CHECK(feature != nullptr);
    if (!feature) return summary();

    const int idField = feature->GetFieldIndex("gml_id");
    CHECK(idField >= 0);
    if (idField >= 0) {
        CHECK(std::string(feature->GetFieldAsString(idField)) == "BOITE");
    }

    const OGRGeometry* geometry = feature->GetGeometryRef();
    CHECK(geometry != nullptr);
    if (geometry) {
        OGREnvelope3D envelope;
        geometry->getEnvelope(&envelope);
        // Le résultat est le bâtiment complet, pas la seule partie recouverte.
        CHECK(near(envelope.MinX, 0));
        CHECK(near(envelope.MaxX, 10));
        CHECK(near(envelope.MinY, 0));
        CHECK(near(envelope.MaxY, 10));
        CHECK(near(envelope.MinZ, 0));
        CHECK(near(envelope.MaxZ, 5));
    }

    CHECK(layer->GetNextFeature() == nullptr);

    const std::string managerOutputPath = dir.file("intersection_via_manager.gml");
    geoback::LayerManager manager;
    const geoback::LayerId cityGmlId =
        manager.importLayer(dataPath("citygml_lod1.gml"));
    const geoback::LayerId maskId = manager.importLayer(maskPath);
    const geoback::CityBuildingMesh managerResult =
        manager.intersectCityGmlWithShapefile(cityGmlId, maskId, managerOutputPath);
    CHECK(fs::exists(managerOutputPath));
    CHECK(managerResult.indices.size() == 12 * 3);
    CHECK(managerResult.vertices.size() == 12 * 3 * 3);

    return summary();
}