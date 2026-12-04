// Test du chargeur vectoriel : comportement décrit dans docs/vector.md.
#include "test_utils.h"
#include "vector/vector_loader.h"

#include "geoback/error.h"

#include <ogr_spatialref.h>

#include <fstream>

using geoback::VectorData;
using geoback::VectorLoader;
using namespace testutils;

// Coordonnée réelle du sommet i d'un maillage.
static double realX(const VectorData& d, const geoback::Mesh& m, std::size_t i) {
    return m.vertices[i * 3] + d.origin[0];
}
static double realY(const VectorData& d, const geoback::Mesh& m, std::size_t i) {
    return m.vertices[i * 3 + 1] + d.origin[1];
}

int main() {
    TempDir dir;
    TestFiles files(dir);
    VectorLoader loader;  // un seul chargeur pour tous les fichiers (il repart de zéro)

    std::cout << "--- Points (un point + un multipoint) ---\n";
    const VectorData pts = loader.load(files.points);
    CHECK(pts.table.rows.size() == 2);
    CHECK(pts.points.vertices.size() == 3 * 3);
    CHECK(pts.points.indices.size() == 3);           // un indice par point
    CHECK(pts.points.featureIds.size() == 3);        // un par sommet
    CHECK(pts.points.featureIds[0] == 0);
    CHECK(pts.points.featureIds[1] == 1 && pts.points.featureIds[2] == 1);  // multipoint = même objet
    CHECK(pts.lines.empty() && pts.polygons.empty());
    // Recentrage : origin = centre de l'emprise, et la précision au cm est gardée
    CHECK(near(pts.origin[0], (652000.25 + 652200.0) / 2));
    CHECK(near(pts.origin[1], (6862000.75 + 6862200.0) / 2));
    CHECK(near(realX(pts, pts.points, 0), 652000.25, 0.01));
    CHECK(near(realY(pts, pts.points, 0), 6862000.75, 0.01));
    CHECK(near(pts.extent[0], 652000.25) && near(pts.extent[3], 6862200.0));
    CHECK(near(pts.halfWidth, 99.875) && near(pts.halfHeight, 99.625));
    CHECK(!pts.crsWkt.empty());
    // Table : colonnes, texte UTF-8, valeur absente = chaîne vide
    CHECK(pts.table.fields.size() == 2 && pts.table.fields[0] == "nom" && pts.table.fields[1] == "type");
    CHECK(pts.table.rows[0][0] == "Église Saint-Merri");
    CHECK(pts.table.rows[1][1].empty());

    std::cout << "--- Lignes (3 points + multiligne 2 et 3 points) ---\n";
    const VectorData lin = loader.load(files.lines);
    CHECK(lin.table.rows.size() == 2);                       // repart de zéro : pas les points d'avant
    CHECK(lin.points.empty() && lin.polygons.empty());
    CHECK(lin.lines.vertices.size() == 8 * 3);               // n points -> n sommets
    CHECK(lin.lines.indices.size() == 5 * 2);                // n-1 segments : 2 + 1 + 2
    CHECK(lin.lines.indices[0] == 0 && lin.lines.indices[1] == 1);
    CHECK(lin.lines.featureIds[2] == 0 && lin.lines.featureIds[3] == 1 && lin.lines.featureIds[7] == 1);
    bool noBridge = true;  // pas de segment entre deux parties d'une multiligne
    for (std::size_t s = 0; s < lin.lines.indices.size(); s += 2) {
        if (lin.lines.indices[s] == 4 && lin.lines.indices[s + 1] == 5) noBridge = false;
    }
    CHECK(noBridge);

    std::cout << "--- Polygones (carré troué + multipolygone) ---\n";
    const VectorData pol = loader.load(files.polygons);
    CHECK(pol.table.rows.size() == 2);
    // Carré troué : 4 + 4 sommets (dernier point retiré) ; triangle 3 ; carré 4
    CHECK(pol.polygons.vertices.size() == 15 * 3);
    // Triangles : 8 + 2h - 2 = 8 pour le carré troué, 1 + 2 pour le multipolygone
    CHECK(pol.polygons.indices.size() == 11 * 3);
    bool indicesValid = true;
    for (auto i : pol.polygons.indices) indicesValid = indicesValid && i < 15;
    CHECK(indicesValid);
    // Indices du multipolygone décalés du premier sommet de chaque polygone
    bool offsetOk = true;
    for (std::size_t t = 8 * 3; t < pol.polygons.indices.size(); ++t) {
        offsetOk = offsetOk && pol.polygons.indices[t] >= 8;
    }
    CHECK(offsetOk);
    CHECK(pol.polygons.featureIds[0] == 0 && pol.polygons.featureIds[8] == 1 &&
          pol.polygons.featureIds[14] == 1);
    // L'aire des triangles du carré troué = 100² - 50² (le trou est respecté)
    double area = 0.0;
    for (std::size_t t = 0; t < 8 * 3; t += 3) {
        const auto a = pol.polygons.indices[t], b = pol.polygons.indices[t + 1],
                   c = pol.polygons.indices[t + 2];
        const auto& v = pol.polygons.vertices;
        area += std::fabs((v[b * 3] - v[a * 3]) * (v[c * 3 + 1] - v[a * 3 + 1]) -
                          (v[c * 3] - v[a * 3]) * (v[b * 3 + 1] - v[a * 3 + 1])) / 2.0;
    }
    CHECK(near(area, 7500.0, 0.5));
    CHECK(near(pol.origin[0], 650250.0) && near(pol.origin[1], 6860250.0));

    std::cout << "--- Reprojection d'un shapefile WGS 84 ---\n";
    const auto lyonCsv = dir.file("lyon.csv");
    {
        std::ofstream out(lyonCsv);
        out << "WKT,nom\n\"POINT Z (4.8357 45.764 270)\",Lyon\n";
    }
    const auto lyonShp = dir.file("lyon.shp");
    csvToShapefile(lyonCsv, lyonShp, "POINTZ", "EPSG:4326");
    const auto lyon = loader.load(lyonShp, "lyon");
    CHECK(lyon.table.rows.size() == 1 && lyon.table.rows[0][0] == "Lyon");
    CHECK(lyon.points.indices.size() == 1);
    CHECK(near(realX(lyon, lyon.points, 0), 842666.66, 0.02));
    CHECK(near(realY(lyon, lyon.points, 0), 6519924.37, 0.02));
    CHECK(near(lyon.points.vertices[2] + lyon.origin[2], 270.0));
    CHECK(near(lyon.extent[0], lyon.origin[0]) && near(lyon.extent[3], lyon.origin[1]));
    OGRSpatialReference lyonSrs;
    CHECK(lyonSrs.SetFromUserInput(lyon.crsWkt.c_str()) == OGRERR_NONE);
    const char* code = lyonSrs.GetAuthorityCode(nullptr);
    CHECK(code && std::string(code) == "2154");

    // Sans .prj, on conserve le comportement de lecture sans SCR.
    std::filesystem::remove(dir.file("lyon.prj"));
    const auto noCrs = loader.load(lyonShp);
    CHECK(noCrs.crsWkt.empty() && near(noCrs.origin[0], 4.8357));

    std::cout << "--- Erreurs ---\n";
    CHECK_THROWS(loader.load(dir.file("absent.shp")), geoback::SourceError);
    CHECK_THROWS(loader.load(files.empty), geoback::SourceError);
    CHECK_THROWS(loader.load(dataPath("README.md")), geoback::SourceError);  // pas un fichier vecteur
    CHECK_THROWS(loader.load(files.points, "couche_absente"), geoback::SourceError);
    CHECK(loader.load(files.points, "points").table.rows.size() == 2);       // par nom de couche

    return summary();
}
