#include "vector/extrusion.h"

#include "terrain/terrain_mesh.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace geoback {

namespace {

// Hauteur de chaque objet (une valeur par ligne de la table).
std::vector<float> readHeights(const AttributeTable& table, const std::string& heightField,
                               float defaultHeight) {
    std::vector<float> heights(table.rows.size(), defaultHeight);

    int column = -1;
    for (std::size_t j = 0; j < table.fields.size(); ++j) {
        if (table.fields[j] == heightField) column = static_cast<int>(j);
    }
    if (column < 0) return heights;  // colonne absente : hauteur par défaut partout

    for (std::size_t i = 0; i < table.rows.size(); ++i) {
        const std::vector<std::string>& row = table.rows[i];
        if (column >= static_cast<int>(row.size())) continue;
        try {
            const float h = std::stof(row[column]);
            if (h > 0.0f) heights[i] = h;
        } catch (...) {
            // valeur vide ou illisible : on garde la hauteur par défaut
        }
    }
    return heights;
}

// Ajoute un sommet (x, y, z) au maillage et renvoie son indice.
std::uint32_t addVertex(Mesh& mesh, float x, float y, float z, std::uint32_t featureId) {
    const std::uint32_t index = static_cast<std::uint32_t>(mesh.vertices.size() / 3);
    mesh.vertices.push_back(x);
    mesh.vertices.push_back(y);
    mesh.vertices.push_back(z);
    mesh.featureIds.push_back(featureId);
    return index;
}

}  // namespace

// Sol de chaque objet d'après le MNT : altitude la plus basse sous ses sommets 2D
// (z = 0). NaN si aucun sommet n'est sur le MNT (ou pas de MNT).
static std::vector<float> groundFromDem(const VectorData& source, const RasterData* dem) {
    const Mesh& in = source.polygons;
    std::vector<float> ground(source.table.rows.size(), std::numeric_limits<float>::quiet_NaN());
    if (!dem) return ground;

    for (std::size_t v = 0; v < in.vertices.size() / 3; ++v) {
        if (in.vertices[3 * v + 2] != 0.0f) continue;  // contour 3D : déjà à la bonne altitude
        const std::uint32_t row = in.featureIds[v];
        if (row >= ground.size()) continue;

        // Les sommets sont recentrés : coordonnée réelle = sommet + origin
        double z = 0.0;
        const double x = in.vertices[3 * v] + source.origin[0];
        const double y = in.vertices[3 * v + 1] + source.origin[1];
        if (sampleElevation(*dem, x, y, z)) {
            const float zf = static_cast<float>(z);
            if (std::isnan(ground[row]) || zf < ground[row]) ground[row] = zf;
        }
    }
    return ground;
}

VectorData extrude(const VectorData& source, const std::string& heightField,
                   float defaultHeight, const RasterData* dem) {
    VectorData result;
    result.table = source.table;
    for (int i = 0; i < 3; ++i) result.origin[i] = source.origin[i];
    for (int i = 0; i < 4; ++i) result.extent[i] = source.extent[i];
    result.halfWidth = source.halfWidth;
    result.halfHeight = source.halfHeight;
    result.crsWkt = source.crsWkt;

    const Mesh& in = source.polygons;
    Mesh& out = result.polygons;
    const std::vector<float> heights = readHeights(source.table, heightField, defaultHeight);
    const std::vector<float> demGround = groundFromDem(source, dem);

    // Hauteur d'un sommet du maillage d'origine (celle de son objet)
    auto heightOf = [&](std::uint32_t vertex) {
        const std::uint32_t row = in.featureIds[vertex];
        return row < heights.size() ? heights[row] : defaultHeight;
    };

    // Altitudes du toit et du pied des murs pour un sommet du contour.
    // - Contour 2D (z = 0, ex. shapefile) : sol à 0, toit à la hauteur.
    // - Contour 3D (z != 0, ex. BD TOPO en WFS) : le z est déjà l'altitude du toit
    //   (vérifié : z = altitude_minimale_sol + hauteur), donc le sol est à z - hauteur.
    // Contour 2D avec MNT : sol = terrain sous l'objet (0 s'il est hors du MNT).
    auto flatGround = [&](std::uint32_t vertex) {
        const std::uint32_t row = in.featureIds[vertex];
        if (row < demGround.size() && !std::isnan(demGround[row])) return demGround[row];
        return 0.0f;
    };
    auto roofZ = [&](std::uint32_t vertex) {
        const float z = in.vertices[3 * vertex + 2];
        return z != 0.0f ? z : flatGround(vertex) + heightOf(vertex);
    };
    auto groundZ = [&](std::uint32_t vertex) {
        const float z = in.vertices[3 * vertex + 2];
        return z != 0.0f ? z - heightOf(vertex) : flatGround(vertex);
    };

    // 1. Toit : mêmes sommets placés à l'altitude du toit, mêmes triangles.
    for (std::size_t v = 0; v < in.vertices.size() / 3; ++v) {
        const std::uint32_t vertex = static_cast<std::uint32_t>(v);
        addVertex(out, in.vertices[3 * v], in.vertices[3 * v + 1], roofZ(vertex),
                  in.featureIds[v]);
    }
    out.indices = in.indices;  // les sommets du toit ont les mêmes numéros

    // 2. Repérer les côtés du contour : arêtes utilisées par un seul triangle.
    std::map<std::pair<std::uint32_t, std::uint32_t>, int> edgeCount;
    auto key = [](std::uint32_t a, std::uint32_t b) {
        return a < b ? std::make_pair(a, b) : std::make_pair(b, a);
    };
    for (std::size_t t = 0; t + 2 < in.indices.size(); t += 3) {
        for (int k = 0; k < 3; ++k) {
            edgeCount[key(in.indices[t + k], in.indices[t + (k + 1) % 3])]++;
        }
    }

    // 3. Murs : pour chaque côté du contour, un rectangle vertical = 2 triangles.
    //    Sommets propres à chaque mur, pour que le front puisse les éclairer séparément.
    for (std::size_t t = 0; t + 2 < in.indices.size(); t += 3) {
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t a = in.indices[t + k];
            const std::uint32_t b = in.indices[t + (k + 1) % 3];
            if (edgeCount[key(a, b)] != 1) continue;  // arête intérieure : pas de mur

            const float ax = in.vertices[3 * a], ay = in.vertices[3 * a + 1];
            const float bx = in.vertices[3 * b], by = in.vertices[3 * b + 1];
            const std::uint32_t feature = in.featureIds[a];

            const std::uint32_t a0 = addVertex(out, ax, ay, groundZ(a), feature);  // a en bas
            const std::uint32_t b0 = addVertex(out, bx, by, groundZ(b), feature);  // b en bas
            const std::uint32_t b1 = addVertex(out, bx, by, roofZ(b), feature);    // b en haut
            const std::uint32_t a1 = addVertex(out, ax, ay, roofZ(a), feature);    // a en haut

            out.indices.insert(out.indices.end(), {a0, b0, b1});
            out.indices.insert(out.indices.end(), {a0, b1, a1});
        }
    }
    return result;
}

}  // namespace geoback
