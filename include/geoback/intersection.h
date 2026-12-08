#pragma once

#include "geoback/source_descriptor.h"
#include "geoback/vector_data.h"

#include <string>

namespace geoback {

// Intersection de deux couches, calculée à partir des VectorData de VectorLoader.
class Intersection {
public:
    // Charge les deux couches, découpe `input` par les polygones de `mask`
    // et écrit un NOUVEAU shapefile. geoback::Error en cas d'échec.
    void compute(const SourceDescriptor& input, const SourceDescriptor& mask,
                 const std::string& outPath);

private:
    void write(const VectorData& a, const VectorData& b, const std::string& outPath);
};

}  // namespace geoback