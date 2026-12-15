// geoback/aspect.h
#pragma once

#include "geoback/source_descriptor.h"

#include <string>

namespace geoback {

// Direction de la pente (aspect) calculée à partir d'un raster DEM (données altimétrique).
class RasterAspect {
public:
    // Calcule l'aspect et écrit un nouveau GeoTIFF. geoback::Error en cas d'échec.
    void compute(const SourceDescriptor& input, const std::string& outPath);
};

}  // namespace geoback   