cmake_minimum_required(VERSION 3.21)
project(geoback LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(GDAL REQUIRED)

# Toutes les sources de src/ (sous-dossiers compris) ; CONFIGURE_DEPENDS relance
# la recherche quand on ajoute un fichier.
file(GLOB_RECURSE GEOBACK_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_library(geoback ${GEOBACK_SOURCES})

# include/ : seul dossier visible par le frontend.
# src/ et third_party/ : internes. GDAL : privé (le frontend n'en voit pas les en-têtes,
# CMake ajoute quand même la bibliothèque à l'édition de liens, geoback étant statique).
target_include_directories(geoback
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
target_link_libraries(geoback PRIVATE GDAL::GDAL)

set(GEOBACK_WARNINGS $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra>)
target_compile_options(geoback PRIVATE ${GEOBACK_WARNINGS})

# Tests : seulement quand le backend est compilé seul, pas via FetchContent du frontend.
if(PROJECT_IS_TOP_LEVEL)
    enable_testing()

    # Test interne : accès aux headers privés, à GDAL et aux données de data/.
    function(geoback_internal_test name)
        add_executable(${name} tests/${name}.cpp)
        target_link_libraries(${name} PRIVATE geoback GDAL::GDAL)
        target_include_directories(${name} PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
            ${CMAKE_CURRENT_SOURCE_DIR}/tests)
        target_compile_definitions(${name} PRIVATE
            GEOBACK_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
        target_compile_options(${name} PRIVATE ${GEOBACK_WARNINGS})
    endfunction()

    geoback_internal_test(test_vector_loader)
    geoback_internal_test(test_layer_manager)
    geoback_internal_test(test_vector_exporter)
    geoback_internal_test(test_vecteur_rectangle_emprise)
    geoback_internal_test(test_shapefile)  # manuel : ./test_shapefile fichier.shp [sortie.shp]
    #geoback_internal_test (test_intersection)
    geoback_internal_test(test_zone_tampon)  # manuel : ./test_zone_tampon entree.shp sortie.shp
    #geoback_internal_test(test_vecteur_centroides)
    #geoback_internal_test(test_vecteur_multiple_to_unique)
    geoback_internal_test(test_wmts_source)  # manuel : demande un serveur, voir tests/mock/mock_wmts_server.py
    add_test(NAME test_vector_loader COMMAND test_vector_loader)
    add_test(NAME test_layer_manager COMMAND test_layer_manager)
    add_test(NAME test_vector_exporter COMMAND test_vector_exporter)
    add_test(NAME test_vecteur_rectangle_emprise COMMAND test_vecteur_rectangle_emprise)

    # Comme le frontend : uniquement la cible geoback, donc ni src/ ni les en-têtes GDAL.
    add_executable(test_public_headers tests/test_public_headers.cpp)
    target_link_libraries(test_public_headers PRIVATE geoback)
    target_compile_options(test_public_headers PRIVATE ${GEOBACK_WARNINGS})
    add_test(NAME test_public_headers COMMAND test_public_headers)

    add_executable(test_version tests/test_version.cpp)
    target_link_libraries(test_version PRIVATE geoback)
    add_test(NAME test_version COMMAND test_version)

    # Test manuel du lecteur GeoTIFF (chemin du fichier écrit dans le test, pas dans ctest).
    # Il inclut LoaderGeoTiff.cpp directement : on le lie donc à GDAL seul, pas à geoback.
    add_executable(test_geotiff tests/testGeoTiff.cpp src/common/gdal_utils.cpp)
    target_link_libraries(test_geotiff PRIVATE GDAL::GDAL)
    target_include_directories(test_geotiff PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
endif()
