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
      ├── vector/     lecture + triangulation (earcut), export, intersection
      ├── raster/     lecture d'une fenêtre                     (Phase 3)
      ├── sources/    SourceDescriptor -> jeu de données GDAL    (Phase 3)
      ├── storage/    MemoryStore / PostgisStore                 (Phase 2)
      └── common/     GDAL, CRS, configuration, réseau
```

## Arborescence (état actuel)

| Chemin | Rôle | Phase |
|---|---|---|
| `include/geoback/types.h` | `LayerId`, `LayerKind` | 1 |
| `include/geoback/error.h` | `Error`, `LayerNotFound`, `SourceError`, `WrongLayerKind` | 1 |
| `include/geoback/mesh.h`, `attribute_table.h`, `vector_data.h` | données d'une couche vectorielle | 1 |
| `include/geoback/source_descriptor.h` | quoi ouvrir (type, chemin/URL, couche, options) | 1 (seul `File` est géré) |
| `include/geoback/layer_info.h`, `layer_events.h` | métadonnées, événements | 1 |
| `include/geoback/layer_manager.h` | point d'entrée unique | 1 |
| `src/layer_manager.cpp` | `LayerManager::Impl` : relie les modules | 1 |
| `src/registry/layer_registry.*` | `std::map<LayerId, LayerEntry>`, ids jamais réutilisés | 1 |
| `src/common/gdal_utils.*` | initialisation GDAL unique, messages d'erreur, ouverture | 1 |
| `src/vector/vector_loader.*` | ex-`ShapefileLoader` : couche OGR -> `VectorData` | 1 |
| `third_party/mapbox/earcut.hpp` | triangulation (licence ISC) | 1 |

Code des camarades, pas encore intégré au `LayerManager` (headers publics hérités) :

| Fichier | Auteur | Intégration prévue |
|---|---|---|
| `include/geoback/wfs.hpp`, `src/wfs.cpp` | Ashrafsellak9 | `sources/wfs_source` (Phase 3) |
| `include/geoback/wms.hpp`, `src/wms.cpp` | Ashrafsellak9 | `sources/wms_source` (Phase 3) |
| `include/geoback/wmts.hpp`, `src/wmts.cpp` | Rihani26 | `sources/wms_source` (Phase 3) |
| `src/export_shapefile.*` | TOM77130 | remplacé par `vector/vector_exporter` (Phase 4) après accord |
| `include/geoback/city_building.hpp`, `src/city_building.cpp` | Adnan | phase à décider |
| `include/geoback/version.hpp`, `src/version.cpp` | romainbernasconi1 | inchangé |

## Règles de dépendance

- `layer_manager` peut appeler tous les modules ; aucun module ne dépend de `layer_manager`.
- `vector` et `raster` passent par `sources`, `storage` et `common`, et ne dépendent pas
  l'un de l'autre.
- Les headers privés peuvent inclure GDAL ; les headers publics jamais.

## Parcours d'un import (Phase 1)

1. `importLayer(source)` : seul `SourceType::File` est accepté.
2. `VectorLoader::load` ouvre le fichier, lit la couche, triangule, remplit la table.
   Toute erreur lance `SourceError` **avant** que le registre ne soit touché.
3. Le `LayerInfo` est construit, `LayerRegistry::add` attribue l'identifiant.
4. L'événement `Added` est émis, puis l'identifiant est renvoyé.

`removeLayer` retire l'entrée du registre (les données sont libérées), puis émet `Removed`.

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
