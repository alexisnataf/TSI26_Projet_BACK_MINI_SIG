#pragma once

// En-tête PRIVÉ : utilisé seulement par layer_manager.cpp.
#include "geoback/raster_data.h"
#include "geoback/source_descriptor.h"

namespace geoback {

// Télécharge l'image d'une couche WMS sur l'emprise demandée (Lambert-93).
// SourceError si le serveur ou la couche est inaccessible.
RasterData loadWms(const SourceDescriptor& source);

}  // namespace geoback
