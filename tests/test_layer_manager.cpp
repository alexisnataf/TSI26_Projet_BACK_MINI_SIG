// Test du LayerManager (Phase 1, sans base de données).
#include "test_utils.h"

#include "geoback/layer_manager.h"

#include <vector>

using namespace geoback;
using namespace testutils;

int main() {
    TempDir dir;
    TestFiles files(dir);

    LayerManager manager;
    std::vector<LayerEvent> events;
    bool removedAfterDelete = false;  // l'événement Removed arrive-t-il après la suppression ?
    manager.setListener([&](const LayerEvent& e) {
        events.push_back(e);
        if (e.type == LayerEventType::Removed) {
            try {
                manager.getLayerInfo(e.id);
            } catch (const LayerNotFound&) {
                removedAfterDelete = true;
            }
        }
        if (e.type == LayerEventType::Added) {
            CHECK(manager.getVectorData(e.id).table.rows.size() == 2);  // déjà prête
        }
    });

    std::cout << "--- Import de deux couches ---\n";
    const LayerId polygons = manager.importLayer(files.polygons);
    const LayerId lines = manager.importLayer(SourceDescriptor::file(files.lines));
    std::cout<<  "--- Import d'une couche raster ---\n";
    const LayerId flood = manager.importLayer(SourceDescriptor::GeoTiffFile("data/flood.tif")); // Pour l'instant path en brut à modifier à la main si change de machine
    const RasterData& data_flood = manager.getRasterData(flood);
    CHECK(data_flood.layer_count==2);
    CHECK(data_flood.height==193);
    
    
    CHECK(polygons == 1 && lines == 2);
    CHECK(flood==3);
    CHECK(events.size() == 3);
    CHECK(events[0].type == LayerEventType::Added && events[0].id == polygons);
    CHECK(events[1].type == LayerEventType::Added && events[1].id == lines);
    CHECK(events[2].type == LayerEventType::Added && events[2].id == flood);


    const auto layers = manager.listLayers();
    CHECK(layers.size() == 3 && layers[0].id == polygons && layers[1].id == lines && layers[2].id == flood);

    const LayerInfo info = manager.getLayerInfo(polygons);
    CHECK(info.name == "polygons");
    CHECK(info.kind == LayerKind::Vector);
    CHECK(info.geometryType == GeometryType::Polygon);
    CHECK(manager.getLayerInfo(lines).geometryType == GeometryType::Line);
    CHECK(layers[1].geometryType == GeometryType::Line);  // aussi dans listLayers
    CHECK(info.featureCount == 2);
    CHECK(info.source.type == SourceType::File && info.source.location == files.polygons);
    CHECK(near(info.extent[0], 650000.0) && near(info.extent[2], 650500.0));
    CHECK(!info.crsWkt.empty());

    const VectorData& polyData = manager.getVectorData(polygons);
    CHECK(polyData.polygons.indices.size() == 11 * 3);
    CHECK(manager.getVectorData(lines).lines.indices.size() == 5 * 2);

    std::cout << "--- Suppression ---\n";
    const VectorData& linesData = manager.getVectorData(lines);
    manager.removeLayer(polygons);
    CHECK(events.size() == 4);
    CHECK(events[3].type == LayerEventType::Removed && events[3].id == polygons);
    CHECK(removedAfterDelete);
    CHECK(manager.listLayers().size() == 2);
    CHECK(linesData.lines.indices.size() == 5 * 2);  // la référence vers l'autre couche reste valide

    std::cout << "--- Identifiant supprimé introuvable ---\n";
    CHECK_THROWS(manager.getLayerInfo(polygons), LayerNotFound);
    CHECK_THROWS(manager.getVectorData(polygons), LayerNotFound);
    CHECK_THROWS(manager.removeLayer(polygons), LayerNotFound);
    CHECK_THROWS(manager.getLayerInfo(InvalidLayerId), LayerNotFound);
    CHECK_THROWS(manager.getLayerInfo(999), LayerNotFound);
    CHECK(events.size() == 4);  // un removeLayer raté n'émet rien

    std::cout << "--- Imports ratés sans trace ---\n";
    CHECK_THROWS(manager.importLayer(dir.file("absent.shp")), SourceError);
    CHECK_THROWS(manager.importLayer(files.empty), SourceError);
    CHECK_THROWS(manager.importLayer(dataPath("README.md")), SourceError);
    SourceDescriptor missingLayer = SourceDescriptor::file(files.lines);
    missingLayer.layerName = "couche_absente";
    CHECK_THROWS(manager.importLayer(missingLayer), SourceError);
    CHECK_THROWS(manager.importLayer(dir.file("absent.shp")), Error);  // attrapable par la base
    CHECK(events.size() == 4);                 // aucun événement
    CHECK(manager.listLayers().size() == 2);   // aucune couche ajoutée

    std::cout << "--- Les identifiants ne sont ni consommés ni réutilisés ---\n";
    const LayerId points = manager.importLayer(files.points);
    CHECK(points == 4);  // les échecs n'ont pas consommé d'id, et 1 (supprimé) n'est pas réutilisé
    CHECK(manager.listLayers().size() == 3);
    CHECK(manager.getLayerInfo(points).name == "points");
    CHECK(manager.getLayerInfo(points).geometryType == GeometryType::Point);  // multipoint compris

    std::cout << "--- Type de géométrie mélangé ---\n";
    // CSV ouvert directement par GDAL : un point et une ligne dans la même couche.
    const LayerId mixed = manager.importLayer(dataPath("mixed.csv"));
    CHECK(manager.getLayerInfo(mixed).geometryType == GeometryType::Mixed);
    CHECK(!manager.getVectorData(mixed).points.empty() && !manager.getVectorData(mixed).lines.empty());
    manager.removeLayer(mixed);
    events.resize(4);  // retire Added et Removed de cette couche pour la suite

    std::cout << "--- Ordre complet des événements ---\n";
    CHECK(events.size() == 5);
    CHECK(events[4].type == LayerEventType::Added && events[4].id == points);

    std::cout << "--- Export ---\n";
    const std::string exported = dir.file("export_points.shp");
    manager.exportLayer(points, exported);
    CHECK(events.size() == 5);  // l'export n'émet aucun événement
    const LayerId reimported = manager.importLayer(exported);
    CHECK(manager.getVectorData(reimported).table.rows == manager.getVectorData(points).table.rows);
    CHECK(manager.getVectorData(reimported).points.indices.size() == 3);
    CHECK_THROWS(manager.exportLayer(points, files.points), ExportError);   // jamais l'origine
    CHECK_THROWS(manager.exportLayer(points, exported), ExportError);       // déjà présent
    CHECK_THROWS(manager.exportLayer(polygons, dir.file("x.shp")), LayerNotFound);  // supprimée
    manager.removeLayer(reimported);
    events.resize(4);

    std::cout<<"--- Save the project ---\n";
    manager.save("data/savefile.txt",std::vector<std::string> {"2","4","3"},std::vector<bool>{true,false,false},"EPSG:2154",38.45,12.4,"testcentre");

    std::cout<<"--- Load the project ---\n";
    std::vector<bool> visible = std::get<0>(manager.load("data/savefile.txt"));
    for (bool value : visible){std::cout<<value<<"\n";}

    std::cout << "--- Désabonnement ---\n";
    manager.setListener({});
    manager.removeLayer(points);
    CHECK(events.size() == 4);

    return summary();
}
