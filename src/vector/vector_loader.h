#pragma once

#include "geoback/vector_data.h"

#include <cstdint>
#include <string>

// Déclarations anticipées : ce header privé n'impose pas GDAL à ses utilisateurs.
class OGRGeometry;
class OGRLayer;
class OGRLineString;
class OGRPolygon;

namespace geoback {

// Lit une couche vectorielle et produit des maillages prêts pour OpenGL
// (sommets recentrés, polygones triangulés par earcut) + la table attributaire.
// Un même chargeur peut servir plusieurs fois : il repart de zéro à chaque appel.
class VectorLoader {
public:
    // Ouvre le fichier et lit la couche `layerName` (vide = la première).
    // SourceError si le fichier est introuvable, illisible ou vide.
    VectorData load(const std::string& path, const std::string& layerName = "");

    // Lit une couche déjà ouverte (permettra de lire d'autres sources que les fichiers).
    // `sourceName` n'est utilisé que dans les messages d'erreur.
    VectorData load(OGRLayer& layer, const std::string& sourceName);

private:
    void addGeometry(const OGRGeometry* geom);
    void addLine(const OGRLineString* line);
    void addPolygon(const OGRPolygon* polygon);
    std::uint32_t addVertex(Mesh& mesh, double x, double y, double z);

    VectorData data_;  // résultat en cours de construction
};

}  // namespace geoback
