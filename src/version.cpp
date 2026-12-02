#include "geoback/version.hpp"
#include <gdal_priv.h>

namespace geoback {
    std::string gdalVersion() {
    return GDALVersionInfo("--version");
    }
}