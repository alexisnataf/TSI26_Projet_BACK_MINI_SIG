#pragma once

// Maillage du terrain : un MNT (RasterData, bande 0 = altitudes) transformé en triangles,
// avec des coordonnées de texture pour draper une orthophoto dessus.
// Header PUBLIC : uniquement des types simples (pas de GDAL), le front peut l'utiliser.

#include <cstdint>
#include <vector>

namespace geoback {

struct TerrainOptions {
    int step = 1;                    // 1 = un sommet par pixel du MNT, 2 = un pixel sur deux, ...
    float verticalExaggeration = 1;  // multiplie les altitudes (relief plus lisible)
    float noDataBelow = -1000.0f;    // en dessous : pas de donnée (ex. -99999 de l'IGN)
};

struct TerrainMesh {
    int cols = 0;
    int rows = 0;
    // Les coordonnées Lambert-93 (~ 6 500 000 m) sont trop grandes pour un float
    // (précision ~ 0,5 m) : les positions sont donc stockées par rapport à origin (x, y).
    double origin[2] = {0.0, 0.0};
    double extent[4] = {0.0, 0.0, 0.0, 0.0};  // minX, minY, maxX, maxY des sommets
    float zMin = 0.0f;
    float zMax = 0.0f;
    std::vector<float> positions;        // x, y, z par sommet (x = est, y = nord)
    std::vector<float> normals;          // nx, ny, nz par sommet
    std::vector<float> uvs;              // u, v par sommet ; v = 0 en HAUT de l'orthophoto
    std::vector<std::uint32_t> indices;  // triangles, sens anti-horaire vu du dessus
};

}  // namespace geoback
