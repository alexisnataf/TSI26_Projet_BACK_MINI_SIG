#pragma once

#include <cstdint>

namespace geoback {

// Identifiant d'une couche : attribué par le LayerManager, jamais réutilisé
// (même après suppression), pour que le frontend ne confonde pas deux couches.
using LayerId = std::uint32_t;

// 0 n'est jamais attribué : le frontend peut s'en servir pour « aucune couche ».
constexpr LayerId InvalidLayerId = 0;

// Sortes de couches ; d'autres pourront s'ajouter
// (le frontend doit donc prévoir un cas par défaut dans ses switch).
enum class LayerKind {
    Vector,  // points, lignes, polygones + table attributaire
    Raster   // image (WMS, puis WMTS, GeoTIFF...) : pixels RGBA + emprise
};

// Sorte de géométrie d'une couche, déduite de ce qui a été chargé (les maillages
// non vides de VectorData) et non de l'en-tête du fichier : l'en-tête d'un shapefile
// ne distingue pas ligne et multiligne, et un WFS ou un GeoPackage annonce souvent
// un type inconnu. Les multi-géométries comptent comme leur type simple.
enum class GeometryType {
    None,     // couche raster, ou couche sans géométrie dessinable
    Point,    // seulement des points          -> VectorData::points
    Line,     // seulement des lignes          -> VectorData::lines
    Polygon,  // seulement des polygones       -> VectorData::polygons
    Mixed     // plusieurs sortes (ex. collection de géométries) : dessiner chaque Mesh non vide
};

}  // namespace geoback
