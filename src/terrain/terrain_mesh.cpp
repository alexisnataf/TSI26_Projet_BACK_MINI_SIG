#include "terrain/terrain_mesh.h"

#include "geoback/error.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace geoback {

namespace {

// DEM georeferencing: upper-left corner and pixel size. ns is negative (rows go down).
// Falls back on the extent when the fields are empty.
struct Grid {
    double x0, y0, we, ns;
};

Grid gridOf(const RasterData& dem) {
    if (dem.we_resolution != 0.0 && dem.ns_resolution != 0.0) {
        return {dem.x_upper_left, dem.y_upper_left, dem.we_resolution, dem.ns_resolution};
    }
    const double w = dem.extent[2] - dem.extent[0];
    const double h = dem.extent[3] - dem.extent[1];
    return {dem.extent[0], dem.extent[3], w / dem.width, -h / dem.height};
}

bool isValid(float v, float noDataBelow) { return std::isfinite(v) && v > noDataBelow; }

void checkDem(const RasterData& dem) {
    if (dem.width < 2 || dem.height < 2 || dem.pixels.empty() ||
        dem.pixels[0].size() < static_cast<std::size_t>(dem.width) * dem.height) {
        throw SourceError("Invalid DEM: needs at least 2x2 pixels and one elevation band");
    }
    if (std::fabs(dem.row_rotation) > 1e-9 || std::fabs(dem.column_rotation) > 1e-9) {
        throw SourceError("Rotated DEM not supported (row/column rotation must be 0)");
    }
    const Grid g = gridOf(dem);
    if (!std::isfinite(g.we) || !std::isfinite(g.ns) || g.we == 0.0 || g.ns == 0.0) {
        throw SourceError("Invalid DEM: null extent or resolution");
    }
}

}  // namespace

TerrainMesh buildTerrainMesh(const RasterData& dem, const RasterData* ortho,
                             const TerrainOptions& options) {
    checkDem(dem);
    const int step = std::max(1, options.step);
    const Grid g = gridOf(dem);
    const std::vector<float>& band = dem.pixels[0];

    TerrainMesh mesh;
    mesh.cols = (dem.width + step - 1) / step;
    mesh.rows = (dem.height + step - 1) / step;
    if (mesh.cols < 2 || mesh.rows < 2) throw SourceError("DEM: step too large");
    const std::size_t n = static_cast<std::size_t>(mesh.cols) * mesh.rows;

    // 1. Sampled elevations; holes take the last valid value of the row (else the DEM
    //    minimum) so that no -99999 spikes appear.
    float zMin = 0.0f;
    bool found = false;
    for (float v : band) {
        if (!isValid(v, options.noDataBelow)) continue;
        zMin = found ? std::min(zMin, v) : v;
        found = true;
    }
    if (!found) throw SourceError("DEM has no valid elevation");

    std::vector<float> z(n);
    for (int r = 0; r < mesh.rows; ++r) {
        const int sr = std::min(r * step, dem.height - 1);
        float last = zMin;
        for (int c = 0; c < mesh.cols; ++c) {
            const int sc = std::min(c * step, dem.width - 1);
            const float v = band[static_cast<std::size_t>(sr) * dem.width + sc];
            if (isValid(v, options.noDataBelow)) last = v;
            z[static_cast<std::size_t>(r) * mesh.cols + c] = last * options.verticalExaggeration;
        }
    }
    mesh.zMin = *std::min_element(z.begin(), z.end());
    mesh.zMax = *std::max_element(z.begin(), z.end());

    // 2. Positions and UVs. A vertex sits at the pixel centre (GDAL georeferencing
    //    gives the corner).
    // UV extent: the orthophoto's if given, else the DEM's (both may come from a geotransform).
    double ue[4] = {0.0, 0.0, 0.0, 0.0};
    const bool hasUv = rasterExtent(ortho ? *ortho : dem, ue) && ue[2] > ue[0] && ue[3] > ue[1];
    if (ortho && !hasUv) throw SourceError("Orthophoto: invalid extent");
    const double uw = ue[2] - ue[0];
    const double uh = ue[3] - ue[1];

    mesh.origin[0] = g.x0;
    mesh.origin[1] = g.y0 + g.ns * (dem.height - 1);  // approximate south-west corner
    mesh.positions.resize(n * 3);
    mesh.uvs.assign(n * 2, 0.0f);
    for (int r = 0; r < mesh.rows; ++r) {
        const int sr = std::min(r * step, dem.height - 1);
        const double y = g.y0 + (sr + 0.5) * g.ns;
        for (int c = 0; c < mesh.cols; ++c) {
            const int sc = std::min(c * step, dem.width - 1);
            const double x = g.x0 + (sc + 0.5) * g.we;
            const std::size_t i = static_cast<std::size_t>(r) * mesh.cols + c;
            mesh.positions[i * 3 + 0] = static_cast<float>(x - mesh.origin[0]);
            mesh.positions[i * 3 + 1] = static_cast<float>(y - mesh.origin[1]);
            mesh.positions[i * 3 + 2] = z[i];
            if (hasUv) {
                mesh.uvs[i * 2 + 0] = static_cast<float>((x - ue[0]) / uw);
                mesh.uvs[i * 2 + 1] = static_cast<float>((ue[3] - y) / uh);
            }
            if (r == 0 && c == 0) {
                mesh.extent[0] = mesh.extent[2] = x;
                mesh.extent[1] = mesh.extent[3] = y;
            }
            mesh.extent[0] = std::min(mesh.extent[0], x);
            mesh.extent[2] = std::max(mesh.extent[2], x);
            mesh.extent[1] = std::min(mesh.extent[1], y);
            mesh.extent[3] = std::max(mesh.extent[3], y);
        }
    }

    // 3. Normals by central differences (x = east, y = north: row r-1 lies NORTH of
    //    row r).
    const double dx = std::fabs(g.we) * step;
    const double dy = std::fabs(g.ns) * step;
    mesh.normals.resize(n * 3);
    for (int r = 0; r < mesh.rows; ++r) {
        for (int c = 0; c < mesh.cols; ++c) {
            const int c0 = std::max(c - 1, 0), c1 = std::min(c + 1, mesh.cols - 1);
            const int r0 = std::max(r - 1, 0), r1 = std::min(r + 1, mesh.rows - 1);
            const auto at = [&](int rr, int cc) {
                return static_cast<double>(z[static_cast<std::size_t>(rr) * mesh.cols + cc]);
            };
            const double dzdx = (at(r, c1) - at(r, c0)) / (dx * (c1 - c0));
            const double dzdy = (at(r0, c) - at(r1, c)) / (dy * (r1 - r0));
            const double len = std::sqrt(dzdx * dzdx + dzdy * dzdy + 1.0);
            const std::size_t i = static_cast<std::size_t>(r) * mesh.cols + c;
            mesh.normals[i * 3 + 0] = static_cast<float>(-dzdx / len);
            mesh.normals[i * 3 + 1] = static_cast<float>(-dzdy / len);
            mesh.normals[i * 3 + 2] = static_cast<float>(1.0 / len);
        }
    }

    // 4. Triangles: two per cell, counter-clockwise seen from above.
    mesh.indices.reserve(static_cast<std::size_t>(mesh.cols - 1) * (mesh.rows - 1) * 6);
    for (int r = 0; r + 1 < mesh.rows; ++r) {
        for (int c = 0; c + 1 < mesh.cols; ++c) {
            const std::uint32_t nw = static_cast<std::uint32_t>(r * mesh.cols + c);
            const std::uint32_t ne = nw + 1;
            const std::uint32_t sw = nw + static_cast<std::uint32_t>(mesh.cols);
            const std::uint32_t se = sw + 1;
            mesh.indices.insert(mesh.indices.end(), {nw, sw, se, nw, se, ne});
        }
    }
    return mesh;
}

