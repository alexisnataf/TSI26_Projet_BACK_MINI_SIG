#include "LoaderGeoTiff.cpp"

#include <errno.h>
#include <iostream>


int main()
{
    LoaderGeoTiff  loader;
    loader.load("/home/formation/Documents/projet_decembre/TSI26_Projet_BACK_MINI_SIG/tests/geoTiff/flood.tif");
    std::cout<<"Ouverture du fichier réussi\n";
    std::cout<<"Taille du fichier "<<loader.GetWidth()<<" "<<loader.GetHeight()<<"\n";
    std::cout<<"Le fichier a "<<loader.GetLayerCount()<<" couches\n";
    std::cout<<"Son système de projection est "<<loader.GetProjectionRef()<<"\n";
    int zero=0;
    int non_zero=0;
    int x = loader.GetWidth();
    int y = loader.GetHeight();
    float* buffer=loader.BufferRasterLayer(2);
    for (int i=0;i<x*y;i++){
              if(*(buffer+i)){zero+=1;}
              else{non_zero+=1;}
          }
          std::cout<<"Il y a "<<zero<<" zeros et "<<non_zero<<" non zeros dans pafScanline\n";

    return 0;
}
