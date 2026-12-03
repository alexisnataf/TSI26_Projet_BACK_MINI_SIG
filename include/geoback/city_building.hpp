#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace geoback {

using CityPoint = std::array<double, 3>;
using CityRing = std::vector<CityPoint>;

struct CityFace {
    CityRing exterior;
    std::vector<CityRing> holes;
};

struct CityBuildingMesh {
    CityPoint origin{};                // Origine en Lambert-93, en double.
    std::vector<float> vertices;       // XYZ relatifs à origin, par triplets.
    std::vector<std::uint32_t> indices; // Un triplet d'indices par triangle.
};

// Triangule les faces dans leur plan en prenant en compte les trous.
// Coordonnée Lambert-93 = origin + sommet local.
CityBuildingMesh triangulateCityBuilding(const std::vector<CityFace>& faces);

// Lit les surfaces polyédriques directement rattachées à un objet CityGML.
// Les coordonnées XYZ sont en Lambert-93 (EPSG:2154).
// Le dernier point de chaque anneau répète le premier.
// Lève une exception si la requête échoue ou si aucune surface n'est trouvée.
std::vector<CityFace> readCityBuilding(const std::string& connection,
                                      const std::string& objectId);

}
