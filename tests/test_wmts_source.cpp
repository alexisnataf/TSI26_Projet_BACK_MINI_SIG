// Test manuel de l'import WMTS via LayerManager (il faut un serveur) :
//   python3 tests/mock/mock_wmts_server.py 8089 &      (faux serveur local, sans internet)
//   ./test_wmts_source [url_capabilities]
#include "test_utils.h"

#include "geoback/error.h"
#include "geoback/layer_manager.h"
#include <ogr_spatialref.h>
#include "sources/wmts_source.h"

#include <string>

using namespace geoback;
using namespace testutils;

int main(int argc, char** argv) {
    const std::string url = argc > 1 ? argv[1] : "http://localhost:8089/WMTSCapabilities.xml";

    std::cout << "--- Couches du serveur ---\n";
    const auto layers = listWmtsLayers(url);
    CHECK(!layers.empty());
    if (layers.empty()) return summary();

    std::cout << "--- Zone carrée de 2 km autour de Paris (Lambert-93) ---\n";
    LayerManager manager;
    const auto square = SourceDescriptor::wmts(url, layers[0].id, 651000, 6861000, 653000, 6863000);
    const auto id = manager.importLayer(square);
    const auto& image = manager.getRasterData(id);
    const auto info = manager.getLayerInfo(id);
    CHECK(info.kind == LayerKind::Raster);
    CHECK(info.source.type == SourceType::Wmts);
    CHECK(info.crsWkt == image.crsWkt);
    CHECK(image.width == 2048 && image.height == 2048);
    CHECK(image.pixels.size() == 2048u * 2048u * 4u);
    CHECK(near(image.extent[0], 651000) && near(image.extent[3], 6863000));
    CHECK(near(image.extent[1], 6861000) && near(image.extent[2], 653000));
    OGRSpatialReference crs;
    CHECK(crs.SetFromUserInput(image.crsWkt.c_str()) == OGRERR_NONE);
    const char* code = crs.GetAuthorityCode(nullptr);
    CHECK(code && std::string(code) == "2154");
    CHECK(image.pixels[(1024 * 2048 + 1024) * 4 + 3] == 255);  // centre : couche mondiale, opaque

    std::cout << "--- Zone deux fois plus large que haute : mêmes proportions ---\n";
    SourceDescriptor wide = square;
    wide.bbox[0] = 650000; wide.bbox[2] = 654000;  // 4 km x 2 km
    const auto& wideImage = manager.getRasterData(manager.importLayer(wide));
    CHECK(wideImage.width == 2048 && wideImage.height == 1024);

    std::cout << "--- Erreurs ---\n";
    SourceDescriptor noUrl = square;
    noUrl.location = "";
    CHECK_THROWS(manager.importLayer(noUrl), SourceError);

    SourceDescriptor reversed = square;
    reversed.bbox[0] = 653000; reversed.bbox[2] = 651000;
    CHECK_THROWS(manager.importLayer(reversed), SourceError);

    SourceDescriptor dead = square;
    dead.location = "http://localhost:1/nope.xml";
    CHECK_THROWS(manager.importLayer(dead), SourceError);
    CHECK_THROWS(listWmtsLayers("http://localhost:1/nope.xml"), SourceError);

    CHECK(manager.listLayers().size() == 2);
    return summary();
}
