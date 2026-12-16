# DEM draped over orthophoto (back)

Private module `src/terrain/terrain_mesh.{h,cpp}`: turns a DEM (`RasterData`, band 0 = elevations)
into a triangle mesh with UV coordinates, so an orthophoto (RGBA `RasterData` from WMS/WMTS) can be draped on it.

- `buildTerrainMesh(dem, &ortho, options)` -> `TerrainMesh` (positions relative to `origin`, normals, UVs, indices).
- `sampleElevation(dem, x, y, z)` -> interpolated elevation (to put buildings on the ground).
- UV: `v = 0` at the TOP of the orthophoto (first row of `pixels`), like every `RasterData`.
- Float positions are relative to `origin` (double): Lambert-93 coordinates do not fit in a float.

## Public API (LayerManager)

`LayerManager::getTerrainMesh(demLayerId, orthoLayerId = InvalidLayerId, options)` returns a
`TerrainMesh` (types in the public header `include/geoback/terrain_mesh.h`, no GDAL types).
The DEM and the optional orthophoto are raster layers already imported in the LayerManager.
No layer is created and no event is emitted. Still to be validated by the team.

## Not tested

Draping a real orthophoto (WMS/WMTS) on a real DEM: `test_terrain_mesh` uses a synthetic DEM,
`test_terrain_layer` uses `data/flood.tif` through the LayerManager.
