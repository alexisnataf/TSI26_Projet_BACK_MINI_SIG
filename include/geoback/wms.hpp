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

}