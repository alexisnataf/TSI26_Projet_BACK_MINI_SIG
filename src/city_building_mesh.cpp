#include "geoback/city_building.hpp"

#include <mapbox/earcut.hpp>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace geoback {
namespace {

using Point2D = std::array<double, 2>;

std::size_t ringSize(const CityRing& ring) {
    if (ring.size() > 1 && ring.front() == ring.back()) {
        return ring.size() - 1;
    }
    return ring.size();
}

CityPoint faceNormal(const CityRing& exterior) {
    CityPoint normal{};
    const CityPoint& origin = exterior.front();
    // Additionne les produits vectoriels des arêtes depuis le premier sommet.
    for (std::size_t i = 1; i + 1 < ringSize(exterior); ++i) {
        const auto& a = exterior[i];
        const auto& b = exterior[i + 1];
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const std::size_t u = (axis + 1) % 3;
            const std::size_t v = (axis + 2) % 3;
            normal[axis] += (a[u] - origin[u]) * (b[v] - origin[v])
                          - (a[v] - origin[v]) * (b[u] - origin[u]);
        }
    }
    return normal;
}

}

CityBuildingMesh triangulateCityBuilding(const std::vector<CityFace>& faces) {
    CityBuildingMesh mesh;
    for (const CityFace& face : faces) {
        if (ringSize(face.exterior) < 3) {
            throw std::invalid_argument("Le contour d'une face doit contenir au moins trois sommets.");
        }

        const CityPoint normal = faceNormal(face.exterior);
        std::size_t axis = 0;
        for (std::size_t i = 1; i < 3; ++i) {
            if (std::abs(normal[i]) > std::abs(normal[axis])) {
                axis = i;
            }
        }
        if (normal[axis] == 0.0) {
            throw std::invalid_argument("Impossible de trianguler une face de surface nulle.");
        }

        // Écarte l'axe dominant de la normale, y compris pour un mur vertical.
        const std::size_t u = (axis + 1) % 3;
        const std::size_t v = (axis + 2) % 3;
        const CityPoint& faceOrigin = face.exterior.front();
        if (mesh.vertices.empty()) {
            mesh.origin = faceOrigin;
        }
        const auto base = static_cast<std::uint32_t>(mesh.vertices.size() / 3);
        std::vector<std::vector<Point2D>> rings;
        std::vector<Point2D> projected;

        const auto addRing = [&](const CityRing& ring) {
            const std::size_t count = ringSize(ring);
            if (count < 3) {
                throw std::invalid_argument("Un anneau doit contenir au moins trois sommets.");
            }
            if (count > std::numeric_limits<std::uint32_t>::max() - mesh.vertices.size() / 3) {
                throw std::overflow_error("Trop de sommets pour les indices du maillage.");
            }
            std::vector<Point2D> contour;
            contour.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                const CityPoint& point = ring[i];
                const Point2D xy{point[u] - faceOrigin[u], point[v] - faceOrigin[v]};
                contour.push_back(xy);
                projected.push_back(xy);
                for (std::size_t coord = 0; coord < 3; ++coord) {
                    mesh.vertices.push_back(static_cast<float>(point[coord] - mesh.origin[coord]));
                }
            }
            rings.push_back(std::move(contour));
        };

        addRing(face.exterior);
        for (const CityRing& hole : face.holes) {
            addRing(hole);
        }

        const auto triangles = mapbox::earcut<std::uint32_t>(rings);
        if (triangles.empty()) {
            throw std::invalid_argument("La triangulation de la face ne produit aucun triangle.");
        }
        for (std::size_t i = 0; i < triangles.size(); i += 3) {
            const auto& a = projected[triangles[i]];
            const auto& b = projected[triangles[i + 1]];
            const auto& c = projected[triangles[i + 2]];
            const double area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);

            // Garde le sens du contour d'origine pour l'orientation des faces.
            mesh.indices.push_back(base + triangles[i]);
            if ((area > 0) == (normal[axis] > 0)) {
                mesh.indices.push_back(base + triangles[i + 1]);
                mesh.indices.push_back(base + triangles[i + 2]);
            } else {
                mesh.indices.push_back(base + triangles[i + 2]);
                mesh.indices.push_back(base + triangles[i + 1]);
            }
        }
    }
    return mesh;
}

}
