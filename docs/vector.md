# Couches vectorielles

Le frontend importe un fichier avec `LayerManager::importLayer`, puis lit les données
avec `getVectorData(id)`. Le chargement est fait par `src/vector/vector_loader` (privé).

## Utilisation

```cpp
#include "geoback/layer_manager.h"

geoback::LayerManager manager;
manager.setListener([&](const geoback::LayerEvent& e) {
    if (e.type == geoback::LayerEventType::Added)   { /* créer les buffers */ }
    if (e.type == geoback::LayerEventType::Removed) { /* les libérer */ }
});

try {
    geoback::LayerId id = manager.importLayer("/chemin/vers/fichier.shp");
    const geoback::VectorData& layer = manager.getVectorData(id);
} catch (const geoback::Error& e) {
    // fichier introuvable, illisible ou vide
}
```

- À appeler **une fois**, quand l'utilisateur choisit le fichier (pas à chaque image).
- Le chargement est **bloquant** (quelques secondes sur un gros fichier).
- Garder `.shx`, `.dbf`, `.prj` (et `.cpg` pour les accents) à côté du `.shp`.
- Tout format vectoriel lu par GDAL fonctionne (GeoPackage, GeoJSON...) ;
  `SourceDescriptor::layerName` choisit la couche, sinon la première est lue.

## `VectorData`

| Champ | Contenu | Usage OpenGL |
|---|---|---|
| `polygons` | polygones triangulés | `GL_TRIANGLES` |
| `lines` | segments | `GL_LINES` |
| `points` | points | `GL_POINTS` |
| `table` | table attributaire | affichage, couleurs |
| `origin[3]` | coordonnée réelle du centre | voir « Coordonnées » |
| `halfWidth`, `halfHeight` | demi-dimensions de l'emprise | cadrage de la caméra |
| `extent[4]` | minX, minY, maxX, maxY réels | zoom sur la couche |
| `crsWkt` | système de référence (vide si pas de `.prj`) | information |

### `Mesh`

| Champ | Contenu |
|---|---|
| `vertices` | `x, y, z, x, y, z...` (`float`) → VBO |
| `indices` | indices de sommets (`uint32`) → EBO, `GL_UNSIGNED_INT` |
| `featureIds` | un par sommet : numéro de ligne dans `table.rows` |

Un `Mesh` peut être vide (`points` pour une couche de polygones) : `mesh.empty()`.

### `AttributeTable`

`fields` = noms des colonnes ; `rows[i][j]` = valeur **en texte** de `fields[j]` pour
l'objet `i` ; valeur absente = chaîne vide.

```cpp
auto row = layer.polygons.featureIds[vertexIndex];
const auto& values = layer.table.rows[row];   // values[j] ↔ table.fields[j]
```

## Règles de construction

- **Points** : un sommet, un indice.
- **Lignes** : n points → n sommets et n−1 segments (2 indices chacun).
- **Polygones** : triangulation earcut (contour extérieur puis trous). Le dernier point
  d'un anneau fermé est retiré ; un anneau de moins de 3 points est ignoré ; si c'est le
  contour extérieur, tout le polygone est ignoré. Les indices sont décalés du numéro du
  premier sommet du polygone.
- **Multi-géométries** et collections : chaque partie est traitée comme une géométrie
  simple, rattachée au **même** objet de la table.
- La ligne de la table est ajoutée **avant** les sommets de l'objet (`featureIds`).
- Types ignorés : courbes, TIN, surfaces polyédriques.
- Erreur (`SourceError`) : fichier introuvable, illisible, sans couche, ou sans objet.

## Coordonnées

Les sommets sont **recentrés autour de (0, 0)** pour garder la précision des `float`
(un `float` n'a que ~7 chiffres : insuffisant pour du Lambert 93).
Coordonnée réelle = sommet + `origin`.

- Une seule couche : la caméra est centrée sur (0, 0).
- Plusieurs couches (même CRS) : décaler chaque couche de `origin_couche - origin_reference`.

## Exemple d'affichage

```cpp
// à l'événement Added
glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); glGenBuffers(1, &ebo);
glBindVertexArray(vao);
glBindBuffer(GL_ARRAY_BUFFER, vbo);
glBufferData(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(float),
             mesh.vertices.data(), GL_STATIC_DRAW);
glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.indices.size() * sizeof(std::uint32_t),
             mesh.indices.data(), GL_STATIC_DRAW);
glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
glEnableVertexAttribArray(0);

// à chaque image
glBindVertexArray(vao);
glDrawElements(GL_TRIANGLES, (GLsizei)mesh.indices.size(), GL_UNSIGNED_INT, nullptr);
```

Ne pas activer `GL_CULL_FACE` : le sens des triangles n'est pas garanti.

## Limites actuelles

- Pas de reprojection : les coordonnées restent dans le CRS du fichier. Pour superposer
  plusieurs couches, elles doivent être dans le même CRS (comparer `crsWkt`).
- Valeurs de la table en texte uniquement.

## Tests

```bash
cmake -S . -B build && cmake --build build -j
ctest --test-dir build --output-on-failure      # test_vector_loader, test_layer_manager...
./build/test_shapefile fichier.shp [sortie.shp] # test manuel (export de TOM)
```
