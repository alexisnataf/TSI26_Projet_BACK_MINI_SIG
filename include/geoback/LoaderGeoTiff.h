#include "gdal_priv.h"
#include <string>

class LoaderGeoTiff{
public:
    void load(std::string file_path);
    int GetWidth();
    int GetHeight();
    int GetLayerCount();
    const char* GetProjectionRef();
    float* BufferRasterLayer(int layer_index);

private:
    int layer_count;
    const char* projection_ref;
    int width;
    int height;
    std::string file;
};
