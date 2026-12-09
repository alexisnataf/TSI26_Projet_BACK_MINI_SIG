#pragma once

#include "geoback/source_descriptor.h"
#include "geoback/vector_data.h"

#include <string>

namespace geoback {

// ZoneTampon autour des entités d'une couche, calculée à partir des VectorData de VectorLoader.
class ZoneTampon {
public:
    // Charge la couche, agrandit chaque géométrie de `distance` unités
    // et écrit un NOUVEAU shapefile. geoback::Error en cas d'échec.
    void compute(const SourceDescriptor& input,
                 double distance,
                 const std::string& outPath);

private:
    void write(const VectorData& a, double distance, const std::string& outPath);
};

}  // namespace geoback