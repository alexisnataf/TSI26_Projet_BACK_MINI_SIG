#pragma once

// Terrain mesh: a DEM (RasterData with one elevation band) turned into triangles,
// with texture coordinates to drape an orthophoto on it.
// PRIVATE header: the types are in include/geoback/terrain_mesh.h, the functions stay here.

#include "geoback/raster_data.h"
#include "geoback/terrain_mesh.h"  // TerrainOptions, TerrainMesh (public types)

namespace geoback {

// Builds the mesh. If ortho is not null, UVs are computed against its extent; otherwise
// against the DEM's. Throws SourceError if the DEM is unusable.
TerrainMesh buildTerrainMesh(const RasterData& dem, const RasterData* ortho = nullptr,
                             const TerrainOptions& options = TerrainOptions());

// Extent (minX, minY, maxX, maxY) of a raster: RasterData::extent when it is filled (WMS,
// WMTS), otherwise computed from the geotransform (LoaderGeoTiff leaves extent empty).
// Returns false if neither is usable.
bool rasterExtent(const RasterData& raster, double out[4]);

// Bilinear elevation of the DEM at point (x, y). Returns false outside the DEM or if one
// of the 4 neighbouring pixels has no data. Useful to put buildings on the ground.
bool sampleElevation(const RasterData& dem, double x, double y, double& z,
                     float noDataBelow = -1000.0f);

}  // namespace geoback
