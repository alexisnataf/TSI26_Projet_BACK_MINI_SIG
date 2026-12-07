# WMTS module (back)

A WMTS stream provides **image tiles** (a base map: aerial photo, plan, drawn cadastre). It contains no
features and no attribute table (see the WFS), and it is not suitable for a DEM: the tiles are 8-bit
images, not altitudes.

## Usage (frontend): a raster layer, like the WMS

```cpp
#include "geoback/layer_manager.h"

geoback::LayerManager manager;
try {
    // GetCapabilities URL, layer identifier, extent in Lambert-93 (EPSG:2154), image size in pixels
    geoback::LayerId id = manager.importLayer(geoback::SourceDescriptor::wmts(
        "https://data.geopf.fr/wmts?SERVICE=WMTS&VERSION=1.0.0&REQUEST=GetCapabilities",
        "ORTHOIMAGERY.ORTHOPHOTOS", 842000, 6516000, 844000, 6517000, 1024, 512));

    const geoback::RasterData& image = manager.getRasterData(id);
    // image.pixels: RGBA, first row = top (north); image.extent / image.crsWkt: where it goes
    // glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width, image.height, 0,
    //              GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());
} catch (const geoback::Error& e) {
    // unreachable server, unknown layer, invalid extent or size...
}
```

- Same contract as the WMS (`SourceDescriptor::wms`): the layer has `LayerKind::Raster` and is read with
  `getRasterData`. The caller picks a width/height matching the extent's proportions (otherwise the image
  is stretched).
- The area is requested **once** at import: for another area or zoom, import a new layer and remove the old one.
- The import is **blocking** (tiles are downloaded): do not call it from the render loop, and keep all
  `LayerManager` calls in the same thread (see `CONTRAT_API.md`).
- The part of the extent outside the layer is **transparent**, so layers can be stacked (photo + cadastre).
- An empty `layerName` means the server's only layer; a server with several layers and no `layerName`
  throws `SourceError`. A raster layer cannot be exported (`exportLayer` throws `ExportError`).

## Code (backend)

`src/sources/wmts_source.*` (private):
- `loadWmts(source)` opens `WMTS:<url>,layer=<id>` with GDAL, reprojects to Lambert-93 over the exact
  extent in memory (like `gdalwarp`, with an alpha channel), and returns a `RasterData`.
- `listWmtsLayers(url)` lists the layers of a server.

`LayerManager::importLayer` calls `loadWmts` for `SourceType::Wmts`.

The old standalone client (`include/geoback/wmts.hpp`, `src/wmts.cpp`) is superseded by this module and
will be removed once `tests/test_wmts.cpp` and `examples/wmts_viewer.cpp` have migrated.

## Tests

Manual (a server is needed; a local fake server avoids the internet):

```
python3 tests/mock/mock_wmts_server.py 8089 &
./build/test_wmts_source                              # adapter + LayerManager
./build/test_wmts_source "<GetCapabilities URL>"      # real server
```

Not verified: a real WMTS server end to end with this code (tested with the fake server).
