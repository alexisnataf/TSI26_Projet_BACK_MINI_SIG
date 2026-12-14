#pragma once

// Terrain mesh: a DEM (RasterData with one elevation band) turned into triangles,
// with texture coordinates to drape an orthophoto on it.
// PRIVATE header: the public contract (include/geoback) is not modified.

#include "geoback/raster_data.h"

#include <cstdint>
#include <vector>

namespace geoback {

struct TerrainOptions {
    int step = 1;                    // 1 = one vertex per DEM pixel, 2 = every other pixel, ...
    float verticalExaggeration = 1;  // scales elevations (makes relief easier to read)
    float noDataBelow = -1000.0f;    // below this: no data (e.g. IGN's -99999)
};

struct TerrainMesh {
    int cols = 0;
    int rows = 0;
    // Lambert-93 coordinates (~ 6,500,000 m) are too large for a float (precision
    // ~ 0.5 m): positions are therefore stored relative to origin (x, y).
    double origin[2] = {0.0, 0.0};
    double extent[4] = {0.0, 0.0, 0.0, 0.0};  // minX, minY, maxX, maxY of the vertices
    float zMin = 0.0f;
    float zMax = 0.0f;
    std::vector<float> positions;      // x, y, z per vertex (x = east, y = north)
    std::vector<float> normals;        // nx, ny, nz per vertex
    std::vector<float> uvs;            // u, v per vertex; v = 0 at the TOP of the orthophoto
    std::vector<std::uint32_t> indices;  // triangles, counter-clockwise seen from above
};

// Builds the mesh. If ortho is not null, UVs are computed against its extent; otherwise
// against the DEM's. Throws SourceError if the DEM is unusable.
TerrainMesh buildTerrainMesh(const RasterData& dem, const RasterData* ortho = nullptr,
                             const TerrainOptions& options = TerrainOptions());

// Bilinear elevation of the DEM at point (x, y). Returns false outside the DEM or if one
// of the 4 neighbouring pixels has no data. Useful to put buildings on the ground.
bool sampleElevation(const RasterData& dem, double x, double y, double& z,
                     float noDataBelow = -1000.0f);

}  // namespace geoback
