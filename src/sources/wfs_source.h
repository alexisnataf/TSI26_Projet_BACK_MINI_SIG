#pragma once

// En-tête PRIVÉ : utilisé seulement par layer_manager.cpp.
#include "geoback/source_descriptor.h"
#include "geoback/vector_data.h"

namespace geoback {

// Télécharge une couche WFS sur l'emprise demandée, en Lambert-93.
// SourceError si le serveur ou la couche est inaccessible, ou si la zone est vide.
VectorData loadWfs(const SourceDescriptor& source);

}  // namespace geoback