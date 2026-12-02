#include <gdal_priv.h>
#include <errno.h>
#include <iostream>


int LoaderGeoTiff(int argc, const std::string file)
{
    /////////////////Lecture du fichier GeoTiff/////////////////////
    
    //Pas sur de l'utilité de cette partie, juste copié le tutoriel pour ouvrir un raster de GDAL
    if (argc != 2){
        return EINVAL;
    }
    

    //Ouverture du fihcier
    const char* pszFilename = file.c_str();
    GDALDatasetUniquePtr poDataset;
    GDALAllRegister();
    const GDALAccess eAccess = GA_ReadOnly;
    poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));
    if (!poDataset)
    {
        //handle error
    }

    //Affichage d'informations sur le dataset
    std::cout<<"Le système de projection est : "<<poDataset->GetProjectionRef()<<"\n";

    return 0;
}
