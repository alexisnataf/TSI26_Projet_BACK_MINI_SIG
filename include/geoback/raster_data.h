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
    std::vector<unsigned char> pixels;        // width * height * 4 octets
    double extent[4] = {0.0, 0.0, 0.0, 0.0};  // minX, minY, maxX, maxY en coordonnées réelles
    std::string crsWkt;                       // système de référence (WKT), vide si inconnu
};

}  // namespace geoback