bool rasterExtent(const RasterData& r, double out[4]) {
    if (r.extent[2] > r.extent[0] && r.extent[3] > r.extent[1]) {
        for (int i = 0; i < 4; ++i) out[i] = r.extent[i];
        return true;
    }
    if (r.width <= 0 || r.height <= 0 || r.we_resolution == 0.0 || r.ns_resolution == 0.0) {
        return false;
    }
    const double x1 = r.x_upper_left + r.we_resolution * r.width;
    const double y1 = r.y_upper_left + r.ns_resolution * r.height;
    out[0] = std::min(r.x_upper_left, x1);
    out[2] = std::max(r.x_upper_left, x1);
    out[1] = std::min(r.y_upper_left, y1);
    out[3] = std::max(r.y_upper_left, y1);
    return out[2] > out[0] && out[3] > out[1];
}

bool sampleElevation(const RasterData& dem, double x, double y, double& z, float noDataBelow) {
    if (dem.width < 2 || dem.height < 2 || dem.pixels.empty()) return false;
    const Grid g = gridOf(dem);
    // Position in pixels, relative to pixel centres.
    const double fc = (x - g.x0) / g.we - 0.5;
    const double fr = (y - g.y0) / g.ns - 0.5;
    if (fc < 0.0 || fr < 0.0 || fc > dem.width - 1 || fr > dem.height - 1) return false;
    const int c = std::min(static_cast<int>(fc), dem.width - 2);
    const int r = std::min(static_cast<int>(fr), dem.height - 2);
    const double tc = fc - c, tr = fr - r;
    const std::vector<float>& band = dem.pixels[0];
    const auto at = [&](int rr, int cc) { return band[static_cast<std::size_t>(rr) * dem.width + cc]; };
    const float v00 = at(r, c), v01 = at(r, c + 1), v10 = at(r + 1, c), v11 = at(r + 1, c + 1);
    if (!isValid(v00, noDataBelow) || !isValid(v01, noDataBelow) ||
        !isValid(v10, noDataBelow) || !isValid(v11, noDataBelow)) {
        return false;
    }
    z = (v00 * (1 - tc) + v01 * tc) * (1 - tr) + (v10 * (1 - tc) + v11 * tc) * tr;
    return true;
}

}  // namespace geoback
