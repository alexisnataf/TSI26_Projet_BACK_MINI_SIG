#include "ImportGeoTiff.cpp"

#include <errno.h>
#include <iostream>


int main()
{
    std::cout<<"Test d'ouverture de GeoTiff \n";
    std::cout<<"Retour de la fonction : "<<LoaderGeoTiff(2,"/home/formation/Documents/projet_decembre/TSI26_Projet_BACK_MINI_SIG/tests/geoTiff/La_Reunion.tif")<<"\n";
    return 0;
}
