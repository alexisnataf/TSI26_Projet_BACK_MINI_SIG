# geoback

geoback is the back-end library of the TSI26 mini-GIS project.

It reads geographic data (Shapefile and other vector files, GeoTIFF, CityGML, and WFS, WMS and WMTS services) with GDAL and prepares it for display with OpenGL.

## How the front-end uses it

The front-end mainly uses the class geoback::LayerManager:

    #include "geoback/layer_manager.h"

## Folders

- `include/geoback/`: public headers, used by the front-end (no GDAL types).
- `src/`: implementation (GDAL access, layer list, data sources, processing).

## Other pages

The other pages (architecture, API contract, WMTS, CityGML...) come from the `docs/` folder.