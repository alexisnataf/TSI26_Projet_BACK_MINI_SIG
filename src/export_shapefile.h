#pragma once

#include "geoback/loader_shapefile.h"
#include <string>
#include <gdal_priv.h>

namespace geoback {

class ShapefileExporter {
public:
    static void exportToFile(const ShapeData& data, const std::string& path);

private:
    static void writeLayer(const ShapeData& data,
                           const std::string& outPath,
                           OGRwkbGeometryType geomType);
};

}
