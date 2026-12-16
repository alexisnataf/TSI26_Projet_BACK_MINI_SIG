// Terrain mesh test, no network or file needed: synthetic sloped DEM.

#include "terrain/terrain_mesh.h"

#include "geoback/error.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace geoback;

static int failures = 0;
#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::printf("FAILED line %d : %s\n", __LINE__, #cond);             \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

static bool near4(const double* e, double a, double b, double c, double d) {
    return std::fabs(e[0] - a) < 1e-6 && std::fabs(e[1] - b) < 1e-6 &&
           std::fabs(e[2] - c) < 1e-6 && std::fabs(e[3] - d) < 1e-6;
}

// 5x5 DEM, 10 m pixels, z = 100 + 2 * column, realistic Lambert-93 coordinates.
static RasterData makeDem() {
    RasterData dem;
    dem.width = 5;
    dem.height = 5;
    dem.layer_count = 1;
    dem.x_upper_left = 842000.0;
    dem.y_upper_left = 6520050.0;
    dem.we_resolution = 10.0;
    dem.ns_resolution = -10.0;
    dem.row_rotation = dem.column_rotation = 0.0;
    dem.extent[0] = 842000.0;
    dem.extent[1] = 6520000.0;
    dem.extent[2] = 842050.0;
    dem.extent[3] = 6520050.0;
    dem.pixels.assign(1, std::vector<float>(25, 0.0f));
    for (int r = 0; r < 5; ++r)
        for (int c = 0; c < 5; ++c) dem.pixels[0][r * 5 + c] = 100.0f + 2.0f * c;
    return dem;
}

int main() {
    RasterData dem = makeDem();
    dem.pixels[0][2 * 5 + 2] = -99999.0f;  // one hole in the centre

    // Orthophoto over the same extent.
    RasterData ortho;
    for (int i = 0; i < 4; ++i) ortho.extent[i] = dem.extent[i];

    TerrainMesh m = buildTerrainMesh(dem, &ortho);
    CHECK(m.cols == 5 && m.rows == 5);
    CHECK(m.positions.size() == 25 * 3);
    CHECK(m.indices.size() == 4 * 4 * 6);
    CHECK(std::fabs(m.zMin - 100.0f) < 1e-4f);
    CHECK(std::fabs(m.zMax - 108.0f) < 1e-4f);
    // The hole is filled: no aberrant elevation.
    CHECK(m.positions[(2 * 5 + 2) * 3 + 2] > 99.0f);
    // Precision: positions are relative, hence small.
    CHECK(std::fabs(m.positions[0]) < 100.0f);
    // UV of the first vertex: centre of pixel (0,0) -> u = 5/50, v = 5/50 from the top.
    CHECK(std::fabs(m.uvs[0] - 0.1f) < 1e-5f);
    CHECK(std::fabs(m.uvs[1] - 0.1f) < 1e-5f);
    // Slope rises to the east: the normal leans west (nx < 0), not north.
    CHECK(m.normals[(1 * 5 + 1) * 3 + 0] < 0.0f);
    CHECK(std::fabs(m.normals[(1 * 5 + 1) * 3 + 1]) < 1e-5f);
    // Counter-clockwise triangles seen from above (signed area > 0).
    for (std::size_t t = 0; t < m.indices.size(); t += 3) {
        const float* a = &m.positions[m.indices[t] * 3];
        const float* b = &m.positions[m.indices[t + 1] * 3];
        const float* c = &m.positions[m.indices[t + 2] * 3];
        const float cross = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        CHECK(cross > 0.0f);
    }

    // Subsampling and vertical exaggeration.
    TerrainOptions opt;
    opt.step = 2;
    opt.verticalExaggeration = 2.0f;
    TerrainMesh m2 = buildTerrainMesh(dem, nullptr, opt);
    CHECK(m2.cols == 3 && m2.rows == 3);
    CHECK(std::fabs(m2.zMax - 216.0f) < 1e-3f);

    // Elevation interpolation: halfway between two pixels at z = 100 and 102.
    double z = 0.0;
    CHECK(sampleElevation(dem, 842010.0, 6520045.0, z) && std::fabs(z - 101.0) < 1e-6);
    CHECK(!sampleElevation(dem, 841000.0, 6520045.0, z));  // outside the DEM
    CHECK(!sampleElevation(dem, 842020.0, 6520030.0, z));  // next to the hole

    // Rasters as LoaderGeoTiff fills them: geotransform set, extent left EMPTY.
    RasterData tif = makeDem();
    RasterData tifOrtho;
    for (int i = 0; i < 4; ++i) tif.extent[i] = 0.0;
    tifOrtho.width = 100;
    tifOrtho.height = 100;
    tifOrtho.x_upper_left = 842000.0;
    tifOrtho.y_upper_left = 6520050.0;
    tifOrtho.we_resolution = 0.5;
    tifOrtho.ns_resolution = -0.5;
    TerrainMesh m3 = buildTerrainMesh(tif, &tifOrtho);
    CHECK(std::fabs(m3.uvs[0] - 0.1f) < 1e-5f && std::fabs(m3.uvs[1] - 0.1f) < 1e-5f);
    double ext[4];
    CHECK(rasterExtent(tifOrtho, ext) && near4(ext, 842000.0, 6520000.0, 842050.0, 6520050.0));

    // A rotated DEM is refused.
    bool rotated = false;
    try {
        RasterData r = makeDem();
        r.row_rotation = 0.3;
        buildTerrainMesh(r);
    } catch (const SourceError&) {
        rotated = true;
    }
    CHECK(rotated);

    // Unusable DEM -> exception.
    bool thrown = false;
    try {
        RasterData vide;
        buildTerrainMesh(vide);
    } catch (const SourceError&) {
        thrown = true;
    }
    CHECK(thrown);

    if (failures == 0) std::printf("test_terrain_mesh : OK\n");
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
