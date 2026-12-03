#pragma once

#include "geoback/attribute_table.h"
#include "geoback/mesh.h"

#include <string>

namespace geoback {

// Une couche vectorielle prête à afficher.
//
// Coordonnées : les sommets sont recentrés autour de (0, 0) car un float ne
// suffit pas pour du Lambert 93 (≈ 7 chiffres significatifs).
// Coordonnée réelle = sommet + origin.
struct VectorData {
    Mesh points;    // GL_POINTS
    Mesh lines;     // GL_LINES (2 indices par segment)
    Mesh polygons;  // GL_TRIANGLES (3 indices par triangle, sens non garanti)
    AttributeTable table;

    double origin[3] = {0.0, 0.0, 0.0};     // centre de l'emprise, en coordonnées réelles
    float halfWidth = 0.0f;                 // demi-largeur de l'emprise (cadrage caméra)
    float halfHeight = 0.0f;                // demi-hauteur de l'emprise
    double extent[4] = {0.0, 0.0, 0.0, 0.0};  // minX, minY, maxX, maxY en coordonnées réelles
    std::string crsWkt;                     // système de référence (WKT), vide si inconnu
};

}  // namespace geoback
