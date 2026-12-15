# Architecture du backend `geoback`

## Principe

Le frontend n'appelle qu'une classe : `geoback::LayerManager`. Elle reçoit une
source (fichier, flux), la lit avec GDAL, garde les données dans un registre et
renvoie des tableaux prêts pour OpenGL. Le frontend ne voit ni GDAL ni PostGIS.

```
 frontend (OpenGL)
      │  #include "geoback/layer_manager.h"
      ▼
 LayerManager ──────── événements (Added / Removed / Modified)
      │
      ├── registry/   liste des couches (id -> LayerInfo + VectorData)
      ├── vector/     lecture + triangulation (earcut), export shapefile
      └── common/     utilitaires GDAL
```

Version actuelle : **shapefiles uniquement** (décision d'équipe). Les modules prévus
ensuite (`storage/` PostGIS, `sources/` flux, `raster/`, traitements) sont suspendus.

## Arborescence (état actuel)

| Chemin | Rôle | Phase |
|---|---|---|
| `include/geoback/types.h` | `LayerId`, `LayerKind` | 1 |
| `include/geoback/error.h` | `Error`, `LayerNotFound`, `SourceError` | 1 |
| `include/geoback/mesh.h`, `attribute_table.h`, `vector_data.h` | données d'une couche vectorielle | 1 |
| `include/geoback/source_descriptor.h` | quoi ouvrir (type `File`, chemin, couche) | 1 |
| `include/geoback/layer_info.h`, `layer_events.h` | métadonnées, événements | 1 |
| `include/geoback/layer_manager.h` | point d'entrée unique | 1 |
| `src/layer_manager.cpp` | `LayerManager::Impl` : relie les modules | 1 |
| `src/registry/layer_registry.*` | `std::map<LayerId, LayerEntry>`, ids jamais réutilisés | 1 |
| `src/common/gdal_utils.*` | initialisation GDAL unique, messages d'erreur, ouverture | 1 |
| `src/vector/vector_loader.*` | ex-`ShapefileLoader` : couche OGR -> `VectorData` | 1 |
| `src/vector/vector_exporter.*` | relit la source, écrit un nouveau shapefile avec la table | 1 |
| `third_party/mapbox/earcut.hpp` | triangulation (licence ISC) | 1 |

Code des camarades, pas encore intégré au `LayerManager` (headers publics hérités) :

| Fichier | Auteur | Intégration prévue |
|---|---|---|
| `include/geoback/wfs.hpp`, `src/wfs.cpp` | Ashrafsellak9 | intégré via `SourceDescriptor::wfs` (`src/sources/wfs_source`) |
| `include/geoback/wms.hpp`, `src/wms.cpp` | Ashrafsellak9 | intégré via `SourceDescriptor::wms` (`src/sources/wms_source`, couche raster) |
| `include/geoback/wmts.hpp`, `src/wmts.cpp` | Rihani26 | remplacé par `src/sources/wmts_source` ; à retirer quand `test_wmts` et `examples/wmts_viewer.cpp` auront migré |
| `src/export_shapefile.*` | TOM77130 | remplacé par `vector/vector_exporter` ; à retirer après accord de l'auteur (utilisé seulement par `test_shapefile`) |
| `include/geoback/city_building.hpp`, `src/city_building.cpp` | Adnan | phase à décider |
| `include/geoback/version.hpp`, `src/version.cpp` | romainbernasconi1 | inchangé |

## Règles de dépendance

- `layer_manager` peut appeler tous les modules ; aucun module ne dépend de `layer_manager`.
- `vector` ne dépend que de `common` (et plus tard de `sources` / `storage`).
- Les headers privés peuvent inclure GDAL ; les headers publics jamais.

## Parcours d'un import (Phase 1)

1. `importLayer(source)` reçoit un fichier.
2. `VectorLoader::load` ouvre le fichier, lit la couche, triangule, remplit la table.
   Toute erreur lance `SourceError` **avant** que le registre ne soit touché.
3. Le `LayerInfo` est construit, `LayerRegistry::add` attribue l'identifiant.
4. L'événement `Added` est émis, puis l'identifiant est renvoyé.

`removeLayer` retire l'entrée du registre (les données sont libérées), puis émet `Removed`.

## Parcours d'un export

1. `exportLayer(id, outPath)` récupère l'entrée (`LayerNotFound` sinon).
2. `VectorExporter` vérifie le chemin (`.shp`, pas l'origine, rien d'existant, dossier
   présent), rouvre la source et contrôle qu'elle correspond toujours à la table.
3. Il écrit chaque objet : géométrie de la source (double), attributs de la table.
4. En cas d'erreur pendant l'écriture, les fichiers partiels sont supprimés.

Pourquoi relire la source : les sommets OpenGL sont en `float` recentrés et les polygones
triangulés ; reconstruire le fichier à partir d'eux perdrait de la précision et la forme
des polygones.

## Choix et raisons

- **Registre en `std::map`** : les éléments ne bougent pas en mémoire, donc la référence
  renvoyée par `getVectorData` reste valable tant que la couche existe.
- **Identifiants croissants, jamais réutilisés** : un buffer OpenGL resté chez le front
  ne peut pas être confondu avec une nouvelle couche. `0` = « aucune couche ».
- **Lecture complète avant l'enregistrement** : un import raté ne laisse aucune trace.
- **Événements synchrones, pas de thread-safety** : simple à expliquer et suffisant pour
  une application dont l'interface tourne dans un seul thread.
- **GDAL privé** : le frontend compile sans les en-têtes GDAL (vérifié par
  `tests/test_public_headers.cpp`, qui ne reçoit que `include/`).

| `src/sources/wfs_source.*` | import WFS : emprise, conversion des courbes, reprojection Lambert-93, puis `VectorLoader` | 2 |
| `include/geoback/raster_data.h` | données d'une couche raster (pixels RGBA + emprise), commun à WMS, WMTS, GeoTIFF | 2 |
| `src/sources/wms_source.*` | import WMS : requête GetMap en Lambert-93, lecture RGBA (gris -> RGB) | 2 |
| `src/vector/extrusion.*` | extrusion 2,5D : toits + murs ; sol pris dans le MNT pour les contours 2D (via `terrain/sampleElevation`) | 3 |
| `src/sources/wmts_source.*` | import WMTS : tuiles du GetCapabilities reprojetées en Lambert-93 sur l'emprise, lecture RGBA (couche raster) | 2 |
