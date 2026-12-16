# Couches CityGML (bâtiments 3D)

Un fichier CityGML s'importe comme un shapefile, **sans base de données** :

```cpp
geoback::LayerManager manager;
geoback::LayerId id = manager.importLayer("quartier.gml");
const geoback::VectorData& city = manager.getVectorData(id);
// city.polygons : triangles 3D (toits ET murs), à dessiner en GL_TRIANGLES
```

`importLayer` reconnaît le CityGML à son contenu (espace de noms
`http://www.opengis.net/citygml/...` au début du fichier), pas à l'extension.
Le résultat est un `VectorData` ordinaire : le code d'affichage des couches
vectorielles sert tel quel (voir `vector.md`). `geometryType` vaut `Polygon`.

## Ce que le chargeur produit

| Élément | Règle |
|---|---|
| Objet (une ligne de la table) | chaque membre du `CityModel` : `Building`, `Road`, `Relief`... |
| `BuildingPart`, `boundedBy` (toits, murs, sols) | fusionnés dans leur bâtiment : un clic sélectionne le bâtiment entier |
| Plusieurs LOD dans un objet | seul le plus détaillé est gardé (pas de LOD1 superposé au LOD2) |
| Faces | triangulées **dans leur propre plan** : les murs verticaux ont des triangles |
| Trous (fenêtres) | respectés |
| `xlink:href` | ignorés : la surface est lue là où elle est définie |
| Colonnes | `gml_id`, `type` (ex. `Building`), `lod`, puis les attributs simples (`measuredHeight`, `name`, `function`...) et génériques (`gen:stringAttribute`...) |
| Attribut répété | valeurs jointes par ` ; ` |
| `crsWkt` | d'après le premier `srsName` ; une URN composée (`EPSG::2154` + altitude) donne Lambert-93 |
| Coordonnées | recentrées comme les autres couches (`origin`) ; Z conservé, non recentré |

## Pourquoi pas le pilote GDAL

- Pilote **GML** : il ne voit pas les surfaces de `boundedBy` (bâtiment sans
  géométrie, « Couche vide ») et lit un `gml:Solid` en PolyhedralSurface.
- Pilote **GMLAS** : il lit tout, mais télécharge les schémas XSD de l'OGC.
  Sans réseau et sans cache, l'ouverture échoue : risqué pour une démonstration.

Le chargeur lit donc le XML avec l'analyseur de GDAL (`CPLParseXMLFile`) et ne
confie à GDAL que la conversion de chaque surface (`OGR_G_CreateFromGMLTree`).

## Limites

- Tout le fichier est chargé en mémoire : prévu pour un quartier, pas une ville.
- CityGML 1.0 et 2.0 testés sur des fichiers écrits à la main ; **CityGML 3.0
  et les vrais fichiers (IGN, villes) ne sont pas encore testés.**
- Pas d'apparence (textures, couleurs) ni de géométrie implicite (mobilier urbain).
- Pas de reprojection : les coordonnées sont celles du fichier.
- `exportLayer` refuse une couche CityGML (`ExportError`).

## Intersection avec un shapefile

L'intersection est accessible depuis l'API publique de `LayerManager`. Elle retient
les bâtiments dont l'empreinte 2D rencontre un polygone du shapefile, écrit les
géométries 3D complètes retenues dans un nouveau fichier GML et renvoie le maillage
3D correspondant :

```cpp
const geoback::LayerId buildings = manager.importLayer("quartier.gml");
const geoback::LayerId mask = manager.importLayer("emprise.shp");
const geoback::CityBuildingMesh selected =
    manager.intersectCityGmlWithShapefile(buildings, mask, "selection.gml");
```

Le fichier de sortie ne doit pas déjà exister. Les sources doivent être locales,
les masques polygonaux et les systèmes de coordonnées identiques. Les bâtiments sans
triangle horizontal permettant de reconstruire leur emprise au sol sont ignorés ; un
avertissement indiquant leur identifiant est écrit sur la sortie d'erreur. Les autres
bâtiments continuent d'être traités normalement.

## Visionneuse de test

`examples/citygml_viewer.cpp` (compilée si GLFW et OpenGL sont installés) n'utilise
que l'API publique, comme le frontend :

```bash
./build/citygml_viewer quartier.gml            # fenêtre 3D + table attributaire en console
./build/citygml_viewer --capture vue.ppm --clic 480 420 quartier.gml   # image, clic simulé
```

| Action | Effet |
|---|---|
| glisser gauche / droit (ou Maj + gauche) / molette | tourner / déplacer / zoom |
| clic | sélectionne le bâtiment (en jaune) et affiche ses attributs, triangles, surface et Z |
| T / I / H | table attributaire / infos des couches / aide |
| N / P | objet suivant / précédent |
| W / R / ÉCHAP / Q | arêtes des triangles / recadrer / désélectionner / quitter |
| O | ouvre une couche : son chemin est demandé dans le terminal (fenêtre figée pendant la saisie) |

La sélection colorie chaque objet avec son numéro dans un rendu caché, puis lit le
pixel sous la souris (`glReadPixels`) : c'est une méthode simple que le frontend peut reprendre.

## Tests

`tests/test_citygml_loader.cpp`, données `data/citygml_lod1.gml` et
`data/citygml_lod2.gml` (petits fichiers texte écrits à la main).
