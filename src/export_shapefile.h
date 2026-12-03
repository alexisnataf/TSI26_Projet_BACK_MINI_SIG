#pragma once

#include "geoback/vector_data.h"
#include <string>
#include <gdal_priv.h>

namespace geoback {

class ShapefileExporter {
public:
    static void exportToFile(const VectorData& data, const std::string& path);

private:
    static void writeLayer(const VectorData& data,
                           const std::string& outPath,
                           OGRwkbGeometryType geomType);
};

}
