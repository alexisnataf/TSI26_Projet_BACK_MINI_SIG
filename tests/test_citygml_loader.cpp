// Test du chargeur CityGML (sans base de données) : voir docs/citygml.md.
#include "citygml/citygml_loader.h"
#include "common/planar_triangulation.h"
#include "test_utils.h"

#include "geoback/error.h"
#include "geoback/layer_manager.h"

#include <algorithm>
#include <fstream>

using geoback::VectorData;
using namespace testutils;

// Aire totale des triangles de chaque objet (en m², coordonnées recentrées).
static std::vector<double> areaByFeature(const VectorData& d) {
    std::vector<double> areas(d.table.rows.size(), 0.0);
    const auto& m = d.polygons;
    for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
        const float* a = &m.vertices[m.indices[t] * 3];
        const float* b = &m.vertices[m.indices[t + 1] * 3];
        const float* c = &m.vertices[m.indices[t + 2] * 3];
        const double u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const double v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        const double n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2],
                             u[0] * v[1] - u[1] * v[0]};
        areas[m.featureIds[m.indices[t]]] += std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) / 2;
    }
    return areas;
}

// Aucun triangle ne relie deux objets différents.
static bool trianglesStayInFeature(const VectorData& d) {
    const auto& m = d.polygons;
    for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
        const auto f = m.featureIds[m.indices[t]];
        if (m.featureIds[m.indices[t + 1]] != f || m.featureIds[m.indices[t + 2]] != f) return false;
    }
    return true;
}

static std::string cell(const VectorData& d, std::size_t row, const std::string& field) {
    const auto it = std::find(d.table.fields.begin(), d.table.fields.end(), field);
    if (it == d.table.fields.end()) return "<absente>";
    return d.table.rows[row][static_cast<std::size_t>(it - d.table.fields.begin())];
}

static std::string writeFile(const TempDir& dir, const std::string& name, const std::string& text) {
    const std::string path = dir.file(name);
    std::ofstream(path) << text;
    return path;
}

