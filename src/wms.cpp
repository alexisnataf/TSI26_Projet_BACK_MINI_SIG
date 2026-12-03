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
    CSLConstList subdatasets = dataset->GetMetadata("SUBDATASETS");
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

WmsImage getWmsImage(const std::string& url, const std::string& layer,
    double minX, double minY, double maxX, double maxY,
    int width, int height)
{
WmsImage image;
GDALAllRegister();

// GetMap request for one layer on the asked area, in Lambert-93
std::string request = "WMS:" + url + "?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetMap"
+ "&LAYERS=" + layer
+ "&CRS=EPSG:2154"
+ "&BBOX=" + std::to_string(minX) + "," + std::to_string(minY) + ","
  + std::to_string(maxX) + "," + std::to_string(maxY);

GDALDataset* dataset = (GDALDataset*) GDALOpen(request.c_str(), GA_ReadOnly);
if (dataset == nullptr) {
std::cerr << "Could not open the WMS layer: " << layer << std::endl;
return image;
}

image.width = width;
image.height = height;
image.pixels.resize(width * height * 4, 255); // alpha = 255 by default

// read each band (R, G, B, and A if there is one) into the pixel array
int nbBands = dataset->GetRasterCount();
for (int b = 1; b <= nbBands && b <= 4; b++) {
GDALRasterBand* band = dataset->GetRasterBand(b);
CPLErr err = band->RasterIO(GF_Read, 0, 0,
                   dataset->GetRasterXSize(), dataset->GetRasterYSize(),
                   image.pixels.data() + (b - 1), width, height,
                   GDT_Byte, 4, width * 4);
if (err != CE_None) {
std::cerr << "Error while reading band " << b << std::endl;
}
}

GDALClose(dataset);
return image;
}

}