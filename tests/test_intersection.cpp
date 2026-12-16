// Test de l'intersection : les couches du dossier data/ sont découpées par des masques
// (carrés) créés pendant le test. Aucun fichier à préparer.
#include "test_utils.h"

#include "geoback/error.h"
#include "geoback/intersection.h"
#include "geoback/layer_manager.h"

#include <ogr_api.h>
#include <ogrsf_frmts.h>

#include <filesystem>
#include <fstream>

using namespace geoback;
using namespace testutils;
namespace fs = std::filesystem;

// Carré de côté `side` dont le coin bas-gauche est (x, y), en WKT.
static std::string square(double x, double y, double side) {
    auto p = [](double a, double b) { return std::to_string(a) + " " + std::to_string(b); };
    return "POLYGON ((" + p(x, y) + "," + p(x + side, y) + "," + p(x + side, y + side) + "," +
           p(x, y + side) + "," + p(x, y) + "))";
}

// Crée un shapefile de polygones (Lambert 93) avec un seul carré : le « masque ».
static std::string makeMask(const TempDir& dir, const std::string& name, const std::string& wkt) {
    const std::string csv = dir.file(name + ".csv");
    std::ofstream(csv) << "WKT,nom\n\"" << wkt << "\",masque\n";
    const std::string shp = dir.file(name + ".shp");
    csvToShapefile(csv, shp, "POLYGON");
    return shp;
}

static bool noShapefileParts(const std::string& shp) {
    for (const char* ext : {".shp", ".shx", ".dbf", ".prj", ".cpg"}) {
        fs::path p(shp);
        if (fs::exists(p.replace_extension(ext))) return false;
    }
    return true;
}

