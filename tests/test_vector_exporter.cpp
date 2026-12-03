// Test de l'exporteur : comportement décrit dans docs/vector.md (« Export »).
#include "test_utils.h"
#include "vector/vector_exporter.h"
#include "vector/vector_loader.h"

#include "geoback/error.h"

#include <ogrsf_frmts.h>

#include <filesystem>
#include <fstream>

using namespace geoback;
using namespace testutils;
namespace fs = std::filesystem;

// Aucun des fichiers du shapefile n'existe (export raté = aucune trace).
static bool noShapefileParts(const std::string& shp) {
    for (const char* ext : {".shp", ".shx", ".dbf", ".prj", ".cpg"}) {
        fs::path p(shp);
        if (fs::exists(p.replace_extension(ext))) return false;
    }
    return true;
}

// Les géométries des deux fichiers sont identiques, objet par objet (double précision).
static bool sameGeometries(const std::string& a, const std::string& b) {
    GDALDatasetUniquePtr da(GDALDataset::Open(a.c_str(), GDAL_OF_VECTOR));
    GDALDatasetUniquePtr db(GDALDataset::Open(b.c_str(), GDAL_OF_VECTOR));
    if (!da || !db) return false;
    OGRLayer* la = da->GetLayer(0);
    OGRLayer* lb = db->GetLayer(0);
    if (la->GetFeatureCount() != lb->GetFeatureCount()) return false;
    if (!la->GetSpatialRef() || !lb->GetSpatialRef() || !la->GetSpatialRef()->IsSame(lb->GetSpatialRef())) {
        return false;
    }
    for (GIntBig i = 0; i < la->GetFeatureCount(); ++i) {
        OGRFeatureUniquePtr fa(la->GetNextFeature());
        OGRFeatureUniquePtr fb(lb->GetNextFeature());
        if (!fa || !fb || !fa->GetGeometryRef()->Equals(fb->GetGeometryRef())) return false;
    }
    return true;
}

