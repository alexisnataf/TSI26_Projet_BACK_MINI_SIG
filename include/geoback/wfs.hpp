#pragma once
#include <string>
#include <vector>

namespace geoback {

// Returns the names of the layers of a WFS server
std::vector<std::string> getWfsLayers(const std::string& url);

}