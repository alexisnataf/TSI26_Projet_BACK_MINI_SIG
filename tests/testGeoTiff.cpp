#include "LoaderGeoTiff.cpp"

#include <errno.h>
#include <iostream>


int main()
{
    std::cout<<"Test d'ouverture de GeoTiff \n";
    GDALDatasetUniquePtr poDataset;
    poDataset = LoaderGeoTiff("/home/formation/Documents/projet_decembre/TSI26_Projet_BACK_MINI_SIG/tests/geoTiff/La_Reunion.tif");
    std::cout<<"Le système de projection est : "<<poDataset->GetProjectionRef()<<"\n";
    return 0;
}
