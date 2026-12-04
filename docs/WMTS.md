# WMTS module (back)

Files: `include/geoback/wmts.hpp`, `src/wmts.cpp` (CMake picks them up on its own, nothing to change).
Dependency: GDAL only (built-in WMTS driver).

> Note: this document describes the standalone `WmtsClient` API. The code that `LayerManager` is meant
> to use is the private module `src/sources/wmts_source.*` (`loadWmts`, `listWmtsLayers`), see
> `docs/ARCHITECTURE.md`. `wmts.hpp` / `wmts.cpp` are to be removed once the test and the viewer
> have migrated.

A WMTS stream provides **image tiles** (a base map). It contains no features and no attribute
table: for that, see the WFS.

## API (namespace `geoback`)

| Function | Purpose |
|---|---|
| `WmtsClient::listLayers(url, &err)` | lists the layers of a server (`id` + title) |
| `open({url, layer, tileMatrixSet, style, format})` | opens a layer, `false` + `lastError()` on failure |
| `info()` | size, number of bands, CRS (WKT), extent, zoom levels |
| `readRegion(bbox, w, h)` | pixels in memory (`wmts::Image`) for the frontend |
| `exportToFile(path, bbox, w, h)` | writes PNG / JPEG / GeoTIFF (inferred from the extension) |
| `close()`, `isOpen()`, `lastError()` | state management |

The `bbox` is expressed **in the stream's CRS** (`info().crsWkt`, often EPSG:3857 in metres).
Empty fields in `Config` = the server's default values.
A `bbox` that exceeds the layer's extent is accepted: the part outside the layer stays 0
(transparent if RGBA).

## Example

```cpp
#include "geoback/wmts.hpp"
using namespace geoback;

std::string err;
auto layers = WmtsClient::listLayers("https://example.org/wmts?SERVICE=WMTS&REQUEST=GetCapabilities", &err);

WmtsClient w;
if (!w.open({url, layers[0].id})) { /* w.lastError() */ }
auto info = w.info();
auto img  = w.readRegion(info.extent, 512, 512);     // img.pixels: interleaved R,G,B,A
w.exportToFile("map.png", info.extent, 1024, 1024);
```

## Testing without internet

```
python3 tests/mock/mock_wmts_server.py 8089 &
g++ -std=c++17 tests/test_wmts.cpp -Iinclude $(gdal-config --cflags) build/libgeoback.a $(gdal-config --libs) -o build/test_wmts
./build/test_wmts                       # or: ./build/test_wmts <capabilities_url> <layer>
```

## Notes
- Single-layer server: `listLayers` returns one entry with an empty `id`; `open` with an empty `layer` then works.
- Several layers and an empty `layer`: `open` fails with an explicit message.
- A WMTS stream gives images, not altitudes: it is not suitable for a DEM.
