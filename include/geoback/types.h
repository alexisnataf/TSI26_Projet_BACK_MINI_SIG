#pragma once

#include <cstdint>

namespace geoback {

// Identifiant d'une couche : attribué par le LayerManager, jamais réutilisé
// (même après suppression), pour que le frontend ne confonde pas deux couches.
using LayerId = std::uint32_t;

// 0 n'est jamais attribué : le frontend peut s'en servir pour « aucune couche ».
constexpr LayerId InvalidLayerId = 0;

// Une seule sorte de couche dans cette version ; d'autres pourront s'ajouter
// (le frontend doit donc prévoir un cas par défaut dans ses switch).
enum class LayerKind {
    Vector  // points, lignes, polygones + table attributaire
};

}  // namespace geoback
