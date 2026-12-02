# geoback

Bibliothèque C++17 de traitement des données géographiques (backend du mini-SIG).

**Loader de shapefile** : lit un fichier `.shp` et renvoie la géométrie sous forme
de tableaux prêts pour OpenGL, avec la table attributaire.

## Prérequis

- CMake ≥ 3.21, compilateur C++17
- GDAL : `sudo apt install libgdal-dev`
- `git` et un accès Internet à la première configuration (téléchargement de `earcut`)

## Intégration dans le projet front

```cmake
add_subdirectory(external/geoback)          # sous-module Git
target_link_libraries(app PRIVATE geoback)
```

```cpp
#include "geoback/loader_shapefile.h"
```

Le front n'a pas besoin d'inclure GDAL.

## Utilisation

```cpp
geoback::ShapefileLoader loader;

try {
    geoback::ShapeData layer = loader.load("/chemin/vers/fichier.shp");
    // ... voir ci-dessous
} catch (const std::exception& e) {
    // fichier introuvable, illisible ou vide
}
```

- À appeler **une fois**, quand l'utilisateur sélectionne le fichier (pas à chaque image).
- Le chargement est **bloquant** (quelques secondes sur un gros fichier).
- Un même `loader` peut charger plusieurs fichiers à la suite.
- Garder les fichiers `.shx`, `.dbf`, `.prj` (et `.cpg` pour les accents) à côté du `.shp`.

## Ce que renvoie `ShapeData`

| Champ | Contenu | Usage OpenGL |
|---|---|---|
| `polygons` | polygones triangulés | `GL_TRIANGLES` |
| `lines` | segments | `GL_LINES` |
| `points` | points | `GL_POINTS` |
| `table` | table attributaire | affichage, couleurs |
| `halfWidth`, `halfHeight` | demi-dimensions de la couche | cadrage de la caméra |
| `origin[3]` | coordonnée réelle du centre | voir « Coordonnées » |
| `crsWkt` | système de référence (vide si pas de `.prj`) | information |

### `Mesh` (points, lines, polygons)

| Champ | Contenu |
|---|---|
| `vertices` | `x, y, z, x, y, z...` (`float`) → VBO |
| `indices` | indices de sommets (`uint32`) → EBO |
| `featureIds` | un par sommet : numéro de ligne dans `table.rows` |

Un `Mesh` peut être vide (par exemple `points` pour une couche de polygones).
Les indices sont en `uint32` : utiliser `GL_UNSIGNED_INT` dans `glDrawElements`.

### `AttributeTable`

- `fields` : noms des colonnes
- `rows[i][j]` : valeur **en texte** de la colonne `fields[j]` pour l'objet `i`

Retrouver l'objet d'un sommet :

```cpp
auto id = layer.polygons.featureIds[vertexIndex];
const auto& row = layer.table.rows[id];   // row[j] ↔ table.fields[j]
```

## Coordonnées

Les sommets sont **recentrés autour de (0, 0)** pour garder la précision des `float`.
Coordonnée réelle = sommet + `origin`.

- Une seule couche : ne rien faire, la caméra est centrée sur (0, 0).
- Plusieurs couches (même CRS) : décaler chaque couche de `origin_couche - origin_reference`.
- La caméra se règle avec `halfWidth` et `halfHeight`.

## Exemple d'affichage

```cpp
// à la sélection du fichier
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

- Seule la **première couche** du fichier est lue.
- Les valeurs de la table sont en **texte** (pas de types numériques).
- Les types de géométrie hors point, ligne et polygone sont ignorés.
- Pas de reprojection : les coordonnées restent dans le CRS du fichier.

## Tests

```bash
cmake -S . -B build && cmake --build build
./build/test_shapefile fichier.shp
```