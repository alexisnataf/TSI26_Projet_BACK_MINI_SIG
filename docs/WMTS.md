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
    // image.pixels[b]: one float array per band (0 = R, 1 = G, 2 = B, 3 = alpha), values 0..255,
    // width * height values, first row = top (north). image.extent / image.crsWkt: where it goes.
    // For an OpenGL texture the bands must be interleaved into bytes, see below.
} catch (const geoback::Error& e) {
    // unreachable server, unknown layer, invalid extent or size...
}
```

### Building an OpenGL texture

`RasterData` stores one float array per band (the format shared by the WMS, WMTS and GeoTIFF), so an
RGBA texture needs one conversion step. A colour WMTS layer has 4 bands (alpha is always present):

```cpp
std::vector<unsigned char> rgba(static_cast<size_t>(image.width) * image.height * 4);
for (size_t i = 0; i < static_cast<size_t>(image.width) * image.height; ++i)
    for (int b = 0; b < 4; ++b)
        rgba[i * 4 + b] = static_cast<unsigned char>(image.pixels[b][i]);
glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width, image.height, 0,
             GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
```

Georeferencing (same fields as the WMS and the GeoTIFF loader): `x_upper_left`, `y_upper_left`,
`we_resolution` (pixel width), `ns_resolution` (pixel height, **negative**), `row_rotation` and
`column_rotation` (0: north is up). Check `layer_count` rather than assuming 4.

### Behaviour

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
