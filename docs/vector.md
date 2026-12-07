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

## Type de géométrie : `LayerInfo::geometryType`

`listLayers()` et `getLayerInfo(id)` donnent la sorte de géométrie de chaque couche,
par exemple pour choisir une icône dans la liste des couches :

| Valeur | Signification | Maillage rempli |
|---|---|---|
| `GeometryType::Point` | points (ou multipoints) | `layer.points` |
| `GeometryType::Line` | lignes (ou multilignes) | `layer.lines` |
| `GeometryType::Polygon` | polygones (ou multipolygones) | `layer.polygons` |
| `GeometryType::Mixed` | plusieurs sortes dans la même couche | plusieurs |
| `GeometryType::None` | couche raster, ou aucune géométrie dessinable | aucun |

```cpp
for (const geoback::LayerInfo& info : manager.listLayers()) {
    switch (info.geometryType) {
    case geoback::GeometryType::Point:   icone = "points";    break;
    case geoback::GeometryType::Line:    icone = "lignes";    break;
    case geoback::GeometryType::Polygon: icone = "polygones"; break;
    default:                             icone = "autre";     break;  // Mixed, None, futures valeurs
    }
}
```

Le type est **déduit des maillages chargés**, pas de l'en-tête du fichier. Il correspond
donc toujours à ce qu'il y a à dessiner. L'en-tête d'un shapefile ne distingue pas
ligne et multiligne, et un WFS annonce souvent un type inconnu.

