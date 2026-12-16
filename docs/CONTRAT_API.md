# Contrat d'API : ce que le frontend peut utiliser

Seul `#include "geoback/layer_manager.h"` est nécessaire : il inclut tous les types.
Le frontend n'a pas besoin de GDAL.

## Intégration CMake

```cmake
include(FetchContent)
FetchContent_Declare(geoback
    GIT_REPOSITORY https://github.com/alexisnataf/TSI26_Projet_BACK_MINI_SIG.git
    GIT_TAG        <tag ou commit précis>)
FetchContent_MakeAvailable(geoback)
target_link_libraries(app PRIVATE geoback)
```

Les tests du backend ne sont pas compilés dans ce cas. GDAL (`libgdal-dev`) doit être
installé sur la machine, car `geoback` s'y lie.

## Fonctions disponibles (version 1 : shapefiles)

| Fonction | Rôle | Erreurs |
|---|---|---|
| `LayerManager()` | gestionnaire sans base de données | |
| `setListener(listener)` | un seul abonné ; `{}` pour se désabonner | |
| `importLayer(const SourceDescriptor&)` | importe une couche, émet `Added`, renvoie son id | `SourceError` |
| `importLayer(const std::string& path)` | raccourci pour un fichier | `SourceError` |
| `removeLayer(id)` | supprime, **puis** émet `Removed` | `LayerNotFound` |
| `listLayers()` | `std::vector<LayerInfo>` dans l'ordre d'import | |
| `getLayerInfo(id)` | métadonnées | `LayerNotFound` |
| `getVectorData(id)` | `const VectorData&`, valable jusqu'à la suppression | `LayerNotFound` |
| `selectWithinRadius(id, referenceRow, radiusMetres)` | indices des autres entités d'une couche vectorielle locale à distance XY minimale inférieure ou égale au rayon en mètres, en Lambert-93. La source doit rester inchangée depuis l'import. | `LayerNotFound`, `SourceError`, `Error` si la sélection ne peut pas être calculée |
| `extrudeLayer(id, heightField = "hauteur", defaultHeight = 3, demId = InvalidLayerId)` | nouvelle couche 3D (toits + murs dans `polygons`, z en m) ; avec `demId`, les contours 2D sont posés sur le MNT ; émet `Added` | `LayerNotFound`, `Error` si pas de polygones ou si `demId` n'est pas un raster |
| `getTerrainMesh(demId, orthoId = InvalidLayerId, options = TerrainOptions())` | maillage 3D du terrain à partir d'une couche raster MNT (`TerrainMesh` : positions relatives à `origin`, normales, UV, indices) ; avec `orthoId`, UV calculées sur l'emprise de l'orthophoto à draper ; ne crée pas de couche, aucun événement | `LayerNotFound`, `Error` si une couche n'est pas un raster, `SourceError` si le MNT est inutilisable |
| `getRasterData(id)` | `const RasterData&` d'une couche raster, valable jusqu'à la suppression | `LayerNotFound`, `Error` si ce n'est pas un raster |
| `exportLayer(id, outPath)` | écrit un **nouveau** shapefile (`.shp`) ; aucun événement ; couches vectorielles seulement | `LayerNotFound`, `ExportError` |
| `IntersectLayer(inputId, maskId, outPath)` | Réalise une intersection entre deux couches et sort un fichier en sortie |
| `intersectCityGmlWithShapefile(cityGmlId, maskId, outPath)` | filtre les bâtiments CityGML par intersection des empreintes 2D avec le shapefile ; écrit le CityGML complet retenu dans `outPath` et renvoie son maillage 3D ; aucune couche ni événement ajouté | `LayerNotFound`, `Error`, `SourceError` |

Rien d'autre n'est promis : les fonctions suivantes (PostGIS, flux, raster,
traitements) seront ajoutées dans une version ultérieure, une fois validées par l'équipe.

## Types

