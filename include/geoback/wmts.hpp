#pragma once
// ============================================================================
//  geoback / WMTS: loading data from a WMTS (Web Map Tile Service) stream
//  Author: Rihani26
//
//  Principle: relies on GDAL's WMTS driver. No extra dependency.
//
//  Typical usage:
//     auto layers = geoback::WmtsClient::listLayers(url);      // 1. discover
//     geoback::WmtsClient wmts;
//     wmts.open({url, layers[0].id});                          // 2. open
//     auto info = wmts.info();                                 // 3. metadata
//     auto img  = wmts.readRegion(bbox, 512, 512);             // 4. pixels (frontend)
//     wmts.exportToFile("out.png", bbox, 1024, 1024);          // 5. or a file
// ============================================================================
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace geoback {
namespace wmts {

// --- Parameters to open a stream -------------------------------------------
struct Config {
    std::string url;                 // GetCapabilities URL (or service URL)
    std::string layer;               // layer identifier
    std::string tileMatrixSet;       // optional (e.g. "PM", "EPSG:3857"); empty = default
    std::string style;               // optional; empty = default
    std::string format;              // optional (e.g. "image/png"); empty = default
    int         timeoutSec = 30;     // network timeout
};

// --- A layer advertised by the server --------------------------------------
struct LayerInfo {
    std::string id;                  // to give to Config::layer
    std::string title;
};

// --- Rectangular extent in the stream's CRS (see DatasetInfo::crsWkt) ------
struct BBox {
    double minX = 0, minY = 0, maxX = 0, maxY = 0;
};

// --- Metadata of the opened stream -----------------------------------------
struct DatasetInfo {
    int         width = 0, height = 0;   // raster size at the maximum level (px)
    int         bands = 0;               // 3 = RGB, 4 = RGBA
    std::string crsWkt;                  // coordinate reference system (WKT)
    BBox        extent;                  // full extent
    int         overviewCount = 0;       // number of lower zoom levels
};

// --- Retrieved image: bytes in memory, to hand to the frontend -------------
struct Image {
    int width = 0, height = 0, bands = 0;
    std::vector<std::uint8_t> pixels;    // interleaved: R,G,B,(A) per pixel
    bool empty() const { return pixels.empty(); }
};

} // namespace wmts

// ============================================================================
class WmtsClient {
public:
    WmtsClient();
    ~WmtsClient();
    WmtsClient(const WmtsClient&)            = delete;   // owns a GDAL resource
    WmtsClient& operator=(const WmtsClient&) = delete;

    // Lists the layers of a server. Returns an empty vector and fills `error`
    // on failure.
    static std::vector<wmts::LayerInfo> listLayers(const std::string& url,
                                                   std::string* error = nullptr);

    // Opens a layer. false => see lastError().
    bool open(const wmts::Config& cfg);
    bool isOpen() const;
    void close();

    // Metadata (only valid if isOpen()).
    wmts::DatasetInfo info() const;

    // Reads an area into memory, resampled to outW x outH pixels.
    // Empty image + lastError() on failure.
    wmts::Image readRegion(const wmts::BBox& bbox, int outW, int outH);

    // Writes an area to a file ("PNG", "JPEG", "GTiff"...). Georeferenced if GTiff.
    bool exportToFile(const std::string& path, const wmts::BBox& bbox,
                      int outW, int outH, const std::string& driver = "");

    const std::string& lastError() const { return error_; }

private:
    void* ds_ = nullptr;     // GDALDataset* (hidden: the frontend does not need GDAL)
    std::string error_;
};

} // namespace geoback
