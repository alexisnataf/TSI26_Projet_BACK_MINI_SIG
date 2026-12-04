#include <gdal_priv.h>
#include <errno.h>
#include <iostream>
#include <typeinfo>
#include <cpl_string.h>
#include "LoaderGeoTiff.h"



geoback::RasterData LoaderGeoTiff(std::string file_path){
    
    const char* pszFilename = file_path.c_str();
    GDALDatasetUniquePtr poDataset;
    GDALAllRegister();
    const GDALAccess eAccess = GA_ReadOnly;
    poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));
    
    geoback::RasterData data;
    data.width = poDataset->GetRasterXSize();
    data.height = poDataset->GetRasterYSize();
    

    if (const OGRSpatialReference* srs = poDataset->GetSpatialRef()) {
        char* wkt = nullptr;
        if (srs->exportToWkt(&wkt) == OGRERR_NONE && wkt) data.crsWkt = wkt;
        CPLFree(wkt);
    }
    data.layer_count=poDataset->GetRasterCount();

    double* geotransform;
    poDataset->GetGeoTransform(geotransform); //Récupération des coordonnées du raster

    data.x_upper_left=geotransform[0];
    data.y_upper_left=geotransform[3];
    data.we_resolution=geotransform[1];
    data.ns_resolution=geotransform[5];
    
    return data;
}

void LoaderGeoTiff::load(std::string file_path){
    /////////////////Opening the file/////////////////////


    const char* pszFilename = file_path.c_str();
    GDALDatasetUniquePtr poDataset;
    GDALAllRegister();
    const GDALAccess eAccess = GA_ReadOnly;
    poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));
    if (!poDataset)
    {
        //handle error
    }

    layer_count=poDataset->GetRasterCount();
    projection_ref = poDataset->GetProjectionRef();
    width = poDataset->GetRasterXSize();
    height = poDataset->GetRasterYSize();
    file=file_path;
    poDataset->GetGeoTransform(geotransform);
    GDALClose(&poDataset);

}

// float *LoaderGeoTiff::BufferRasterLayer(int layer_index){
//     const char* pszFilename = file.c_str();
//     GDALDatasetUniquePtr poDataset;
//     GDALAllRegister();
//     const GDALAccess eAccess = GA_ReadOnly;
//     poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));

//     GDALRasterBand *poBand;

//     poBand = poDataset->GetRasterBand(layer_index);

//     GDALDataType datatype = poBand->GetRasterDataType();

//     int x=width;
//     int y=height;

//     float *pafScanline= (float*) CPLMalloc(sizeof(float)*x*y);

//     poBand->RasterIO(GF_Read, //Mode lecture ou écriture
//                      0,0, // Offset en X et en Y pour le début de la lecture
//                      x,y, // Taille en X et en Y pour la lecture
//                      pafScanline, // Memory buffer the data is read into or written from
//                      x,y, // Taille du buffer en X et en Y
//                      datatype, // Type de données dans le buffer
//                      0,0); // Normalement 0, servent à controler l'accès aux données du buffer
//     return pafScanline;
// }

int LoaderGeoTiff::GetWidth(){
    return width;
}

int LoaderGeoTiff::GetHeight(){
    return height;
}

int LoaderGeoTiff::GetLayerCount(){
    return layer_count;
}

std::string LoaderGeoTiff::GetProjectionRef(){
    return projection_ref;
}

double* LoaderGeoTiff::GetGeoTransform(){
    return geotransform;
}
