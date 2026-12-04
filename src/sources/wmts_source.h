#pragma once

// En-tête PRIVÉ : utilisé seulement par layer_manager.cpp et les tests internes.
#include "geoback/source_descriptor.h"

#include <cstdint>
#include <string>
#include <vector>

namespace geoback {

// Une couche annoncée par un serveur WMTS.
struct WmtsLayerEntry {
    std::string id;     // à mettre dans SourceDescriptor::layerName ("" = couche unique du serveur)
    std::string title;  // titre lisible
};

// Image téléchargée : toujours RGBA 8 bits, 1re ligne = le nord, en Lambert-93.
struct WmtsRaster {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba;   // width * height * 4 octets ; hors couche = transparent
    double extent[4] = {0.0, 0.0, 0.0, 0.0};  // minX, minY, maxX, maxY (EPSG:2154)
    std::string crsWkt;               // WKT d'EPSG:2154
};

// Couches d'un serveur WMTS (GetCapabilities). `url` = adresse du GetCapabilities.
// SourceError si le serveur est inaccessible ou sans couche.
std::vector<WmtsLayerEntry> listWmtsLayers(const std::string& url);

// Télécharge une couche WMTS sur l'emprise demandée (source.bbox, Lambert-93) et la
// reprojette en Lambert-93. Le plus grand côté de l'image fait 2048 pixels au plus.
// SourceError si l'URL ou l'emprise est invalide, le serveur inaccessible, ou la couche
// à préciser (serveur à plusieurs couches).
WmtsRaster loadWmts(const SourceDescriptor& source);

}  // namespace geoback