| Type | Header | Contenu |
|---|---|---|
| `LayerId` | `types.h` | `std::uint32_t`, jamais réutilisé ; `InvalidLayerId = 0` |
| `LayerKind` | `types.h` | `Vector`, `Raster` |
| `Mesh` | `mesh.h` | `vertices` (x,y,z float), `indices` (uint32), `featureIds` (un par sommet) |
| `AttributeTable` | `attribute_table.h` | `fields`, `rows[i][j]` en texte UTF-8, vide = absent |
| `VectorData` | `vector_data.h` | `points`, `lines`, `polygons`, `table`, `origin[3]`, `halfWidth`, `halfHeight`, `extent[4]`, `crsWkt` |
| `RasterData` | `raster_data.h` | `width`, `height`,`layer_count` (nombre de bandes de l'image), `pixels` (vector de layer_count éléments float* remplis avec les pixels, un élément par bande de l'image), `extent[4]`, `crsWkt`,`x_upper_left` , `y_upper_left` (cordonnées x,y du pixel supérieur gauche de l'image dans le système de coordonnées de l'image),`we_resolution`,`ns_resolution`(résolution ouest-est et nord-sud des pixels de l'image),`row_rotation`,`column_rotation` (rotation des lignes et des colonnes, vaut généralement 0 quand le haut de l'image est orienté vers le Nord),`pixels_min`,`pixels_max` (vecteurs avec les valeurs minimales et maximales de chaque bande) |
| `SourceDescriptor` | `source_descriptor.h` | `type` (`File`, `Wfs`, `Wms`, `Wmts`, `GeoTiffFile`), `location`, `layerName`, `bbox[4]` (Lambert-93, flux), `imageWidth`/`imageHeight` (WMS, WMTS), `options` (réservé) ; `file(path)`, `wfs(url, couche, minX, minY, maxX, maxY)`, `wms(url, couche, minX, minY, maxX, maxY, largeur, hauteur)`, `wmts(url, couche, minX, minY, maxX, maxY, largeur, hauteur)` |
| `LayerInfo` | `layer_info.h` | `id`, `name`, `kind`, `source`, `crsWkt`, `extent[4]`, `featureCount` |
| `SourceDescriptor` | `source_descriptor.h` | `type` (`File`, `Wfs`, `Wms`), `location`, `layerName`, `bbox[4]` (Lambert-93, flux), `imageWidth`/`imageHeight` (WMS), `options` (réservé) ; `file(path)`, `wfs(url, couche, minX, minY, maxX, maxY)`, `wms(url, couche, minX, minY, maxX, maxY, largeur, hauteur)` |
| `GeometryType` | `types.h` | `None`, `Point`, `Line`, `Polygon`, `Mixed` : déduit des maillages remplis (multi-géométries comprises) ; `None` pour un raster |
| `TerrainMesh`, `TerrainOptions` | `terrain_mesh.h` | `cols`, `rows`, `origin[2]`, `extent[4]`, `zMin`, `zMax`, `positions` (x,y,z float), `normals`, `uvs` (v = 0 en haut de l'ortho), `indices` (uint32, GL_TRIANGLES) ; options : `step`, `verticalExaggeration`, `noDataBelow` |
| `LayerInfo` | `layer_info.h` | `id`, `name`, `kind`, `geometryType`, `source`, `crsWkt`, `extent[4]`, `featureCount` |
| `LayerEvent`, `LayerListener` | `layer_events.h` | `type` (`Added`/`Removed`) + `id` ; `std::function<void(const LayerEvent&)>` |

Coordonnée réelle d'un sommet = sommet + `origin`. Voir `docs/vector.md`.

Les énumérations (`LayerKind`, `SourceType`, `LayerEventType`) recevront de nouvelles
valeurs dans les versions suivantes : prévoir un cas `default` dans les `switch`.

## Événements

- Émis **dans le thread appelant**, avant le retour de la fonction.
- `Added` : la couche est complète, `getVectorData(id)` fonctionne déjà.
- `Removed` : la couche est déjà supprimée ; libérer les buffers OpenGL. `getVectorData(id)`
  lance `LayerNotFound`.
- Un appel raté n'émet rien.
- L'abonné ne doit pas lancer d'exception : elle remonterait à l'appelant.

## Erreurs

Toutes dérivent de `geoback::Error` (elle-même `std::runtime_error`).

| Exception | Quand |
|---|---|
| `LayerNotFound` | identifiant inconnu ou supprimé (`id()` le donne) |
| `SourceError` | fichier introuvable, illisible, sans couche, ou sans objet |
| `ExportError` | chemin sans `.shp`, fichier d'origine visé, fichier déjà présent, dossier absent, source disparue ou modifiée depuis l'import ; aucun fichier n'est laissé |

## Threads

`LayerManager` n'est **pas** thread-safe : tous les appels depuis un même thread.

## Journal des changements du contrat

| Date | Changement |
|---|---|
| 2026-12-16 | **Ajouté** `LayerManager::getTerrainMesh(demId, orthoId, options)` et le header public `terrain_mesh.h` (`TerrainMesh`, `TerrainOptions`, déplacés depuis `src/terrain/`). **À valider par l'équipe.** |
| 2026-12-15 | **Ajouté** `LayerManager::intersectCityGmlWithShapefile(cityGmlId, maskId, outPath)` : accès public à l'intersection CityGML/shapefile, avec retour du maillage 3D et écriture du GML sélectionné. |
| 2026-12-14 | **Ajouté** paramètre optionnel `demId` à `extrudeLayer` : les bâtiments 2D sont posés sur le MNT (altitude la plus basse sous chaque bâtiment). |
| 2026-12-10 | **Comportement** : `importLayer` accepte un fichier CityGML (bâtiments 3D, sans base de données), rendu comme une couche vectorielle de polygones ; `exportLayer` refuse une telle couche (`ExportError`). Aucune signature ni valeur d'énumération ajoutée. Voir `citygml.md`. |
| 2026-12-10|**Modifié** `RasterData` ajout de deux vecteurs `pixels_min` et `pixels_max` |
| 2026-12-09 | **Ajouté** `LayerManager::extrudeLayer(id, heightField, defaultHeight)` : extrusion 2,5D des bâtiments (nouvelle couche 3D). |
| 2026-12-08| **Modifié** `RasterData`, modification du contenu de `pixels` et ajout de `layer_count`,`x_upper_left`, `y_upper_left`,`we_resolution`,`ns_resolution`,`row_rotation`,`column_rotation` **Ajouté** `GeoTiffFile` dans `SourceDescriptor type` |
| 2026-12-07 | **Ajouté** `GeometryType` (`types.h`) et le champ `LayerInfo::geometryType` (valeur par défaut `None`). Ajout seul : le code existant du front compile sans changement. |
| 2026-12-04 | **Ajouté** `LayerKind::Raster`, `RasterData` (`raster_data.h`), `SourceType::Wms`, `SourceDescriptor::wms(...)`, `imageWidth`/`imageHeight`, `LayerManager::getRasterData(id)`. `exportLayer` lance `ExportError` sur une couche raster. |
| 2026-12-03 | **Supprimé** `geoback/loader_shapefile.h` (`ShapefileLoader`, `ShapeData`). Le chargement passe par `LayerManager::importLayer`. `Mesh` → `mesh.h`, `AttributeTable` → `attribute_table.h`, `ShapeData` → `VectorData` (`vector_data.h`, ajoute `extent[4]`). |
| 2026-12-03 | **Ajouté** `types.h`, `error.h`, `mesh.h`, `attribute_table.h`, `vector_data.h`, `source_descriptor.h`, `layer_info.h`, `layer_events.h`, `layer_manager.h`. |
| 2026-12-03 | `earcut.hpp` n'est plus exporté (`include/mapbox/` → `third_party/mapbox/`, privé). |
| 2026-12-07 | **Ajouté** `SourceType::Wmts` et `SourceDescriptor::wmts(...)` : une couche WMTS est une couche raster (`RasterData`), comme le WMS. |
