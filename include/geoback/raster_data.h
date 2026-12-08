#pragma once

#include <string>
#include <vector>

namespace geoback {

// Une couche image prête à afficher comme texture OpenGL.
//
// pixels : RGBA, 4 octets par pixel, ligne par ligne en partant du HAUT de l'image
// (glTexImage2D avec GL_RGBA / GL_UNSIGNED_BYTE).
// L'image couvre exactement l'emprise `extent` (coordonnées réelles).
struct RasterData {
    int width = 0;
    int height = 0;
    std::vector<std::vector<float>> pixels;        // width * height * layer_count octets
    double extent[4] = {0.0, 0.0, 0.0, 0.0};  // minX, minY, maxX, maxY en coordonnées réelles
    std::string crsWkt;                       // système de référence (WKT), vide si inconnu
    ///////Ajouts///////
    int layer_count=0;  // Nombre de bandes dans le raster
    double x_upper_left; // Coordonnée x du coin supérieur gauche
    double y_upper_left; // Coordonnée y du coin supérieur gauche
    double we_resolution; // Résolution west est des pixels du raster
    double ns_resolution; // Résolution nord sud des pixels du raster
    double row_rotation; // Rotation des lignes de l'image (0 si nord vers le haut)
    double column_rotation; // Rotation des colonnes de l'image (0 si nord vers le haut)
};

}  // namespace geoback
