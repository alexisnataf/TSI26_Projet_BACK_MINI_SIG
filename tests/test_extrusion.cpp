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

    // Contour 2D posé sur un MNT : sol = altitude la plus basse sous le bâtiment.
    // MNT de 3 x 3 pixels de 10 m, couvrant x de 0 à 30 et y de 0 à 30 ; il monte vers l'est.
    RasterData dem;
    dem.width = 3;
    dem.height = 3;
    dem.layer_count = 1;
    dem.x_upper_left = 0.0;
    dem.y_upper_left = 30.0;
    dem.we_resolution = 10.0;
    dem.ns_resolution = -10.0;
    dem.row_rotation = 0.0;
    dem.column_rotation = 0.0;
    dem.pixels = {{100, 110, 120,
                   100, 110, 120,
                   100, 110, 120}};
    VectorData onDem = square("12");
    onDem.origin[0] = 10.0;  // le carré (0..10, 0..10) recentré : réel = 10..20 en x et y
    onDem.origin[1] = 10.0;
    const Mesh mDem = extrude(onDem, "hauteur", 3.0f, &dem).polygons;
    // Centres des pixels à x = 5, 15, 25 -> altitudes 100, 110, 120 ; sous x = 10..20 : 105..115
    check(std::abs(minZ(mDem) - 105.0f) < 0.01f, "MNT : le sol est le point le plus bas sous le bâtiment (105)");
    check(std::abs(maxZ(mDem) - 117.0f) < 0.01f, "MNT : le toit est plat, au sol + hauteur (105 + 12)");

    // Bâtiment hors du MNT : sol à 0, comme sans MNT
    VectorData outside = square("12");
    outside.origin[0] = 1000.0;
    check(maxZ(extrude(outside, "hauteur", 3.0f, &dem).polygons) == 12.0f,
          "MNT : bâtiment hors du MNT -> sol à 0");

    // Contour 3D (BD TOPO) : le MNT est ignoré
    check(maxZ(extrude(square("3.3", 168.9f), "hauteur", 3.0f, &dem).polygons) == 168.9f,
          "MNT : un contour 3D garde son altitude");

    // Couche sans polygones : résultat vide, pas de plantage
    check(extrude(VectorData(), "hauteur", 3.0f).polygons.empty(), "couche vide -> maillage vide");

    std::cout << (failures == 0 ? "Tous les tests passent" : "Des tests échouent") << std::endl;
    return failures == 0 ? 0 : 1;
}
