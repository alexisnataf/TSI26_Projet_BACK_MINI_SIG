cmake_minimum_required(VERSION 3.21)
project(geoback LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(GDAL REQUIRED)

file(GLOB_RECURSE BACK_SRC CONFIGURE_DEPENDS src/*.cpp include/*.h include/*.hpp)
add_library(geoback ${BACK_SRC}
            include/geoback/LoaderGeoTiff.h
    include/geoback/transfo.cpp
    include/geoback/loader_shapefile.h
    src/loader_shapefile.cpp
    src/export_shapefile.cpp
    src/export_shapefile.h
)
target_include_directories(geoback PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include/)
target_link_libraries(geoback PUBLIC GDAL::GDAL)


add_executable(test_geotiff tests/testGeoTiff.cpp)
target_link_libraries(test_geotiff PRIVATE geoback)
target_include_directories(test_geotiff PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include/)
target_include_directories(test_geotiff PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/)


add_executable(test_version tests/test_version.cpp)
target_link_libraries(test_version PRIVATE geoback)

add_executable(test_shapefile tests/test_shapefile.cpp)
target_link_libraries(test_shapefile PRIVATE geoback)
