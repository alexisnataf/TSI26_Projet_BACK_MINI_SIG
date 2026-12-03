#pragma once

#include <cstdint>
#include <vector>

namespace geoback {

// Données prêtes pour OpenGL : vertices -> VBO, indices -> EBO.
// Dessin : glDrawElements(mode, indices.size(), GL_UNSIGNED_INT, ...).
struct Mesh {
    std::vector<float> vertices;            // x, y, z, x, y, z... (recentrés, voir VectorData::origin)
    std::vector<std::uint32_t> indices;     // indices de sommets, uint32 -> GL_UNSIGNED_INT
    std::vector<std::uint32_t> featureIds;  // un par sommet : numéro de ligne dans AttributeTable::rows

    bool empty() const { return indices.empty(); }
};

}  // namespace geoback
