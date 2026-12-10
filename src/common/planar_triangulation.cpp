#include "common/planar_triangulation.h"

#include "mapbox/earcut.hpp"

#include <cmath>

namespace geoback {

std::vector<std::uint32_t> triangulatePlanar(
    const std::vector<std::vector<std::array<double, 3>>>& rings) {
    if (rings.empty() || rings.front().size() < 3) return {};

    // Normale de Newell du contour extérieur : robuste même si les premiers
    // points sont alignés ou si la face n'est pas parfaitement plane.
    const auto& outer = rings.front();
    double normal[3] = {0.0, 0.0, 0.0};
    for (std::size_t i = 0; i < outer.size(); ++i) {
        const auto& a = outer[i];
        const auto& b = outer[(i + 1) % outer.size()];
        normal[0] += (a[1] - b[1]) * (a[2] + b[2]);
        normal[1] += (a[2] - b[2]) * (a[0] + b[0]);
        normal[2] += (a[0] - b[0]) * (a[1] + b[1]);
    }

    int axis = 0;  // axe le plus proche de la normale : on le supprime
    for (int k = 1; k < 3; ++k) {
        if (std::fabs(normal[k]) > std::fabs(normal[axis])) axis = k;
    }
    if (normal[axis] == 0.0) return {};  // face dégénérée

    const int u = (axis + 1) % 3;
    const int v = (axis + 2) % 3;
    std::vector<std::vector<std::array<double, 2>>> projected;
    projected.reserve(rings.size());
    for (const auto& ring : rings) {
        projected.emplace_back();
        projected.back().reserve(ring.size());
        for (const auto& p : ring) projected.back().push_back({p[u], p[v]});
    }
    return mapbox::earcut<std::uint32_t>(projected);
}

}  // namespace geoback
