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
    //geoback::ensureGdalRegistered(); // Permet de ne charger GDAL qu'une fois mais l'import de la fonction ne marche pas pour une raison que je ne comprends pas, idéallement il faudrait décommenter cette ligne et suprrimer la suivante
    GDALAllRegister();
    const GDALAccess eAccess = GA_ReadOnly;
    poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));
    

    //////////////////////Récupère les différents paramètres du fichier//////////////////////
    geoback::RasterData data;
    data.width = poDataset->GetRasterXSize();
    data.height = poDataset->GetRasterYSize();

    

    if (const OGRSpatialReference* srs = poDataset->GetSpatialRef()) {
        char* wkt = nullptr;
        if (srs->exportToWkt(&wkt) == OGRERR_NONE && wkt) data.crsWkt = wkt;
        CPLFree(wkt);
    }
    data.layer_count=poDataset->GetRasterCount();


    double geotransform[6];
    poDataset->GetGeoTransform(geotransform); //Récupération des coordonnées du raster

    data.x_upper_left=geotransform[0];
    data.y_upper_left=geotransform[3];
    data.we_resolution=geotransform[1];
    data.ns_resolution=geotransform[5];



    ///////////////////////////Récupération des pixels/////////////////////////////////

    

    //data.pixels.assign(static_cast<std::size_t>(data.width) * data.height * data.layer_count,255);
    std::cout<<"ICI ?\n";
    GDALRasterBand *poBand;
    for (int band=1;band<data.layer_count+1;band++){
        //std::vector<float> bande(data.width*data.height);
        data.pixels.push_back({});
        data.pixels[band-1].assign(static_cast<std::size_t>(data.width) * data.height ,255);
        poBand = poDataset->GetRasterBand(band);
        GDALDataType datatype = poBand->GetRasterDataType();
        std::cout<<"?????\n";
        const CPLErr err = poBand->RasterIO(
            GF_Read,
            0, 0,
            data.width, data.height,
            data.pixels[band-1].data(),
            data.width, data.height,
            datatype,
            0, 0);
        std::cout<<"LA ?\n";
        //data.pixels.push_back(bande);
        // Vérifie si le fichier a pu s'ouvrir, comme pour la ligne au début à décommenter si arriver à importer la fonction depuis gdal_utils.h
        // if (err != CE_None) { 
        //     throw geoback::SourceError("Lecture de l'image impossible : " + file_path + " (" +
        //                       geoback::lastGdalError("erreur de chargement") + ")");
        // }
    
    }  
    return data;

}
