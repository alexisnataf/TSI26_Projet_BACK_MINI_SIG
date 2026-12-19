# geoback
 
geoback is the processing library of RéGIS, the 2D and 3D GIS made by the 17 students of the TSI master's degree (Université Gustave Eiffel and Géodata Paris, 2026-2027). It reads geographic data with GDAL (Shapefile, GeoPackage, GeoJSON, GeoTIFF, CityGML, and WMS, WMTS and WFS streams), prepares it for the OpenGL display, and runs the processing tools. It is written in C++17 and has no user interface.
 
To install and use RéGIS, see the front-end repository: https://github.com/alexisnataf/TSI26_Projet_FRONT_MINI_SIG
 
## Build the library
 
On Ubuntu 24.04:
 
```bash
sudo apt update && sudo apt install build-essential cmake git libgdal-dev
git clone https://github.com/alexisnataf/TSI26_Projet_BACK_MINI_SIG.git
cd TSI26_Projet_BACK_MINI_SIG
cmake -S . -B build
cmake --build build
```
 
You should see `Built target geoback` among the messages, and get the file `build/libgeoback.a`.
 
On macOS, install the dependencies with `brew install cmake gdal`, then use the same `cmake` commands.
 
With Docker, `docker build -t geoback .` builds the library and its tests in Ubuntu 24.04 (this is what the CI runs on every pull request).
 
## Run the tests
 
```bash
ctest --test-dir build --output-on-failure
```
 
All 14 tests should pass. 
 
## Use the library in a project
 
RéGIS gets the library with CMake (FetchContent). In the `CMakeLists.txt` of your project:
 
```cmake
set(CMAKE_CXX_STANDARD 17)
 
include(FetchContent)
FetchContent_Declare(geoback
    GIT_REPOSITORY https://github.com/alexisnataf/TSI26_Projet_BACK_MINI_SIG.git
    GIT_TAG main)
FetchContent_MakeAvailable(geoback)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE geoback)
```
 
The available functions are in the `include/geoback/` folder. Everything goes through the `geoback::LayerManager` class:
 
```cpp
#include "geoback/layer_manager.h"
 
geoback::LayerManager layers;
geoback::LayerId id = layers.importLayer("my_layer.shp");
const geoback::VectorData& data = layers.getVectorData(id);
```
 
Errors are thrown as exceptions (`geoback::Error`). The API is described in `docs/CONTRAT_API.md` (in French).

## Developer documentation (generated with Doxygen)
 
The developer documentation is generated from the source code with Doxygen.
 
**Prerequisites**: Doxygen and Graphviz
- Ubuntu: `sudo apt install doxygen graphviz`
- macOS: `brew install doxygen graphviz`
- Windows: run Doxygen in WSL (the Doxyfile uses `sed` to read the `//` comments)
 
1. In the terminal, at the root of the repository, type `doxygen Doxyfile`
2. Then open the documentation in a browser:
   - macOS: in the terminal, type `open doxygen/html/index.html`
   - Ubuntu: in the terminal, type `xdg-open doxygen/html/index.html`
   - Windows (WSL): in the WSL terminal, type `explorer.exe .`, then double-click on `doxygen/html/index.html`
