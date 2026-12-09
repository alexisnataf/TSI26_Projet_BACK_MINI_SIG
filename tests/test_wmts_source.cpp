// MANUAL test of WMTS support (a server is needed):
//   python3 tests/mock/mock_wmts_server.py 8089 &      (local fake server, no internet)
//   ./test_wmts_source [capabilities_url]
#include "test_utils.h"

#include "geoback/error.h"
#include "geoback/layer_manager.h"
#include "sources/wmts_source.h"

#include <string>
#include <vector>

using namespace geoback;
using namespace testutils;

int main(int argc, char** argv) {
    const bool useMock = argc <= 1;  // the exact colours below are those of the fake server
    const std::string url = argc > 1 ? argv[1] : "http://localhost:8089/WMTSCapabilities.xml";

    std::cout << "--- Server layers ---\n";
    const auto layers = listWmtsLayers(url);
    CHECK(!layers.empty());
    const std::string layer = layers[0].id;

    std::cout << "--- loadWmts: 2 km x 1 km around Paris (Lambert-93), 512 x 256 px ---\n";
    const SourceDescriptor source =
        SourceDescriptor::wmts(url, layer, 651000, 6861000, 653000, 6862000, 512, 256);
    const RasterData image = loadWmts(source);
    CHECK(image.width == 512 && image.height == 256);
    CHECK(image.layer_count == 4);                    // R, G, B + alpha
    CHECK(image.pixels.size() == 4u);                 // one float array per band
    CHECK(image.pixels[0].size() == 512u * 256u);     // width * height values per band
    CHECK(near(image.extent[0], 651000) && near(image.extent[1], 6861000));
    CHECK(near(image.extent[2], 653000) && near(image.extent[3], 6862000));
    CHECK(image.crsWkt.find("2154") != std::string::npos);

    // Georeferencing: top-left corner, pixel size (negative in Y), no rotation
    CHECK(near(image.x_upper_left, 651000) && near(image.y_upper_left, 6862000));
    CHECK(near(image.we_resolution, 2000.0 / 512) && near(image.ns_resolution, -1000.0 / 256));
    CHECK(near(image.row_rotation, 0) && near(image.column_rotation, 0));

    const std::size_t centre = 128 * 512 + 256;
    CHECK(image.pixels[3][centre] == 255.0f);         // alpha: opaque inside the layer
    if (useMock) {                                    // tile (4, 2) at zoom 3 of the fake server
        CHECK(near(image.pixels[0][centre], 240) && near(image.pixels[1][centre], 120) &&
              near(image.pixels[2][centre], 240));
    }

    std::cout << "--- Errors ---\n";
    SourceDescriptor noUrl = source;
    noUrl.location = "";
    CHECK_THROWS(loadWmts(noUrl), SourceError);

    SourceDescriptor reversed = source;
    reversed.bbox[0] = 653000; reversed.bbox[2] = 651000;
    CHECK_THROWS(loadWmts(reversed), SourceError);

    SourceDescriptor noSize = source;
    noSize.imageWidth = 0;
    CHECK_THROWS(loadWmts(noSize), SourceError);

    SourceDescriptor dead = source;
    dead.location = "http://localhost:1/nope.xml";
    CHECK_THROWS(loadWmts(dead), SourceError);
    CHECK_THROWS(listWmtsLayers("http://localhost:1/nope.xml"), SourceError);

    std::cout << "--- Through the LayerManager ---\n";
    LayerManager manager;
    std::vector<LayerEvent> events;
    manager.setListener([&](const LayerEvent& e) { events.push_back(e); });

    const LayerId id = manager.importLayer(source);
    CHECK(id != InvalidLayerId);
    CHECK(events.size() == 1 && events[0].type == LayerEventType::Added && events[0].id == id);

    const LayerInfo info = manager.getLayerInfo(id);
    CHECK(info.kind == LayerKind::Raster);
    CHECK(info.featureCount == 0);
    CHECK(near(info.extent[0], 651000) && near(info.extent[3], 6862000));

    const RasterData& raster = manager.getRasterData(id);
    CHECK(raster.width == 512 && raster.height == 256);
    CHECK(raster.layer_count == 4 && raster.pixels.size() == 4u);
    CHECK(raster.pixels[0].size() == 512u * 256u);

    CHECK_THROWS(manager.exportLayer(id, "/tmp/geoback_wmts_export.shp"), ExportError);

    const std::size_t eventsBefore = events.size();
    CHECK_THROWS(manager.importLayer(SourceDescriptor::wmts("http://localhost:1/nope.xml", "", 0, 0, 10, 10)),
                 SourceError);
    CHECK(manager.listLayers().size() == 1 && events.size() == eventsBefore);  // failed import leaves no trace

    manager.removeLayer(id);
    CHECK(events.back().type == LayerEventType::Removed && events.back().id == id);
    CHECK_THROWS(manager.getRasterData(id), LayerNotFound);

    std::cout << (failures == 0 ? "\nALL OK\n" : "\nFAILURES\n");
    return failures == 0 ? 0 : 1;
}
