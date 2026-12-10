#include "GeoTiff/LoaderGeoTiff.h"
#include <errno.h>
#include <iostream>
#include <filesystem>



int main()
{
    
    geoback::RasterData raster = LoaderGeoTiff().load("data/flood.tif");
    std::cout<<"Ouverture du fichier réussi\n";
    std::cout<<"Taille du fichier "<<raster.width<<" "<<raster.height<<"\n";
    std::cout<<"Le fichier a "<<raster.layer_count<<" couches\n";
    std::cout<<"Son système de projection est "<<raster.crsWkt<<"\n";
    std::cout<<"La coordonnée x du pixel haut gauche est : "<<raster.x_upper_left<<"\n";// Coordonnée x du pixel haut gauche
    std::cout<<"La résolution west-est d'un pixel est : "<<raster.we_resolution<<"\n";// Résolution west-est d'un pixel
    std::cout<<"La coordonnée y du pixel haut gauche est : "<<raster.y_upper_left<<"\n";// Coordonnée y du pixel haut gauche
    std::cout<<"La résolution nord-sud d'un pixel est : "<<raster.ns_resolution<<"\n";// Résolution nord-sud d'un pixel
    std::cout<<"La rotation des lignes est : "<<raster.row_rotation<<"\n";
    std::cout<<"La rotation des colonnes est : "<<raster.column_rotation<<"\n";
    std::cout<<"L'emprise des couches est : "<<raster.extent[0]<<" "<<raster.extent[1]<<" "<<raster.extent[2]<<" "<<raster.extent[3]<<"\n";
    int zero=0;
    int non_zero=0;
    int x = raster.width;
    int y = raster.height;
    std::cout<<"Il y a "<<raster.pixels.size()<<" éléments dans le vecteur des pixels\n";
    for (int band=0;band<raster.layer_count;band++){
        std::cout<<"Le minimum et le maxium de cette bande sont "<<raster.pixels_min[band]<<" "<<raster.pixels_max[band]<<"\n";
    for (int i=0;i<x*y;i++){
              if(raster.pixels[band][i]==0){zero+=1;}
              else{non_zero+=1;}
          }
          std::cout<<"Il y a "<<zero<<" zeros et "<<non_zero<<" non zeros dans la bande "<<band<<"\n";
        zero=0;
        non_zero=0;}
        
    return 0;
}
