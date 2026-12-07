#include <gdal_priv.h>
#include <errno.h>
#include <iostream>
#include <typeinfo>
#include <cpl_string.h>
#include "LoaderGeoTiff.h"
#include "common/gdal_utils.h"
#include "geoback/error.h"





geoback::RasterData LoaderGeoTiff::load(std::string file_path){
    /////////////////Opening the file/////////////////////

    const char* pszFilename = file_path.c_str();
    GDALDatasetUniquePtr poDataset;
    //geoback::ensureGdalRegistered();
    GDALAllRegister();
    const GDALAccess eAccess = GA_ReadOnly;
    poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));
    //std::cout<<"Fichier ouvert\n";
    

    //////////////////////Récupère les différents paramètres du fichier//////////////////////
    geoback::RasterData data;
    data.width = poDataset->GetRasterXSize();
    data.height = poDataset->GetRasterYSize();
    //std::cout<<"Taille fichier récupérée\n";
    

    if (const OGRSpatialReference* srs = poDataset->GetSpatialRef()) {
        char* wkt = nullptr;
        if (srs->exportToWkt(&wkt) == OGRERR_NONE && wkt) data.crsWkt = wkt;
        CPLFree(wkt);
    }
    //std::cout<<"Système de référence en WKT récupérée";
    data.layer_count=poDataset->GetRasterCount();
    //std::cout<<"Nombre de couche récupéré";

    double geotransform[6];
    poDataset->GetGeoTransform(geotransform); //Récupération des coordonnées du raster

    data.x_upper_left=geotransform[0];
    data.y_upper_left=geotransform[3];
    data.we_resolution=geotransform[1];
    data.ns_resolution=geotransform[5];

    //std::cout<<"Récupération des coordonnées du raster terminée";

    ///////////////////////////Récupération des pixels/////////////////////////////////

    GDALRasterBand *poBand;

    //poBand = poDataset->GetRasterBand(layer_index);

    GDALDataType datatype = poBand->GetRasterDataType();

    //int x=width;
    //int y=height;

    //float *pafScanline= (float*) CPLMalloc(sizeof(float)*x*y);
    data.pixels.assign(static_cast<std::size_t>(data.width) * data.height * data.layer_count,255);

    ///// A Finir //////

    for (int band=1;band<data.layer_count+1;band++){
        const CPLErr err = poDataset->GetRasterBand(band)->RasterIO(
            GF_Read,
            0, 0,
            data.width, data.height,
            data.pixels.data() + band,
            data.width, data.height,
            GDT_Byte,
            data.layer_count, static_cast<GSpacing>(data.width) * data.layer_count);
        if (err != CE_None) {
            //throw geoback::SourceError("Lecture de l'image impossible : " + file_path + " (" +
            //                  geoback::lastGdalError("erreur de chargement") + ")");
        }
    //     poBand->RasterIO(GF_Read, //Mode lecture ou écriture
    //                  0,0, // Offset en X et en Y pour le début de la lecture
    //                  x,y, // Taille en X et en Y pour la lecture
    //                  pafScanline, // Memory buffer the data is read into or written from
    //                  x,y, // Taille du buffer en X et en Y
    //                  datatype, // Type de données dans le buffer
    //                  0,0); // Normalement 0, servent à controler l'accès aux données du buffer
    // return pafScanline;
    }
    //std::cout<<"Pixels récupérés";
    
    
    return data;



    // const char* pszFilename = file_path.c_str();
    // GDALDatasetUniquePtr poDataset;
    // GDALAllRegister();
    // const GDALAccess eAccess = GA_ReadOnly;
    // poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));
    // if (!poDataset)
    // {
    //     //handle error
    // }

    // layer_count=poDataset->GetRasterCount();
    // projection_ref = poDataset->GetProjectionRef();
    // width = poDataset->GetRasterXSize();
    // height = poDataset->GetRasterYSize();
    // file=file_path;
    // poDataset->GetGeoTransform(geotransform);
    // GDALClose(&poDataset);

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
