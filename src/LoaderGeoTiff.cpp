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
<<<<<<< HEAD
    geoback::ensureGdalRegistered(); // Permet de ne charger GDAL qu'une fois mais l'import de la fonction ne marche pas pour une raison que je ne comprends pas, idéallement il faudrait décommenter cette ligne et suprrimer la suivante
    //GDALAllRegister();
=======
    geoback::ensureGdalRegistered(); 
>>>>>>> e7ce6dcc69243c4f780f7eb80c0ae42899a160a7
    const GDALAccess eAccess = GA_ReadOnly;
    poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));
    

    //////////////////////Récupère les différents paramètres du fichier//////////////////////
    
    geoback::RasterData data;

    data.layer_count=poDataset->GetRasterCount();
    data.width = poDataset->GetRasterXSize();
    data.height = poDataset->GetRasterYSize();
    if (data.layer_count == 0 || data.width == 0 || data.height==0) {
        throw geoback::SourceError("Image Raster vide : " + file_path);
    }
    

    

    if (const OGRSpatialReference* srs = poDataset->GetSpatialRef()) {
        char* wkt = nullptr;
        if (srs->exportToWkt(&wkt) == OGRERR_NONE && wkt) data.crsWkt = wkt;
        CPLFree(wkt);
    }
    


    double geotransform[6];
    poDataset->GetGeoTransform(geotransform); //Récupération des coordonnées du raster

    data.x_upper_left=geotransform[0];
    data.y_upper_left=geotransform[3];
    data.we_resolution=geotransform[1];
    data.ns_resolution=geotransform[5];
    data.row_rotation=geotransform[2];
    data.column_rotation=geotransform[4];



    ///////////////////////////Récupération des pixels/////////////////////////////////

    


    GDALRasterBand *poBand;
    for (int band=1;band<data.layer_count+1;band++){
        data.pixels.push_back({});
        data.pixels[band-1].assign(static_cast<std::size_t>(data.width) * data.height ,255);
        poBand = poDataset->GetRasterBand(band);
        //GDALDataType datatype = poBand->GetRasterDataType();
        const CPLErr err = poBand->RasterIO(
            GF_Read,
            0, 0,
            data.width, data.height,
            data.pixels[band-1].data(),
            data.width, data.height,
            GDT_Float32,
            0, 0);
        
        if (err != CE_None) { 
            throw geoback::SourceError("Lecture de l'image impossible : " + file_path + " (" +
                              geoback::lastGdalError("erreur de chargement") + ")");
        }
    
    }  
    return data;

}
