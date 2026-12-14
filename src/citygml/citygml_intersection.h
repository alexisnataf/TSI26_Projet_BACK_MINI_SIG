#pragma once

#include "geoback/city_building.hpp"
#include "geoback/source_descriptor.h"

#include <string>

namespace geoback {

// Filtre les bâtiments par intersection de leur empreinte 2D avec un shapefile.
// Écrit les géométries triangulées complètes retenues dans un fichier GML.
CityBuildingMesh intersectionGMLShp(const std::string& batimentsPath,
                                   const SourceDescriptor& inputShp,
                                   const std::string& GMLoutPath);

}  // namespace geoback
