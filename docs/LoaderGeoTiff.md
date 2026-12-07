# geoback

Bibliothèque C++17 de traitement des données géographiques (backend du mini-SIG).

**Loader de GeoTiff** : lit un fichier `.tiff` avec des métadonnées de géolocalisation et permet d'accéder à certains de ses paramètres et de récupérer des buffers des bandes.

## Prérequis

- CMake ≥ 3.21, compilateur C++17
- GDAL : `sudo apt install libgdal-dev`
- `git` et un accès Internet à la première configuration

## Intégration dans le projet front

```cmake
add_subdirectory(external/geoback)          # sous-module Git
target_link_libraries(app PRIVATE geoback)
```

```cpp
#include "geoback/LoaderGeoTiff.h"
```

Le front n'a pas besoin d'inclure GDAL.

## Utilisation

```cpp
geoback::ShapefileLoader loader;

LoaderGeoTiff  loader;
loader.load("/chemin/vers/fichier.tif");
```

- À appeler pour chaque fichier .tif chargé.

## Fonctions existantes

### load(std::string)

Charge le fichier en entrée dans le loader, prend le chemin du fichier en entrée

### Getters

#### GetWidth() -> int

Renvoie la largeur des rasters en pixels

#### GetHeight() -> int

Renvoie la hauteur des rasters en pixels

#### GetLayerCount() -> int

Renvoie le nombre de bandes du raster

#### GetGeoTransform() -> double*

Renvoie les paramètres de cordonnées du raster avec :

| Index de l'array | Contenu |
|---|---|
| 0 | Coordonnée x du pixel haut gauche |
| 1 | Résolution west-est d'un pixel |
| 2 | Valeur nulle |
| 3 | Coordonnée y du pixel haut gauche|
| 4 | Valeur nulle | 
| 5 | Résolution nord-sud d'un pixel |


#### GetProjectionRef() -> std::string

Renvoie le système de projection du raster

### BufferRasterLayer(int layer_index) -> float*

Renvoie un buffer des pixels de la bande layer_index (indexation commence à 1)



## Limites actuelles

- La taille du geotiff ne doit pas être trop grande (allocation mémoire échoue sinon)
- Il faut peut être une fonction pour faire la transposée de l'image vers le rendu graphique mais possiblement à faire en front 
- Aucune gestion des erreurs pour l'instant

## Tests

Modifier le chemin du fichier dans le fichier tests/test.cpp

```bash
cmake -S . -B build && cmake --build build && ./build/test_geotiff
```