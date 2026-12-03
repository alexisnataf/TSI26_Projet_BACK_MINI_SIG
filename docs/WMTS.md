# Module WMTS (back)

Fichiers : `include/geoback/wmts.hpp`, `src/wmts.cpp` (le CMake les prend tout seul, rien à modifier).
Dépendance : GDAL uniquement (driver WMTS intégré).

## API (namespace `geoback`)

| Fonction | Rôle |
|---|---|
| `WmtsClient::listLayers(url, &err)` | liste les couches d'un serveur (`id` + titre) |
| `open({url, layer, tileMatrixSet, style, format})` | ouvre une couche, `false` + `lastError()` si échec |
| `info()` | taille, nb de bandes, CRS (WKT), emprise, niveaux de zoom |
| `readRegion(bbox, w, h)` | pixels RGBA en mémoire (`wmts::Image`) pour le front |
| `exportToFile(path, bbox, w, h)` | écrit PNG / JPEG / GeoTIFF (déduit de l'extension) |
| `close()`, `isOpen()`, `lastError()` | gestion de l'état |

La `bbox` est exprimée **dans le CRS du flux** (`info().crsWkt`, souvent EPSG:3857 en mètres).
Les champs vides de `Config` = valeurs par défaut du serveur.

## Exemple

```cpp
#include "geoback/wmts.hpp"
using namespace geoback;

std::string err;
auto layers = WmtsClient::listLayers("https://exemple.org/wmts?SERVICE=WMTS&REQUEST=GetCapabilities", &err);

WmtsClient w;
if (!w.open({url, layers[0].id})) { /* w.lastError() */ }
auto info = w.info();
auto img  = w.readRegion(info.extent, 512, 512);     // img.pixels : R,G,B,A entrelacés
w.exportToFile("carte.png", info.extent, 1024, 1024);
```

## Tester sans internet

```
python3 tests/mock/mock_wmts_server.py 8089 &
g++ -std=c++17 tests/test_wmts.cpp -Iinclude $(gdal-config --cflags) build/libgeoback.a $(gdal-config --libs) -o build/test_wmts
./build/test_wmts                       # ou : ./build/test_wmts <url_capabilities> <layer>
```

## Notes
- Serveur à une seule couche : `listLayers` renvoie une entrée avec `id` vide ; `open` avec `layer` vide marche alors.
- Plusieurs couches et `layer` vide : `open` échoue avec un message explicite.
- Pour le merge avec WMS/WFS : chacun a ses propres fichiers (`wms.*`, `wfs.*`, `wmts.*`), on peut mettre en commun `BBox` et `Image` plus tard dans un `common.hpp`.
