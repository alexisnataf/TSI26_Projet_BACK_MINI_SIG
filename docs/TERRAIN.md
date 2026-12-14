# DEM draped over orthophoto (back)

Private module `src/terrain/terrain_mesh.{h,cpp}`: turns a DEM (`RasterData`, band 0 = elevations)
into a triangle mesh with UV coordinates, so an orthophoto (RGBA `RasterData` from WMS/WMTS) can be draped on it.

- `buildTerrainMesh(dem, &ortho, options)` -> `TerrainMesh` (positions relative to `origin`, normals, UVs, indices).
- `sampleElevation(dem, x, y, z)` -> interpolated elevation (to put buildings on the ground).
- UV: `v = 0` at the TOP of the orthophoto (first row of `pixels`), like every `RasterData`.
- Float positions are relative to `origin` (double): Lambert-93 coordinates do not fit in a float.

## Public API proposal (MUST be validated by the team before touching include/geoback)

Nothing is added to the public contract for now (see CLAUDE.md). Idea: a method
`LayerManager::getTerrainMesh(demLayerId, orthoLayerId, step)` returning a structure without GDAL types.

## Not tested

Loading a real GeoTIFF DEM and a real orthophoto: the test uses a synthetic DEM.