Un shapefile ne contient qu'une sorte de géométrie : `Mixed` n'arrive qu'avec d'autres
sources (collection de géométries, CSV, GeoJSON...). **Pour dessiner, inutile de tester
le type** : dessiner chaque maillage non vide suffit dans tous les cas (voir
« Exemple d'affichage »).

## Ce que contient `VectorData`

`const VectorData& layer = manager.getVectorData(id);`

| Champ | Contenu | Usage OpenGL |
|---|---|---|
| `layer.polygons` | polygones découpés en triangles | `GL_TRIANGLES` |
| `layer.lines` | lignes découpées en segments | `GL_LINES` |
| `layer.points` | points | `GL_POINTS` |
| `layer.table` | table attributaire | affichage, couleurs, sélection |
| `layer.origin[3]` | coordonnée réelle du centre de la couche | voir « Coordonnées » |
| `layer.halfWidth`, `layer.halfHeight` | demi-dimensions de l'emprise | cadrage de la caméra |
| `layer.extent[4]` | minX, minY, maxX, maxY réels | zoom sur la couche |
| `layer.crsWkt` | système de référence (vide si pas de `.prj`) | information |

`polygons`, `lines` et `points` sont trois `Mesh` construits de la même façon.

## Comprendre un `Mesh` : `vertices`, `indices`, `featureIds`

| Champ | Contenu | Va dans |
|---|---|---|
| `vertices` | les **sommets**, 3 `float` chacun : `x, y, z, x, y, z...` | VBO |
| `indices` | quels sommets relier, et dans quel ordre (`uint32`) | EBO |
| `featureIds` | **un par sommet** : numéro de l'objet (ligne de `table.rows`) | attribut de sommet (optionnel) |

Règles valables pour les trois maillages :

- Nombre de sommets = `vertices.size() / 3`.
- Le sommet numéro `i` est `vertices[3*i]`, `vertices[3*i + 1]`, `vertices[3*i + 2]`
  (x, y, z), **recentré** : coordonnée réelle = sommet + `origin`.
- Chaque valeur de `indices` est un numéro de sommet (toujours `< vertices.size() / 3`).
- `featureIds[i]` est l'objet du sommet `i` : `table.rows[featureIds[i]]` donne ses
  attributs. Tous les sommets d'une même primitive appartiennent au même objet.
- Un maillage vide (`mesh.empty()`) n'a rien à dessiner : ne pas créer de buffer.

Les exemples ci-dessous sont les vraies valeurs produites pour les fichiers de `data/`.

### `layer.points` : 1 sommet = 1 point

`data/points.csv` : un point (« Église Saint-Merri ») et un multipoint de 2 parties
(« Arrêts de bus »). `origin = (652100.125, 6862100.375, 0)`.

```
vertices   = (-99.875, -99.625, 0)  (-0.125, -0.375, 0)  (99.875, 99.625, 0)
indices    = 0 1 2                     un indice par point
featureIds = 0 1 1                     le multipoint donne 2 sommets du même objet (ligne 1)
```

```cpp
const geoback::Mesh& m = layer.points;
for (std::size_t k = 0; k < m.indices.size(); ++k) {
    const std::uint32_t v = m.indices[k];               // numéro du sommet
    const double x = m.vertices[3 * v]     + layer.origin[0];   // coordonnée réelle
    const double y = m.vertices[3 * v + 1] + layer.origin[1];
    const auto& attributs = layer.table.rows[m.featureIds[v]];
}
// Dessin : glDrawElements(GL_POINTS, m.indices.size(), GL_UNSIGNED_INT, nullptr);
```

### `layer.lines` : 2 indices = 1 segment

`data/lines.csv` : « Rue A » (ligne de 3 points) et « Rue B » (multiligne : 2 points,
puis 3 points). `origin = (651500, 6861450, 0)`.

```
vertices   = (-500,-450,0) (0,-450,0) (0,50,0)                          Rue A : sommets 0 à 2
             (100,150,0) (200,250,0) (300,350,0) (400,450,0) (500,350,0)  Rue B : sommets 3 à 7
indices    = 0 1 | 1 2 | 3 4 | 5 6 | 6 7     5 segments (barres ajoutées pour la lecture)
featureIds = 0 0 0 1 1 1 1 1
```

- Une ligne de n points donne **n sommets et n − 1 segments**. Le sommet du milieu d'une
  ligne est partagé par deux segments (ici le sommet 1 dans `0 1 | 1 2`).
- Il n'y a **pas de segment entre les deux parties** de Rue B (pas de `4 5`) : c'est pour
  cela qu'on dessine en `GL_LINES` (segments indépendants) et non en `GL_LINE_STRIP`.

```cpp
const geoback::Mesh& m = layer.lines;
for (std::size_t k = 0; k + 1 < m.indices.size(); k += 2) {
    const std::uint32_t a = m.indices[k];       // début du segment
    const std::uint32_t b = m.indices[k + 1];   // fin du segment
    const std::uint32_t objet = m.featureIds[a];  // == m.featureIds[b]
}
// Dessin : glDrawElements(GL_LINES, m.indices.size(), GL_UNSIGNED_INT, nullptr);
```

### `layer.polygons` : 3 indices = 1 triangle

OpenGL ne dessine pas de polygone quelconque : chaque polygone est **découpé en
triangles** (earcut), trous compris. `data/polygons.csv` : « Carré troué » (un carré de
100 m avec un trou carré de 50 m) et « Deux îlots » (multipolygone : un triangle et un
carré). `origin = (650250, 6860250, 0)`.

```
vertices   = sommets 0 à 3   : contour du carré troué  (-250,-250) (-250,-150) (-150,-150) (-150,-250)
             sommets 4 à 7   : trou                    (-225,-225) (-175,-225) (-175,-175) (-225,-175)
             sommets 8 à 10  : triangle de Deux îlots
             sommets 11 à 14 : carré de Deux îlots
indices    = 0 4 7 | 5 4 0 | 1 0 7 | 5 0 3 | 2 1 7 | 6 5 3 | 2 7 6 | 6 3 2    8 triangles (carré troué)
             9 8 10                                                         1 triangle
             12 11 14 | 14 13 12                                            2 triangles
featureIds = 0 0 0 0 0 0 0 0 1 1 1 1 1 1 1
```

- Chaque anneau (contour, trous) donne ses sommets **une seule fois** : le dernier point
  d'un anneau fermé, qui répète le premier, est retiré.
- Les triangles réutilisent les sommets (le sommet 0 est dans 4 triangles) : c'est
  l'intérêt des indices.
- Le trou n'est couvert par aucun triangle : il reste vide à l'écran.
- L'ordre exact des triangles et leur sens (horaire ou non) ne sont **pas garantis** :
  ne pas activer `GL_CULL_FACE`, et ne pas compter sur l'ordre des indices.
- Seul l'intérieur est fourni : il n'y a pas de maillage « contour » pour tracer le bord
  des polygones dans cette version.

```cpp
const geoback::Mesh& m = layer.polygons;
for (std::size_t k = 0; k + 2 < m.indices.size(); k += 3) {
    const std::uint32_t a = m.indices[k], b = m.indices[k + 1], c = m.indices[k + 2];
    const std::uint32_t objet = m.featureIds[a];   // les 3 sommets ont le même objet
}
// Dessin : glDrawElements(GL_TRIANGLES, m.indices.size(), GL_UNSIGNED_INT, nullptr);
```

### Retrouver l'objet et ses attributs

`fields` = noms des colonnes ; `rows[i][j]` = valeur **en texte** de `fields[j]` pour
l'objet `i` ; valeur absente = chaîne vide.

```cpp
const std::uint32_t objet = layer.polygons.featureIds[numeroSommet];
const std::vector<std::string>& valeurs = layer.table.rows[objet];
for (std::size_t j = 0; j < layer.table.fields.size(); ++j) {
    std::cout << layer.table.fields[j] << " = " << valeurs[j] << '\n';
}
```

Pour **sélectionner un objet à la souris** : envoyer `featureIds` dans un second VBO
comme attribut entier (`glVertexAttribIPointer(1, 1, GL_UNSIGNED_INT, 0, nullptr)`),
dessiner chaque objet avec une couleur qui code son numéro dans un rendu hors écran,
puis lire le pixel sous la souris (`glReadPixels`) pour retrouver l'objet.

## Règles de construction (résumé)

- **Points** : un sommet, un indice.
- **Lignes** : n points → n sommets et n−1 segments (2 indices chacun).
- **Polygones** : triangulation earcut (contour extérieur puis trous). Le dernier point
  d'un anneau fermé est retiré ; un anneau de moins de 3 points est ignoré ; si c'est le
  contour extérieur, tout le polygone est ignoré. Les indices sont décalés du numéro du
  premier sommet du polygone.
- **Multi-géométries** et collections : chaque partie est traitée comme une géométrie
  simple, rattachée au **même** objet de la table.
- La ligne de la table est ajoutée **avant** les sommets de l'objet (`featureIds`).
- **Z** : conservé tel quel (`origin[2]` vaut 0) ; 0 si la donnée est en 2D.
- Types ignorés : courbes, TIN, surfaces polyédriques.
- Erreur (`SourceError`) : fichier introuvable, illisible, sans couche, ou sans objet.

## Coordonnées

Les sommets sont **recentrés autour de (0, 0)** pour garder la précision des `float`
(un `float` n'a que ~7 chiffres : insuffisant pour du Lambert 93, où x ≈ 650 000 et
y ≈ 6 860 000). Coordonnée réelle = sommet + `origin`.

- Une seule couche : la caméra est centrée sur (0, 0) et cadrée avec `halfWidth`,
  `halfHeight`.
- Plusieurs couches (même CRS) : décaler chaque couche de `origin_couche − origin_reference`
  dans sa matrice de modèle (calcul en `double`, puis conversion en `float`).

## Exemple d'affichage

Un VAO par maillage non vide, créé à l'événement `Added` et détruit à `Removed`.

```cpp
struct GlMesh { GLuint vao = 0, vbo = 0, ebo = 0; GLsizei count = 0; };

GlMesh upload(const geoback::Mesh& mesh) {
    GlMesh g;
    if (mesh.empty()) return g;                 // rien à dessiner : pas de buffer
    glGenVertexArrays(1, &g.vao); glGenBuffers(1, &g.vbo); glGenBuffers(1, &g.ebo);
    glBindVertexArray(g.vao);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(float),
                 mesh.vertices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.indices.size() * sizeof(std::uint32_t),
                 mesh.indices.data(), GL_STATIC_DRAW);
    g.count = static_cast<GLsizei>(mesh.indices.size());
    return g;
}

// à l'événement Added : les données sont copiées dans OpenGL
GlMesh polys  = upload(layer.polygons);
GlMesh lignes = upload(layer.lines);
GlMesh pts    = upload(layer.points);

// à chaque image : polygones d'abord, puis lignes et points par-dessus
auto draw = [](const GlMesh& g, GLenum mode) {
    if (g.count == 0) return;
    glBindVertexArray(g.vao);
    glDrawElements(mode, g.count, GL_UNSIGNED_INT, nullptr);
};
draw(polys, GL_TRIANGLES);
draw(lignes, GL_LINES);
draw(pts, GL_POINTS);
```

- Les données étant copiées à `Added`, le front ne garde pas la référence `VectorData&`
  après l'événement `Removed` (elle n'est plus valable).
