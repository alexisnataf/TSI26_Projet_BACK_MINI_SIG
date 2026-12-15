#pragma once

// En-tête PRIVÉ : utilisé seulement par layer_manager.cpp (et les tests internes).
#include "geoback/raster_data.h"
#include "geoback/vector_data.h"

#include <string>

namespace geoback {

// Extrusion 2,5D : transforme les polygones d'une couche (empreintes des bâtiments)
// en volumes 3D. Chaque polygone devient un toit à sa hauteur + des murs verticaux.
//
// - La hauteur de chaque objet est lue dans la colonne `heightField` de la table
//   (ex. "hauteur" pour la BD TOPO). Valeur absente, illisible ou <= 0 : defaultHeight.
// - Contour 2D (z = 0, ex. shapefile) : murs de 0 jusqu'à la hauteur, ou, si un MNT
//   est donné, de l'altitude du terrain jusqu'au terrain + hauteur. Le sol d'un objet
//   est l'altitude la PLUS BASSE du MNT sous ses sommets (le toit reste plat et le
//   bâtiment touche le sol même en pente). Objet hors du MNT : sol à 0.
//   Contour 3D (z != 0, ex. BD TOPO en WFS) : le z est l'altitude du toit,
//   les murs vont de z - hauteur (le sol) jusqu'à z.
// - Toit : les triangles du polygone (déjà triangulés), placés à l'altitude du toit.
// - Murs : un rectangle (2 triangles) par côté du contour, du sol jusqu'au toit.
//   Les côtés du contour sont les arêtes qui n'appartiennent qu'à UN triangle
//   (les arêtes intérieures, créées par la triangulation, sont partagées par deux).
//   Les trous (cours intérieures) ont donc aussi leurs murs.
//
// Le résultat garde la même table, la même origine et la même emprise : seul
// `polygons` est rempli (toits + murs), points et lignes sont ignorés.
// `dem` : MNT optionnel (bande 0 = altitudes, mêmes coordonnées que la couche).
VectorData extrude(const VectorData& source, const std::string& heightField,
                   float defaultHeight, const RasterData* dem = nullptr);

}  // namespace geoback
