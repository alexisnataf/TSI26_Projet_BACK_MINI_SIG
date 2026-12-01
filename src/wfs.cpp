#include "geoback/wfs.hpp"
#include <gdal_priv.h>
#include <ogrsf_frmts.h>
#include <iostream>

namespace geoback {

std::vector<std::string> getWfsLayers(const std::string& url)
{
    std::vector<std::string> names;
    GDALAllRegister();

    // "WFS:" tells GDAL to use its WFS driver (vector data)
    std::string request = "WFS:" + url;
    GDALDataset* dataset = (GDALDataset*) GDALOpenEx(request.c_str(), GDAL_OF_VECTOR,
                                                     nullptr, nullptr, nullptr);
    if (dataset == nullptr) {
        std::cerr << "Could not connect to the WFS server: " << url << std::endl;
        return names;
    }

    // each WFS feature type is a layer for GDAL
    for (int i = 0; i < dataset->GetLayerCount(); i++) {
        OGRLayer* layer = dataset->GetLayer(i);
        names.push_back(layer->GetName());
    }

    GDALClose(dataset);
    return names;
}

}