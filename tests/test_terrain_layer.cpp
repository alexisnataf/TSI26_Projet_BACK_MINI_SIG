// Test de LayerManager::getTerrainMesh : le MNT est une couche raster du LayerManager
// (data/flood.tif), pas besoin de réseau.
#include "test_utils.h"

#include "geoback/layer_manager.h"

using namespace geoback;
using namespace testutils;

int main() {
    TempDir dir;
    TestFiles files(dir);
    LayerManager manager;

    const LayerId dem = manager.importLayer(SourceDescriptor::GeoTiffFile(dataPath("flood.tif")));
    const LayerId polygons = manager.importLayer(files.polygons);
    const RasterData& raster = manager.getRasterData(dem);

    std::cout << "--- Maillage du MNT seul ---\n";
    const TerrainMesh mesh = manager.getTerrainMesh(dem);
    const std::size_t n = static_cast<std::size_t>(mesh.cols) * mesh.rows;
    CHECK(mesh.cols == raster.width && mesh.rows == raster.height);  // step = 1
    CHECK(mesh.positions.size() == n * 3);
    CHECK(mesh.normals.size() == n * 3);
    CHECK(mesh.uvs.size() == n * 2);
    CHECK(mesh.indices.size() == static_cast<std::size_t>(mesh.cols - 1) * (mesh.rows - 1) * 6);
    CHECK(mesh.zMin <= mesh.zMax);

    std::cout << "--- Un pixel sur deux + orthophoto ---\n";
    TerrainOptions options;
    options.step = 2;
    const TerrainMesh small = manager.getTerrainMesh(dem, dem, options);  // le raster sert d'ortho
    CHECK(small.cols == (raster.width + 1) / 2 && small.rows == (raster.height + 1) / 2);
    bool uvInside = true;
    for (float uv : small.uvs) uvInside = uvInside && uv >= 0.0f && uv <= 1.0f;
    CHECK(uvInside);

    std::cout << "--- Erreurs ---\n";
    CHECK_THROWS(manager.getTerrainMesh(999), LayerNotFound);
    CHECK_THROWS(manager.getTerrainMesh(polygons), Error);       // pas un raster
    CHECK_THROWS(manager.getTerrainMesh(dem, polygons), Error);  // ortho pas un raster
    CHECK(manager.listLayers().size() == 2);  // aucune couche créée

    std::cout << (failures == 0 ? "Tous les tests passent\n" : "Des tests échouent\n");
    return failures == 0 ? 0 : 1;
}
