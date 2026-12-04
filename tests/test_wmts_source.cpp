// Test MANUEL de l'adaptateur WMTS (il faut un serveur) :
//   python3 tests/mock/mock_wmts_server.py 8089 &      (faux serveur local, sans internet)
//   ./test_wmts_source [url_capabilities]
#include "test_utils.h"

#include "geoback/error.h"
#include "sources/wmts_source.h"

#include <string>

using namespace geoback;
using namespace testutils;

int main(int argc, char** argv) {
    const std::string url = argc > 1 ? argv[1] : "http://localhost:8089/WMTSCapabilities.xml";

    std::cout << "--- Couches du serveur ---\n";
    const auto layers = listWmtsLayers(url);
    CHECK(!layers.empty());

    std::cout << "--- Zone carrée de 2 km autour de Paris (Lambert-93) ---\n";
    SourceDescriptor square;
    square.location = url;
    square.layerName = layers[0].id;
    square.bbox[0] = 651000; square.bbox[1] = 6861000; square.bbox[2] = 653000; square.bbox[3] = 6863000;
    const WmtsRaster image = loadWmts(square);
    CHECK(image.width == 2048 && image.height == 2048);
    CHECK(image.rgba.size() == 2048u * 2048u * 4u);
    CHECK(near(image.extent[0], 651000) && near(image.extent[3], 6863000));
    CHECK(image.crsWkt.find("2154") != std::string::npos);
    CHECK(image.rgba[(1024 * 2048 + 1024) * 4 + 3] == 255);  // centre : couche mondiale, opaque

    std::cout << "--- Zone deux fois plus large que haute : mêmes proportions ---\n";
    SourceDescriptor wide = square;
    wide.bbox[0] = 650000; wide.bbox[2] = 654000;  // 4 km x 2 km
    const WmtsRaster wideImage = loadWmts(wide);
    CHECK(wideImage.width == 2048 && wideImage.height == 1024);

    std::cout << "--- Erreurs ---\n";
    SourceDescriptor noUrl = square;
    noUrl.location = "";
    CHECK_THROWS(loadWmts(noUrl), SourceError);

    SourceDescriptor reversed = square;
    reversed.bbox[0] = 653000; reversed.bbox[2] = 651000;
    CHECK_THROWS(loadWmts(reversed), SourceError);

    SourceDescriptor dead = square;
    dead.location = "http://localhost:1/nope.xml";
    CHECK_THROWS(loadWmts(dead), SourceError);
    CHECK_THROWS(listWmtsLayers("http://localhost:1/nope.xml"), SourceError);

    std::cout << (failures == 0 ? "\nTOUT OK\n" : "\nÉCHECS\n");
    return failures == 0 ? 0 : 1;
}