int main() {
    TempDir dir;
    TestFiles files(dir);
    Intersection intersection;

    std::cout << "--- Polygones : carré troué découpé par un carré ---\n";
    // Zone commune : 50 x 50 = 2500, moins un coin du trou (25 x 25 = 625) -> 1875 m²
    const std::string mask1 = makeMask(dir, "mask1", square(650050, 6860050, 100));
    const std::string out1 = dir.file("out_poly.shp");
    intersection.compute(SourceDescriptor::file(files.polygons), SourceDescriptor::file(mask1), out1);
    CHECK(fs::exists(out1));
    CHECK(fs::exists(dir.file("out_poly.prj")));  // système de coordonnées conservé
    {
        GDALDatasetUniquePtr ds(GDALDataset::Open(out1.c_str(), GDAL_OF_VECTOR));
        CHECK(ds != nullptr);
        OGRLayer* layer = ds->GetLayer(0);
        CHECK(layer->GetFeatureCount() == 1);  // « Deux îlots » est hors du masque
        OGRFeatureUniquePtr f(layer->GetNextFeature());
        CHECK(near(OGR_G_Area(OGRGeometry::ToHandle(f->GetGeometryRef())), 1875.0, 1.0));
        CHECK(std::string(f->GetFieldAsString("a_nom")) == "Carré troué");  // colonnes de A
        CHECK(std::string(f->GetFieldAsString("b_nom")) == "masque");       // colonnes de B
    }

    std::cout << "--- Lignes : « Rue A » coupée à x = 651250 ---\n";
    const std::string mask2 = makeMask(dir, "mask2", square(650900, 6860900, 350));
    const std::string out2 = dir.file("out_lines.shp");
    intersection.compute(SourceDescriptor::file(files.lines), SourceDescriptor::file(mask2), out2);
    {
        GDALDatasetUniquePtr ds(GDALDataset::Open(out2.c_str(), GDAL_OF_VECTOR));
        OGRLayer* layer = ds->GetLayer(0);
        CHECK(layer->GetFeatureCount() == 1);  // « Rue B » est hors du masque
        OGRFeatureUniquePtr f(layer->GetNextFeature());
        CHECK(near(OGR_G_Length(OGRGeometry::ToHandle(f->GetGeometryRef())), 250.0, 0.5));
    }

    std::cout << "--- Points : seule l'église est dans le masque ---\n";
    const std::string mask3 = makeMask(dir, "mask3", square(651950, 6861950, 100));
    const std::string out3 = dir.file("out_points.shp");
    intersection.compute(SourceDescriptor::file(files.points), SourceDescriptor::file(mask3), out3);
    {
        GDALDatasetUniquePtr ds(GDALDataset::Open(out3.c_str(), GDAL_OF_VECTOR));
        OGRLayer* layer = ds->GetLayer(0);
        CHECK(layer->GetFeatureCount() == 1);
        OGRFeatureUniquePtr f(layer->GetNextFeature());
        CHECK(std::string(f->GetFieldAsString("a_nom")) == "Église Saint-Merri");
        CHECK(std::string(f->GetFieldAsString("b_nom")) == "masque");
        const OGRGeometry* geometry = f->GetGeometryRef();
        CHECK(geometry && wkbFlatten(geometry->getGeometryType()) == wkbMultiPoint &&
              geometry->toMultiPoint()->getNumGeometries() == 1);
    }

    std::cout << "--- MultiPoint : les deux arrêts restent dans la même entité ---\n";
    const std::string busMask = makeMask(dir, "bus_mask", square(652050, 6862050, 200));
    const std::string outBus = dir.file("out_bus.shp");
    intersection.compute(SourceDescriptor::file(files.points), SourceDescriptor::file(busMask), outBus);
    {
        GDALDatasetUniquePtr ds(GDALDataset::Open(outBus.c_str(), GDAL_OF_VECTOR));
        OGRLayer* layer = ds->GetLayer(0);
        CHECK(layer->GetFeatureCount() == 1);
        OGRFeatureUniquePtr f(layer->GetNextFeature());
        CHECK(std::string(f->GetFieldAsString("a_nom")) == "Arrêts de bus");
        const OGRGeometry* geometry = f->GetGeometryRef();
        CHECK(geometry && wkbFlatten(geometry->getGeometryType()) == wkbMultiPoint &&
              geometry->toMultiPoint()->getNumGeometries() == 2);
    }

    std::cout << "--- Refus, sans fichier laissé sur le disque ---\n";
    const std::string far = makeMask(dir, "far", square(100000, 100000, 10));
    const std::string outFar = dir.file("out_far.shp");
    CHECK_THROWS(intersection.compute(SourceDescriptor::file(files.polygons),
                                      SourceDescriptor::file(far), outFar), Error);  // aucune zone commune
    CHECK(noShapefileParts(outFar));
    const std::string outBad = dir.file("out_bad.shp");
    CHECK_THROWS(intersection.compute(SourceDescriptor::file(files.polygons),
                                      SourceDescriptor::file(files.lines), outBad), Error);  // masque pas en polygones
    CHECK(noShapefileParts(outBad));
    const auto sizeBefore = fs::file_size(out1);
    CHECK_THROWS(intersection.compute(SourceDescriptor::file(files.polygons),
                                      SourceDescriptor::file(mask1), out1), Error);  // jamais d'écrasement
    CHECK(fs::file_size(out1) == sizeBefore);
    CHECK_THROWS(intersection.compute(SourceDescriptor::file(files.polygons),
                                      SourceDescriptor::file(mask1), dir.file("sortie.gpkg")), Error);  // pas .shp
    CHECK_THROWS(intersection.compute(SourceDescriptor::file(dir.file("absent.shp")),
                                      SourceDescriptor::file(mask1), dir.file("out_absent.shp")), Error);

    std::cout << "--- Via LayerManager::intersectLayers ---\n";
    LayerManager manager;
    int added = 0;
    manager.setListener([&](const LayerEvent& e) {
        if (e.type == LayerEventType::Added) ++added;
    });
    const LayerId idInput = manager.importLayer(files.polygons);
    const LayerId idMask = manager.importLayer(mask1);
    added = 0;
    const LayerId result = manager.intersectLayers(idInput, idMask, dir.file("out_manager.shp"));
    CHECK(added == 1);                                   // la couche résultat est ajoutée
    CHECK(result != idInput && result != idMask);
    CHECK(manager.listLayers().size() == 3);
    CHECK(manager.getLayerInfo(result).featureCount == 1);
    CHECK(manager.getLayerInfo(result).geometryType == GeometryType::Polygon);
    CHECK_THROWS(manager.intersectLayers(idInput, 9999, dir.file("out_x.shp")), LayerNotFound);

    return summary();
}