- Ne pas activer `GL_CULL_FACE` : le sens des triangles n'est pas garanti.

## Export

```cpp
try {
    manager.exportLayer(id, "/chemin/vers/resultat.shp");
} catch (const geoback::ExportError& e) {
    // fichier déjà présent, dossier absent, source disparue...
}
```

- La géométrie est **relue dans le fichier d'origine** (double précision, même CRS) :
  les maillages OpenGL, recentrés en `float` et triangulés, ne permettent pas de
  reconstruire le fichier. Seuls les attributs viennent de la table de la couche.
- Format : shapefile uniquement ; `outPath` doit finir par `.shp`.
- **Jamais d'écrasement** : ni du fichier d'origine, ni d'un fichier existant (il suffit
  qu'un seul des `.shp`, `.shx`, `.dbf`, `.prj`, `.cpg` existe). Le front demande à
  l'utilisateur un autre nom, ou supprime lui-même l'ancien fichier après confirmation.
- Contrôle : mêmes colonnes et autant d'objets dans la source que de lignes dans la table,
  sinon `ExportError` (le fichier d'origine a été modifié depuis l'import).
- Écrit en UTF-8 (fichier `.cpg`). Colonnes : mêmes noms, types et largeurs que la source ;
  une colonne texte trop étroite est élargie par GDAL jusqu'à 254 octets (maximum d'un
  `.dbf`), au-delà la valeur est tronquée.
- Valeur vide → `NULL` (dans une colonne numérique, `""` deviendrait `0`).
- En cas d'échec, aucun fichier n'est laissé. L'export n'émet aucun événement.

## Limites actuelles

- Pas de reprojection : les coordonnées restent dans le CRS du fichier. Pour superposer
  plusieurs couches, elles doivent être dans le même CRS (comparer `crsWkt`).
- Valeurs de la table en texte uniquement.

## Tests

```bash
cmake -S . -B build && cmake --build build -j
ctest --test-dir build --output-on-failure      # test_vector_loader, test_vector_exporter...
./build/test_shapefile fichier.shp [sortie.shp] # test manuel (export de TOM)
```
