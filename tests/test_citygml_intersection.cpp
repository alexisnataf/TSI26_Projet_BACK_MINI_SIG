// Vérifie le filtrage des bâtiments CityGML par une couche polygonale.
#include "citygml/citygml_intersection.h"
#include "test_utils.h"

#include "geoback/error.h"
#include "geoback/layer_manager.h"

#include <ogrsf_frmts.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

using namespace testutils;
namespace fs = std::filesystem;

static void createMaskShapefile(const std::string& path,
                                const std::array<double, 4>& bounds) {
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

    OGRLinearRing ring;
    ring.addPoint(bounds[0], bounds[1]);
    ring.addPoint(bounds[2], bounds[1]);
    ring.addPoint(bounds[2], bounds[3]);
    ring.addPoint(bounds[0], bounds[3]);
    ring.addPoint(bounds[0], bounds[1]);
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

int main(int argc, char** argv) {
    TempDir dir;
    if (argc > 2) {
        std::cerr << "Usage : test_citygml_intersection [fichier-citygml]\n";
        return 2;
    }

    if (argc == 2) {
        geoback::LayerManager manager;
        const geoback::LayerId cityGmlId = manager.importLayer(argv[1]);
        const geoback::VectorData& cityGml = manager.getVectorData(cityGmlId);
        const double margin = 1.0;
        const std::array<double, 4> bounds{
            cityGml.extent[0] - margin, cityGml.extent[1] - margin,
            cityGml.extent[2] + margin, cityGml.extent[3] + margin};
        const std::string maskPath = dir.file("masque_complet.shp");
        const std::string outputPath = dir.file("batiments_intersectes.gml");
        createMaskShapefile(maskPath, bounds);

        const geoback::CityBuildingMesh selected =
            manager.intersectCityGmlWithShapefile(cityGmlId, manager.importLayer(maskPath),
                                                  outputPath);
        CHECK(fs::exists(outputPath));
        CHECK(!selected.indices.empty());
        std::cout << "Maillage retenu : " << selected.indices.size() / 3
                  << " triangles.\n";
        return summary();
    }

    const std::string maskPath = dir.file("masque.shp");
    const std::string outputPath = dir.file("batiments_intersectes.gml");
    createMaskShapefile(maskPath, {8, -2, 12, 2});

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

    std::ifstream cityGmlInput(dataPath("citygml_lod1.gml"));
    const std::string cityGmlText(
        (std::istreambuf_iterator<char>(cityGmlInput)),
        std::istreambuf_iterator<char>());
    const std::string closingTag = "</CityModel>";
    const std::size_t closingTagPosition = cityGmlText.rfind(closingTag);
    CHECK(closingTagPosition != std::string::npos);
    if (closingTagPosition != std::string::npos) {
        const std::string missingFootprintBuilding = R"(
 <cityObjectMember>
  <bldg:Building gml:id="SANS_SOL">
   <bldg:lod1MultiSurface><gml:MultiSurface srsDimension="3">
    <gml:surfaceMember><gml:Polygon><gml:exterior><gml:LinearRing>
     <gml:posList>40 0 0 40 10 0 40 10 5 40 0 5 40 0 0</gml:posList>
    </gml:LinearRing></gml:exterior></gml:Polygon></gml:surfaceMember>
   </gml:MultiSurface></bldg:lod1MultiSurface>
  </bldg:Building>
 </cityObjectMember>
)";
        const std::string missingFootprintPath = dir.file("sans_emprise.gml");
        std::ofstream missingFootprintFile(missingFootprintPath);
        missingFootprintFile << cityGmlText.substr(0, closingTagPosition)
                             << missingFootprintBuilding
                             << cityGmlText.substr(closingTagPosition);
        missingFootprintFile.close();
        CHECK(static_cast<bool>(missingFootprintFile));

        const std::string missingFootprintOutput = dir.file("sortie_sans_emprise.gml");
        const geoback::CityBuildingMesh missingFootprintResult =
            geoback::intersectionGMLShp(
                missingFootprintPath, geoback::SourceDescriptor::file(maskPath),
                missingFootprintOutput);
        CHECK(fs::exists(missingFootprintOutput));
        CHECK(missingFootprintResult.indices.size() == 12 * 3);

        GDALDatasetUniquePtr missingFootprintDataset(
            GDALDataset::Open(missingFootprintOutput.c_str(), GDAL_OF_VECTOR));
        CHECK(missingFootprintDataset != nullptr);
        if (missingFootprintDataset) {
            OGRLayer* missingFootprintLayer = missingFootprintDataset->GetLayer(0);
            CHECK(missingFootprintLayer != nullptr);
            if (missingFootprintLayer) {
                CHECK(missingFootprintLayer->GetFeatureCount(TRUE) == 1);
                OGRFeatureUniquePtr retained(missingFootprintLayer->GetNextFeature());
                CHECK(retained != nullptr);
                if (retained) {
                    CHECK(std::string(retained->GetFieldAsString("gml_id")) == "BOITE");
                }
            }
        }
    }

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