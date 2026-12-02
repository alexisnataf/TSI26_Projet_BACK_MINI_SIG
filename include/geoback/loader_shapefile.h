#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Déclarations anticipées : le front n'a pas besoin d'inclure GDAL
class OGRGeometry;
class OGRLineString;
class OGRPolygon;

namespace geoback {

// Données prêtes pour OpenGL (VBO + EBO)
struct Mesh {
    std::vector<float> vertices;            // x, y, z, x, y, z...
    std::vector<std::uint32_t> indices;
    std::vector<std::uint32_t> featureIds;  // un par sommet = ligne de la table
};

// Table attributaire de la couche
struct AttributeTable {
    std::vector<std::string> fields;             // noms des colonnes
    std::vector<std::vector<std::string>> rows;  // une ligne par objet
};

// Résultat complet du chargement d'une couche
struct ShapeData {
    Mesh points;    // à dessiner en GL_POINTS
    Mesh lines;     // à dessiner en GL_LINES
    Mesh polygons;  // à dessiner en GL_TRIANGLES
    AttributeTable table;

    double origin[3] = {0.0, 0.0, 0.0};  // coordonnée réelle = sommet + origin
    float halfWidth = 0.0f;              // pour cadrer la caméra
    float halfHeight = 0.0f;
    std::string crsWkt;                  // vide si pas de .prj
};

class ShapefileLoader {
public:
    // Charge le fichier .shp ; lance std::runtime_error en cas d'échec
    ShapeData load(const std::string& path);

private:
    void addGeometry(const OGRGeometry* geom);
    void addLine(const OGRLineString* line);
    void addPolygon(const OGRPolygon* polygon);
    std::uint32_t addVertex(Mesh& mesh, double x, double y, double z);

    ShapeData data_;  // résultat en cours de construction
};

}  // namespace geoback