// Test interne de l'extrusion des bâtiments (sans fichier ni réseau).
#include "vector/extrusion.h"

#include <algorithm>
#include <cmath>
#include <iostream>

using namespace geoback;

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    std::cout << (condition ? "[ OK ] " : "[FAIL] ") << message << std::endl;
    if (!condition) ++failures;
}

// Un carré de 10 m x 10 m (4 sommets, 2 triangles), comme le fait VectorLoader.
VectorData square(const std::string& height, float z = 0.0f) {
    VectorData data;
    data.polygons.vertices = {0, 0, z,  10, 0, z,  10, 10, z,  0, 10, z};
    data.polygons.indices = {0, 1, 2,  0, 2, 3};
    data.polygons.featureIds = {0, 0, 0, 0};
    data.table.fields = {"id", "hauteur"};
    data.table.rows = {{"1", height}};
    return data;
}

float minZ(const Mesh& m) {
    float z = 1e9f;
    for (std::size_t i = 2; i < m.vertices.size(); i += 3) z = std::min(z, m.vertices[i]);
    return z;
}

float maxZ(const Mesh& m) {
    float z = -1e9f;
    for (std::size_t i = 2; i < m.vertices.size(); i += 3) z = std::max(z, m.vertices[i]);
    return z;
}

}  // namespace

int main() {
    // Carré de 12 m de haut
    const VectorData box = extrude(square("12"), "hauteur", 3.0f);
    const Mesh& m = box.polygons;

    // Toit : 4 sommets + 4 murs x 4 sommets = 20 sommets
    check(m.vertices.size() == 20 * 3, "20 sommets (4 pour le toit + 16 pour les murs)");
    // Toit : 2 triangles + 4 murs x 2 triangles = 10 triangles
    check(m.indices.size() == 10 * 3, "10 triangles (2 pour le toit + 8 pour les murs)");
    check(m.featureIds.size() == 20, "un featureId par sommet");
    check(minZ(m) == 0.0f, "le bas des murs est au sol (z = 0)");
    check(maxZ(m) == 12.0f, "le toit est à la hauteur de l'attribut (z = 12)");
    check(box.table.rows.size() == 1, "la table attributaire est conservée");

    // Hauteur absente ou illisible : hauteur par défaut
    check(maxZ(extrude(square(""), "hauteur", 3.0f).polygons) == 3.0f,
          "hauteur vide -> hauteur par défaut (3 m)");
    check(maxZ(extrude(square("abc"), "hauteur", 3.0f).polygons) == 3.0f,
          "hauteur illisible -> hauteur par défaut");
    check(maxZ(extrude(square("12"), "colonne_inconnue", 5.0f).polygons) == 5.0f,
          "colonne absente -> hauteur par défaut");

    // Contour 3D (BD TOPO) : le z est l'altitude du toit, le sol est à z - hauteur
    const Mesh m3d = extrude(square("3.3", 168.9f), "hauteur", 3.0f).polygons;
    check(maxZ(m3d) == 168.9f, "contour 3D : le toit reste à l'altitude du contour (168.9)");
    check(std::abs(minZ(m3d) - 165.6f) < 0.01f, "contour 3D : le sol est à z - hauteur (165.6)");

    // Couche sans polygones : résultat vide, pas de plantage
    check(extrude(VectorData(), "hauteur", 3.0f).polygons.empty(), "couche vide -> maillage vide");

    std::cout << (failures == 0 ? "Tous les tests passent" : "Des tests échouent") << std::endl;
    return failures == 0 ? 0 : 1;
}
