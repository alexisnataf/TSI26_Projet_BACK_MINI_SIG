#include "ImportGeoTiff.cpp"

#include <errno.h>
#include <iostream>


int main()
{
    std::cout<<"Test";
    std::cout<<LoaderGeoTiff(2,"/home/formation/Documents/projet_decembre/TSI26_Projet_BACK_MINI_SIG/tests/geoTiff/La_Reunion.tif");
    return 0;
}
