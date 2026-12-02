#include "geoback/loader_shapefile.h"
#include <exception>
#include <iostream>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage : test_shapefile fichier.shp\n";
        return 1;
    }

    try {
        geoback::ShapefileLoader loader;
        const auto data = loader.load(argv[1]);

        std::cout << "Points    : " << data.points.indices.size() << '\n'
                  << "Segments  : " << data.lines.indices.size() / 2 << '\n'
                  << "Triangles : " << data.polygons.indices.size() / 3 << '\n'
                  << "Objets    : " << data.table.rows.size() << "\n\n";

        // en-têtes puis 5 premières lignes de la table
        for (const auto& field : data.table.fields) std::cout << field << " | ";
        std::cout << '\n';

        for (std::size_t i = 0; i < data.table.rows.size() && i < 5; ++i) {
            for (const auto& value : data.table.rows[i]) std::cout << value << " | ";
            std::cout << '\n';
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}