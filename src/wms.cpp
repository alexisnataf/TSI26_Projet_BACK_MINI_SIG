#include "geoback/wms.hpp"
#include <gdal_priv.h>
#include <cpl_string.h>
#include <iostream>

namespace geoback {

std::vector<WmsLayer> getWmsLayers(const std::string& url)
{
    std::vector<WmsLayer> layers;
    GDALAllRegister();

    // "WMS:" tells GDAL to use its WMS driver
    std::string request = "WMS:" + url + "?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetCapabilities";
    GDALDataset* dataset = (GDALDataset*) GDALOpen(request.c_str(), GA_ReadOnly);

    if (dataset == nullptr) {
        std::cerr << "Could not connect to the WMS server: " << url << std::endl;
        return layers;
    }

    // GDAL gives each WMS layer as a "subdataset"
    char** subdatasets = dataset->GetMetadata("SUBDATASETS");
    int i = 1;
    while (true) {
        std::string key = "SUBDATASET_" + std::to_string(i);
        const char* name = CSLFetchNameValue(subdatasets, (key + "_NAME").c_str());
        const char* title = CSLFetchNameValue(subdatasets, (key + "_DESC").c_str());

        if (name == nullptr) {
            break; // no more layers
        }

        WmsLayer layer;
        layer.name = name;
        if (title != nullptr) {
            layer.title = title;
        }
        layers.push_back(layer);
        i++;
    }

    GDALClose(dataset);
    return layers;
}

}