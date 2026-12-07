#pragma once

#include "geoback/source_descriptor.h"
#include "geoback/types.h"

#include <cstddef>
#include <string>

namespace geoback {

// Métadonnées d'une couche, pour la liste des couches du frontend.
struct LayerInfo {
    LayerId id = InvalidLayerId;
    std::string name;          // nom affiché (nom du fichier sans extension, ou de la couche)
    LayerKind kind = LayerKind::Vector;
    GeometryType geometryType = GeometryType::None;  // Point, Line, Polygon, Mixed ; None si raster
    SourceDescriptor source;   // d'où vient la couche
    std::string crsWkt;        // système de référence (WKT), vide si inconnu
    double extent[4] = {0.0, 0.0, 0.0, 0.0};  // minX, minY, maxX, maxY
    std::size_t featureCount = 0;              // nombre d'objets (lignes de la table)
};

}  // namespace geoback
