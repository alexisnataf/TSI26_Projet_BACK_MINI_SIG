#include "gdal_priv.h"
#include <string>

class LoaderGeoTiff{
public:
    void load(std::string file_path);
    int GetWidth();
    int GetHeight();
    int GetLayerCount();
    std::string GetProjectionRef();
    float* BufferRasterLayer(int layer_index);
    double* GetGeoTransform();

private:
    int layer_count;
    std::string projection_ref;
    int width;
    int height;
    std::string file;
    double * geotransform;

};
