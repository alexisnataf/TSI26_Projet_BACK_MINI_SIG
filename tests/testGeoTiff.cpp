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
    std::cout<<"La coordonnée x du pixel haut gauche est : "<<loader.GetGeoTransform()[0]<<"\n";// Coordonnée x du pixel haut gauche
    std::cout<<"La résolution west-est d'un pixel est : "<<loader.GetGeoTransform()[1]<<"\n";// Résolution west-est d'un pixel
    std::cout<<"Valeur nulle "<<loader.GetGeoTransform()[2]<<"\n";// 0
    std::cout<<"La coordonnée y du pixel haut gauche est : "<<loader.GetGeoTransform()[3]<<"\n";// Coordonnée y du pixel haut gauche
    std::cout<<"Valeur nulle "<<loader.GetGeoTransform()[4]<<"\n";// 0
    std::cout<<"La résolution nord-sud d'un pixel est : "<<loader.GetGeoTransform()[5]<<"\n";// Résolution nord-sud d'un pixel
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
