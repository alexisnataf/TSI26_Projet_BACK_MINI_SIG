#include "geoback/city_building.hpp"

#include <exception>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: city_building_reader <GDAL connection> <CityGML id>\n";
        return 1;
    }

    try {
        const auto faces = geoback::readCityBuilding(argv[1], argv[2]);
        const auto mesh = geoback::triangulateCityBuilding(faces);
        const auto& point = faces.front().exterior.front();
        std::cout << "Building: " << argv[2] << '\n'
                  << "Faces: " << faces.size() << '\n'
                  << "Triangles: " << mesh.indices.size() / 3 << '\n'
                  << "Vertices: " << mesh.vertices.size() / 3 << '\n'
                  << "First point XYZ: " << point[0] << ", " << point[1] << ", " << point[2] << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
