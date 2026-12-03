#pragma once
#include <string>
#include <vector>

namespace geoback {

// A layer available on a WMS server
struct WmsLayer {
    std::string name;   // GDAL connection string of the layer
    std::string title;  // readable title
};

// Returns the list of layers of a WMS server (GetCapabilities)
std::vector<WmsLayer> getWmsLayers(const std::string& url);

// An image downloaded from a WMS server
struct WmsImage {
    int width = 0;
    int height = 0;
    std::vector<unsigned char> pixels; // RGBA, 4 bytes per pixel
};

// Downloads the image of a WMS layer on a given area (coordinates in EPSG:2154)
WmsImage getWmsImage(const std::string& url, const std::string& layer, double minX, double minY, double maxX, double maxY, int width, int height);

}