int main() {
    TempDir dir;

    std::cout << "--- Triangulation dans le plan de la face ---\n";
    // Mur vertical 10 x 12 : projeté sur XY il n'aurait aucun triangle
    CHECK(geoback::triangulatePlanar({{{0, 0, 0}, {10, 0, 0}, {10, 0, 12}, {0, 0, 12}}}).size() == 6);
    CHECK(geoback::triangulatePlanar({{{0, 0, 0}, {1, 1, 1}, {2, 2, 2}}}).empty());  // dégénérée
    CHECK(geoback::triangulatePlanar({}).empty());

    std::cout << "--- Détection ---\n";
    CHECK(geoback::isCityGmlFile(dataPath("citygml_lod2.gml")));
    CHECK(!geoback::isCityGmlFile(dataPath("polygons.csv")));
    CHECK(!geoback::isCityGmlFile(dataPath("absent.gml")));

    std::cout << "--- LOD2 : boundedBy, BuildingPart, trou dans un mur ---\n";
    const VectorData lod2 = geoback::loadCityGml(dataPath("citygml_lod2.gml"));
    CHECK(lod2.table.rows.size() == 2);  // un objet par bâtiment, parties fusionnées
    CHECK(cell(lod2, 0, "gml_id") == "B1" && cell(lod2, 1, "gml_id") == "B2");
    CHECK(cell(lod2, 0, "type") == "Building");
    CHECK(cell(lod2, 0, "lod") == "2" && cell(lod2, 1, "lod") == "2");
    CHECK(cell(lod2, 0, "name") == "Mairie");
    CHECK(cell(lod2, 0, "usage") == "public");  // attribut générique
    CHECK(cell(lod2, 0, "measuredHeight") == "12" && cell(lod2, 1, "measuredHeight") == "15");
    CHECK(cell(lod2, 1, "name").empty());       // colonne présente, valeur absente
    // B1 : toit + 2 murs + sol = 4 faces (le LOD1 est écarté, les xlink ne doublent rien)
    // B2 : toit incliné (2) + mur percé d'une fenêtre (8)
    CHECK(lod2.polygons.indices.size() == (8 + 10) * 3);
    CHECK(lod2.points.empty() && lod2.lines.empty());
    CHECK(lod2.polygons.featureIds.size() * 3 == lod2.polygons.vertices.size());
    CHECK(trianglesStayInFeature(lod2));
    const auto areas = areaByFeature(lod2);
    CHECK(near(areas[0], 100 + 120 + 120 + 100, 1e-2));             // murs compris
    CHECK(near(areas[1], 10 * std::sqrt(125.0) + (100 - 4), 1e-2));  // fenêtre retirée
    // Emprise, origine et Z gardé
    CHECK(near(lod2.extent[0], 652100) && near(lod2.extent[1], 6862000));
    CHECK(near(lod2.extent[2], 652210) && near(lod2.extent[3], 6862010));
    CHECK(near(lod2.origin[0], 652155) && near(lod2.origin[1], 6862005));
    CHECK(near(lod2.halfWidth, 55) && near(lod2.halfHeight, 5));
    const float maxZ = [&] {
        float z = 0;
        for (std::size_t i = 2; i < lod2.polygons.vertices.size(); i += 3) z = std::max(z, lod2.polygons.vertices[i]);
        return z;
    }();
    CHECK(near(maxZ, 15));
    // URN composée (Lambert-93 + altitude) : on retrouve au moins Lambert-93
    CHECK(lod2.crsWkt.find("2154") != std::string::npos);

    std::cout << "--- LOD1 : Solid en gml:pos, objet non bâtiment ---\n";
    const VectorData lod1 = geoback::loadCityGml(dataPath("citygml_lod1.gml"));
    CHECK(lod1.table.rows.size() == 2);
    CHECK(cell(lod1, 0, "lod") == "1" && cell(lod1, 1, "type") == "Road");
    CHECK(lod1.polygons.indices.size() == (12 + 2) * 3);  // boîte 6 faces + route
    const auto areas1 = areaByFeature(lod1);
    CHECK(near(areas1[0], 2 * 100 + 4 * 50) && near(areas1[1], 40));
    CHECK(trianglesStayInFeature(lod1));
    CHECK(lod1.crsWkt.find("2154") != std::string::npos);

    std::cout << "--- Erreurs ---\n";
    CHECK_THROWS(geoback::loadCityGml(dataPath("absent.gml")), geoback::SourceError);
    const std::string ns = "xmlns=\"http://www.opengis.net/citygml/2.0\"";
    CHECK_THROWS(geoback::loadCityGml(writeFile(dir, "casse.gml", "<CityModel " + ns + "><oups>")),
                 geoback::SourceError);
    CHECK_THROWS(geoback::loadCityGml(writeFile(dir, "vide.gml", "<CityModel " + ns + "/>")),
                 geoback::SourceError);
    CHECK_THROWS(geoback::loadCityGml(writeFile(dir, "sans_surface.gml",
                                                "<CityModel " + ns + "><cityObjectMember>"
                                                "<Building id=\"X\"/></cityObjectMember></CityModel>")),
                 geoback::SourceError);

    std::cout << "--- Par le LayerManager (ce que voit le frontend) ---\n";
    geoback::LayerManager manager;
    const geoback::LayerId id = manager.importLayer(dataPath("citygml_lod2.gml"));
    const geoback::LayerInfo info = manager.getLayerInfo(id);
    CHECK(info.kind == geoback::LayerKind::Vector);
    CHECK(info.geometryType == geoback::GeometryType::Polygon);
    CHECK(info.featureCount == 2);
    CHECK(info.name == "citygml_lod2");
    CHECK(manager.getVectorData(id).polygons.indices.size() == lod2.polygons.indices.size());
    CHECK_THROWS(manager.exportLayer(id, dir.file("sortie.shp")), geoback::ExportError);
    CHECK(!std::filesystem::exists(dir.file("sortie.shp")));

    std::cout << (failures == 0 ? "\nTous les tests passent\n" : "\nDES TESTS ÉCHOUENT\n");
    return failures == 0 ? 0 : 1;
}
