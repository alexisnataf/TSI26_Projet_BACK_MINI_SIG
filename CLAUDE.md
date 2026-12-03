# Règles du backend `geoback`

Bibliothèque C++17 d'un mini-SIG 2D/3D (Projet Géomatique TSI 2026/2027).
Le frontend (application desktop C++/OpenGL, pas de web) la récupère avec CMake
`FetchContent` et n'appelle que `geoback::LayerManager`.

Échéances : rapport (en anglais) le 15/12/2026 ; dernier commit et soutenance le 17/12/2026.
Un parcours complet qui marche vaut mieux qu'une architecture parfaite inachevée.

## Conventions
- C++17, CMake ≥ 3.21, aucun avertissement avec `-Wall -Wextra`.
- Headers `.h`, sources `.cpp`, namespace `geoback` partout.
- `include/geoback/` = headers PUBLICS (contrat avec le front). Headers privés dans `src/`
  à côté de leur `.cpp`, inclus par `"vector/vector_loader.h"`.
- Aucun type GDAL, OpenGL ou Qt dans un header public. GDAL seulement dans les `.cpp`
  (et les headers privés). `LayerManager` cache son implémentation (`unique_ptr<Impl>`).
- Erreurs : exceptions dérivées de `geoback::Error`, jamais de code de retour.
- Aucun mot de passe ni chemin personnel dans le code ou Git : variables d'environnement.
- Commentaires en français, courts, qui expliquent le pourquoi.
- Données de test : petits CSV en WKT dans `data/`, convertis à l'exécution des tests
  (`GDALVectorTranslate`). Aucun binaire dans Git.
- `third_party/mapbox/earcut.hpp` est copié (pas de réseau au build) ; garder sa licence.
- CMake : `include/` PUBLIC ; `src/`, `third_party/`, GDAL PRIVATE ; tests sous
  `if(PROJECT_IS_TOP_LEVEL)`.

## Méthode
- Ne pas modifier le code des camarades sans l'accord d'Adnan : adaptateurs fins à côté,
  ou proposer la modification. Vérifier l'auteur avec `git blame`.
- Tout changement d'un header public est noté dans `docs/CONTRAT_API.md` et signalé.
- Ne jamais dire qu'un code marche sans l'avoir exécuté ; indiquer clairement ce qui
  n'est pas testé (PostGIS, WFS, WMS demandent une base ou le réseau).
- Décision non couverte : proposer des options et demander.
- Git : une branche par tâche, commits en français, ne pas pousser sans demande.
- Fin de phase : fichiers modifiés, résultat build/tests, ce qui n'est pas testé, questions.

## Compiler et tester
```bash
cmake -S . -B build && cmake --build build -j && ctest --test-dir build --output-on-failure
```

## Périmètre actuel (décision d'équipe du 03/12/2026)
Shapefiles uniquement. Contrat public limité à : `importLayer`, `removeLayer`, `listLayers`,
`getLayerInfo`, `getVectorData`, `setListener`, `exportLayer` (ajouté après validation). Phases 2 (PostGIS), 3 (flux, raster) et
4 (traitements, sauf l'export) suspendues : n'ajouter aucune signature ni valeur d'énumération publique
non validée par l'équipe (elle serait gelée dans un tag). Ne pas toucher à la branche
GeoTIFF de Nino. Voir `docs/ARCHITECTURE.md`.
