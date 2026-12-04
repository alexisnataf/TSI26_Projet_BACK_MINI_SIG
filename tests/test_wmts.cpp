// Manual test: ./build/test_wmts [capabilities_url] [layer]
// With no argument => local mock server (python3 tests/mock/mock_wmts_server.py 8089)
#include "geoback/wmts.hpp"
#include <iostream>

int main(int argc, char** argv) {
    const std::string url   = argc > 1 ? argv[1] : "http://localhost:8089/WMTSCapabilities.xml";
    std::string       layer = argc > 2 ? argv[2] : "";
    int fails = 0;
    auto check = [&](bool ok, const char* what) {
        std::cout << (ok ? "[ OK ] " : "[FAIL] ") << what << "\n"; if (!ok) ++fails; };

    std::string err;
    auto layers = geoback::WmtsClient::listLayers(url, &err);
    check(!layers.empty(), "listLayers");
    for (auto& l : layers) std::cout << "       - " << l.id << " : " << l.title << "\n";
    if (layers.empty()) { std::cerr << err << "\n"; return 1; }
    if (layer.empty()) layer = layers[0].id;

    geoback::WmtsClient w;
    check(w.open({url, layer}), "open");
    if (!w.isOpen()) { std::cerr << w.lastError() << "\n"; return 1; }

    auto info = w.info();
    std::cout << "       " << info.width << "x" << info.height << " px, " << info.bands << " bands\n";
    check(info.width > 0 && info.bands >= 3, "info()");

    // area in the centre, 1/4 of the extent
    double cx = (info.extent.minX + info.extent.maxX) / 2, cy = (info.extent.minY + info.extent.maxY) / 2;
    double dx = (info.extent.maxX - info.extent.minX) / 8, dy = (info.extent.maxY - info.extent.minY) / 8;
    geoback::wmts::BBox bb{cx - dx, cy - dy, cx + dx, cy + dy};

    auto img = w.readRegion(bb, 256, 256);
    check(!img.empty() && img.pixels.size() == 256u * 256u * img.bands, "readRegion");
    check(w.exportToFile("test_out.png", bb, 512, 512), "exportToFile PNG");
    check(w.exportToFile("test_out.tif", bb, 512, 512), "exportToFile GTiff");
    // area larger than the extent: must not fail, the outside stays empty
    geoback::wmts::BBox big{info.extent.minX - dx * 4, info.extent.minY - dy * 4,
                            info.extent.maxX + dx * 4, info.extent.maxY + dy * 4};
    auto imgBig = w.readRegion(big, 128, 128);
    check(!imgBig.empty() && imgBig.pixels[0] == 0 && imgBig.pixels[3] == 0, "area beyond the extent is clipped (transparent border)");
    check(w.readRegion({info.extent.maxX + 10, info.extent.maxY + 10, info.extent.maxX + 20, info.extent.maxY + 20}, 8, 8).pixels.size() == 8u*8u*info.bands, "area entirely outside the layer => empty image");
    check(!w.readRegion({1, 1, 0, 0}, 10, 10).pixels.size(), "invalid extent rejected");

    geoback::WmtsClient bad;
    check(!bad.open({"http://localhost:1/nope.xml", "x"}), "dead URL => false");
    std::cout << "       error: " << bad.lastError() << "\n";

    std::cout << (fails ? "FAILURES\n" : "ALL OK\n");
    return fails;
}