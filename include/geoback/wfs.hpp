#pragma once
#include <map>
#include <string>
#include <vector>

namespace geoback {

struct Point2D {
    double x;
    double y;
};

// An object from a WFS server (building, road...)
struct WfsFeature {
    std::vector<std::vector<Point2D>> parts;        // lines or polygon outlines, in EPSG:2154
    std::map<std::string, std::string> attributes;  // attribute name -> value
};

// Returns the names of the layers of a WFS server
std::vector<std::string> getWfsLayers(const std::string& url);

// Downloads the objects of a WFS layer on a given area (coordinates in EPSG:2154)
std::vector<WfsFeature> getWfsFeatures(const std::string& url, const std::string& layerName,
                                       double minX, double minY, double maxX, double maxY);

}