#pragma once

#include <cstdint>

namespace geoback {

// Identifiant d'une couche : attribué par le LayerManager, jamais réutilisé
// (même après suppression), pour que le frontend ne confonde pas deux couches.
using LayerId = std::uint32_t;

// 0 n'est jamais attribué : le frontend peut s'en servir pour « aucune couche ».
constexpr LayerId InvalidLayerId = 0;

enum class LayerKind {
    Vector,  // points, lignes, polygones + table attributaire
    Raster   // image ou grille, lue par fenêtre
};

}  // namespace geoback
