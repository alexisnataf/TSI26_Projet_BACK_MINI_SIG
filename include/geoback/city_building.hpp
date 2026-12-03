#pragma once

#include <array>
#include <string>
#include <vector>

namespace geoback {

using CityPoint = std::array<double, 3>;
using CityRing = std::vector<CityPoint>;

struct CityFace {
    CityRing exterior;
    std::vector<CityRing> holes;
};

// Lit les surfaces polyédriques directement rattachées à un objet CityGML.
// Les coordonnées XYZ sont en Lambert-93 (EPSG:2154).
// Le dernier point de chaque anneau répète le premier.
// Lève une exception si la requête échoue ou si aucune surface n'est trouvée.
std::vector<CityFace> readCityBuilding(const std::string& connection,
                                      const std::string& objectId);

}
