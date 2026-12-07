#include "gdal_priv.h"
#include <string>
#include "geoback/raster_data.h"

class LoaderGeoTiff{
public:
    geoback::RasterData load(std::string file_path);

};