int main() {
    TempDir dir;
    TestFiles files(dir);
    VectorLoader loader;

    std::cout << "--- Export fidèle (polygones) ---\n";
    const VectorData polygons = loader.load(files.polygons);
    const std::string out1 = dir.file("export_polygons.shp");
    VectorExporter::exportShapefile(SourceDescriptor::file(files.polygons), polygons.table, out1);
    CHECK(fs::exists(out1));
    CHECK(fs::exists(dir.file("export_polygons.cpg")));  // UTF-8 annoncé
    CHECK(fs::exists(dir.file("export_polygons.prj")));  // CRS conservé
    CHECK(sameGeometries(files.polygons, out1));         // géométrie exacte, pas reconstruite
    const VectorData reread = loader.load(out1);
    CHECK(reread.table.fields == polygons.table.fields);
    CHECK(reread.table.rows == polygons.table.rows);     // accents compris
    CHECK(reread.polygons.indices.size() == polygons.polygons.indices.size());

    std::cout << "--- Attributs remplacés, valeur vide -> NULL, colonne élargie ---\n";
    const VectorData points = loader.load(files.points);
    AttributeTable edited = points.table;
    const std::string longValue(120, 'x');               // plus large que la colonne d'origine (80)
    const std::string tooLong(300, 'y');                 // au-delà du maximum d'un .dbf
    edited.rows[0][0] = longValue;
    edited.rows[0][1] = tooLong;
    edited.rows[1][0] = "";                              // doit devenir NULL
    const std::string out2 = dir.file("export_points.shp");
    VectorExporter::exportShapefile(SourceDescriptor::file(files.points), edited, out2);
    CHECK(sameGeometries(files.points, out2));
    {
        GDALDatasetUniquePtr ds(GDALDataset::Open(out2.c_str(), GDAL_OF_VECTOR));
        OGRLayer* layer = ds->GetLayer(0);
        OGRFeatureDefn* defn = layer->GetLayerDefn();
        CHECK(defn->GetFieldDefn(0)->GetWidth() >= 120);
        CHECK(defn->GetFieldDefn(1)->GetWidth() == 254);
        OGRFeatureUniquePtr first(layer->GetNextFeature());
        OGRFeatureUniquePtr second(layer->GetNextFeature());
        CHECK(std::string(first->GetFieldAsString(0)) == longValue);
        CHECK(std::string(first->GetFieldAsString(1)).size() == 254);   // tronquée à 254
        CHECK(!second->IsFieldSetAndNotNull(0));                         // NULL
        CHECK(!second->IsFieldSetAndNotNull(1));                         // vide à l'origine -> NULL
    }

    std::cout << "--- Valeur vide dans une colonne numérique -> NULL, pas 0 ---\n";
    AttributeTable noSurface = polygons.table;
    CHECK(noSurface.fields[1] == "surface");
    noSurface.rows[0][1] = "";
    noSurface.rows[1][1] = "42";
    const std::string out4 = dir.file("export_surface.shp");
    VectorExporter::exportShapefile(SourceDescriptor::file(files.polygons), noSurface, out4);
    {
        GDALDatasetUniquePtr ds(GDALDataset::Open(out4.c_str(), GDAL_OF_VECTOR));
        OGRLayer* layer = ds->GetLayer(0);
        CHECK(layer->GetLayerDefn()->GetFieldDefn(1)->GetType() == OFTInteger);  // type conservé
        OGRFeatureUniquePtr first(layer->GetNextFeature());
        OGRFeatureUniquePtr second(layer->GetNextFeature());
        CHECK(!first->IsFieldSetAndNotNull(1));
        CHECK(second->GetFieldAsInteger(1) == 42);
    }

    std::cout << "--- Refus sans aucune trace ---\n";
    const SourceDescriptor src = SourceDescriptor::file(files.polygons);
    // fichier d'origine (sous plusieurs écritures du même chemin), avec le bon message
    CHECK_THROWS(VectorExporter::exportShapefile(src, polygons.table, files.polygons), ExportError);
    try {
        VectorExporter::exportShapefile(src, polygons.table, files.polygons);
    } catch (const ExportError& e) {
        CHECK(std::string(e.what()).find("origine") != std::string::npos);
    }
    const std::string sameWithDots = (fs::path(files.polygons).parent_path() / "." / "polygons.shp").string();
    CHECK_THROWS(VectorExporter::exportShapefile(src, polygons.table, sameWithDots), ExportError);
    // fichier déjà présent : refusé et laissé intact
    const auto sizeBefore = fs::file_size(out1);
    CHECK_THROWS(VectorExporter::exportShapefile(src, polygons.table, out1), ExportError);
    CHECK(fs::file_size(out1) == sizeBefore);
    // un seul fichier annexe existant suffit à refuser (ne pas écraser un .dbf d'autre chose)
    std::ofstream(dir.file("orphan.dbf")) << "x";
    CHECK_THROWS(VectorExporter::exportShapefile(src, polygons.table, dir.file("orphan.shp")), ExportError);
    // mauvaise extension, dossier absent
    CHECK_THROWS(VectorExporter::exportShapefile(src, polygons.table, dir.file("sortie.gpkg")), ExportError);
    CHECK(!fs::exists(dir.file("sortie.gpkg")));
    CHECK_THROWS(VectorExporter::exportShapefile(src, polygons.table, dir.file("absent/sortie.shp")),
                 ExportError);
    // table qui ne correspond plus à la source
    AttributeTable extraColumn = polygons.table;
    extraColumn.fields.push_back("ajout");
    for (auto& row : extraColumn.rows) row.push_back("");
    const std::string out3 = dir.file("mismatch.shp");
    CHECK_THROWS(VectorExporter::exportShapefile(src, extraColumn, out3), ExportError);
    AttributeTable missingRow = polygons.table;
    missingRow.rows.pop_back();
    CHECK_THROWS(VectorExporter::exportShapefile(src, missingRow, out3), ExportError);
    AttributeTable shortRow = polygons.table;
    shortRow.rows[0].pop_back();
    CHECK_THROWS(VectorExporter::exportShapefile(src, shortRow, out3), ExportError);
    CHECK(noShapefileParts(out3));
    // source disparue depuis l'import
    CHECK_THROWS(VectorExporter::exportShapefile(SourceDescriptor::file(dir.file("disparu.shp")),
                                                 polygons.table, out3),
                 ExportError);
    CHECK(noShapefileParts(out3));

    return summary();
}
