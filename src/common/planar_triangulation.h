#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace geoback {

// Triangule un polygone 3D plan quelconque (toit incliné, mur vertical...).
// `rings` : contour extérieur puis trous, sans répéter le premier point.
// Les indices renvoyés numérotent les sommets dans l'ordre des anneaux (comme earcut).
//
// Pourquoi : projeter sur XY écrase un mur vertical en un segment, earcut ne
// renvoie alors aucun triangle. On projette plutôt sur le plan de coordonnées
// le plus proche du plan de la face (axe dominant de sa normale).
// Renvoie une liste vide pour une face dégénérée (aire nulle).
std::vector<std::uint32_t> triangulatePlanar(
    const std::vector<std::vector<std::array<double, 3>>>& rings);

}  // namespace geoback
