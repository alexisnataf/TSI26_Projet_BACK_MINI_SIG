#pragma once

// En-tête PRIVÉ : utilisé seulement par layer_manager.cpp et les tests internes.
#include "geoback/raster_data.h"
#include "geoback/source_descriptor.h"

#include <string>
#include <vector>

namespace geoback {

// Une couche annoncée par un serveur WMTS.
struct WmtsLayerEntry {
    std::string id;     // à mettre dans SourceDescriptor::layerName ("" = couche unique du serveur)
    std::string title;  // titre lisible
};

// Couches d'un serveur WMTS (GetCapabilities). `url` = adresse du GetCapabilities.
// SourceError si le serveur est inaccessible ou sans couche.
std::vector<WmtsLayerEntry> listWmtsLayers(const std::string& url);

// Télécharge une couche WMTS sur l'emprise demandée (source.bbox, Lambert-93) et la
// reprojette en Lambert-93. Le plus grand côté de l'image fait 2048 pixels au plus.
// SourceError si l'URL ou l'emprise est invalide, le serveur inaccessible, ou la couche
// à préciser (serveur à plusieurs couches).
RasterData loadWmts(const SourceDescriptor& source);

}  // namespace geoback
