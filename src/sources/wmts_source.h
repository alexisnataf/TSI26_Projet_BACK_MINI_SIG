#pragma once

// PRIVATE header: only used by layer_manager.cpp and the internal tests.
#include "geoback/raster_data.h"
#include "geoback/source_descriptor.h"

#include <string>
#include <vector>

namespace geoback {

// A layer advertised by a WMTS server.
struct WmtsLayerEntry {
    std::string id;     // goes into SourceDescriptor::layerName ("" = the server's only layer)
    std::string title;  // human-readable title
};

// Layers of a WMTS server (GetCapabilities). `url` = address of the GetCapabilities.
// Throws SourceError if the server is unreachable or has no layer.
std::vector<WmtsLayerEntry> listWmtsLayers(const std::string& url);

// Downloads a WMTS layer over the requested extent (source.bbox, Lambert-93) and
// reprojects it to Lambert-93. The image is source.imageWidth x source.imageHeight pixels,
// like the WMS: the caller picks a size matching the extent's proportions.
// Areas outside the layer are transparent.
// Throws SourceError if the URL, extent or image size is invalid, the server is
// unreachable, or the layer is missing (server with several layers).
RasterData loadWmts(const SourceDescriptor& source);

}  // namespace geoback
