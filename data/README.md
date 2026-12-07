# Données de test

Petits CSV avec une colonne `WKT` (coordonnées en Lambert 93, EPSG:2154).
Aucun shapefile n'est versionné : les tests les génèrent dans un dossier
temporaire avec `GDALVectorTranslate` (l'équivalent bibliothèque d'`ogr2ogr`).

Équivalent en ligne de commande, si `gdal-bin` est installé :

```bash
ogr2ogr -f "ESRI Shapefile" -a_srs EPSG:2154 -oo KEEP_GEOM_COLUMNS=NO \
        -oo AUTODETECT_TYPE=YES -lco ENCODING=UTF-8 /tmp/polygons.shp data/polygons.csv
```

| Fichier | Contenu |
|---|---|
| `points.csv` | 1 point + 1 multipoint (2 parties), une valeur vide |
| `lines.csv` | 1 ligne de 3 points + 1 multiligne (2 + 3 points) |
| `polygons.csv` | 1 carré avec un trou + 1 multipolygone (triangle + carré) |
| `mixed.csv` | 1 point + 1 ligne dans la même couche (lu directement, sans conversion) |
| `empty.csv` | aucun objet (cas d'erreur « couche vide ») |
