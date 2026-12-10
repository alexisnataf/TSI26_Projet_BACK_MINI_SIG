#pragma once

#include "geoback/vector_data.h"

#include <string>

namespace geoback {

// Vrai si le fichier est du CityGML (espace de noms CityGML dans son début).
// Ne lance pas d'exception : un fichier illisible renvoie faux.
bool isCityGmlFile(const std::string& path);

// Lit un fichier CityGML (1.0 / 2.0) SANS base de données et sans schéma XSD :
// le pilote GMLAS de GDAL télécharge les schémas OGC, ce qui échoue hors ligne.
//
// Résultat : un objet par membre du CityModel (Building, Road...), ses
// BuildingPart et surfaces (toits, murs) fusionnés dedans. Seules les surfaces
// du LOD le plus détaillé de l'objet sont gardées (pas de LOD1 et LOD2 superposés).
// Chaque face est triangulée dans son propre plan : les murs ont des triangles.
// Colonnes : gml_id, type, lod, puis les attributs simples et génériques.
//
// SourceError si le fichier est illisible ou ne contient aucune surface.
// Limite : tout le XML est chargé en mémoire.
VectorData loadCityGml(const std::string& path);

}  // namespace geoback
