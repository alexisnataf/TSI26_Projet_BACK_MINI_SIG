#include "LoaderGeoTiff.cpp"
#include <errno.h>
#include <iostream>
#include <filesystem>



int main()
{
    
<<<<<<< HEAD
    std::filesystem::path rasterPath = std::filesystem::current_path() / "data/flood.tif";

    geoback::RasterData raster =
        LoaderGeoTiff().load(rasterPath.string());
=======
    geoback::RasterData raster = LoaderGeoTiff().load("data/flood.tif");
>>>>>>> e7ce6dcc69243c4f780f7eb80c0ae42899a160a7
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
    int zero=0;
    int non_zero=0;
    int x = raster.width;
    int y = raster.height;
    std::cout<<"Il y a "<<raster.pixels.size()<<" éléments dans le vecteur des pixels\n";
    for (int band=0;band<raster.layer_count;band++){
    for (int i=0;i<x*y;i++){
              if(raster.pixels[band][i]==0){zero+=1;}
              else{non_zero+=1;}
          }
          std::cout<<"Il y a "<<zero<<" zeros et "<<non_zero<<" non zeros dans la bande "<<band<<"\n";
        zero=0;
        non_zero=0;}
        
    return 0;
}
