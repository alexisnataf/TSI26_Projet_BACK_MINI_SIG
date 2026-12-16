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
    geoback_internal_test(test_citygml_loader)
    geoback_internal_test(test_citygml_intersection)
    geoback_internal_test(test_vecteur_rectangle_emprise)
    geoback_internal_test(testGeoTiff)
    geoback_internal_test(test_shapefile)  # manuel : ./test_shapefile fichier.shp [sortie.shp]
    geoback_internal_test(test_extrusion)
    geoback_internal_test(test_radius_selection)
    geoback_internal_test (test_intersection)
    geoback_internal_test (test_rasterAspect)
    geoback_internal_test(test_zone_tampon)  # manuel : ./test_zone_tampon entree.shp sortie.shp
    #geoback_internal_test(test_vecteur_centroides)
    #geoback_internal_test(test_vecteur_multiple_to_unique)
    geoback_internal_test(test_wmts_source)  # manuel : demande un serveur, voir tests/mock/mock_wmts_server.py
    geoback_internal_test(test_terrain_mesh)  # synthetic DEM, no network
    geoback_internal_test(test_terrain_layer)  # MNT via le LayerManager (data/flood.tif)
    add_test(NAME test_terrain_mesh COMMAND test_terrain_mesh)
    add_test(NAME test_terrain_layer COMMAND test_terrain_layer)
    add_test(NAME test_vector_loader COMMAND test_vector_loader)
    add_test(NAME test_layer_manager COMMAND test_layer_manager)
    add_test(NAME test_vector_exporter COMMAND test_vector_exporter)
    add_test(NAME test_citygml_loader COMMAND test_citygml_loader)
    add_test(NAME test_citygml_intersection COMMAND test_citygml_intersection)
    add_test(NAME test_vecteur_rectangle_emprise COMMAND test_vecteur_rectangle_emprise)
    add_test(NAME test_extrusion COMMAND test_extrusion)
    add_test(NAME test_radius_selection COMMAND test_radius_selection)
    add_test(NAME test_intersection COMMAND test_intersection)
    add_test(NAME test_rasterAspect COMMAND test_rasterAspect)

    # Comme le frontend : uniquement la cible geoback, donc ni src/ ni les en-têtes GDAL.
    add_executable(test_public_headers tests/test_public_headers.cpp)
    target_link_libraries(test_public_headers PRIVATE geoback)
    target_compile_options(test_public_headers PRIVATE ${GEOBACK_WARNINGS})
    add_test(NAME test_public_headers COMMAND test_public_headers)

    # Visionneuse 3D CityGML (manuelle) : compilée seulement si GLFW et OpenGL sont
    # installés, pour que le build sans affichage ne casse pas.
    find_package(OpenGL QUIET)
    find_package(glfw3 3.3 QUIET)
    if(OpenGL_FOUND AND glfw3_FOUND)
        add_executable(citygml_viewer examples/citygml_viewer.cpp)
        target_link_libraries(citygml_viewer PRIVATE geoback glfw OpenGL::GL)
        target_compile_options(citygml_viewer PRIVATE ${GEOBACK_WARNINGS})
    else()
        message(STATUS "citygml_viewer non compilé : GLFW ou OpenGL introuvable")
    endif()

    add_executable(test_version tests/test_version.cpp)
    target_link_libraries(test_version PRIVATE geoback)
    add_test(NAME test_version COMMAND test_version)
endif()
