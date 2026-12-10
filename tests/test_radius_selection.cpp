#include "test_utils.h"

#include "geoback/layer_manager.h"

#include <fstream>
#include <limits>

using namespace geoback;
using namespace testutils;

int main() {
    TempDir dir;
    TestFiles files(dir);
    LayerManager manager;
    const LayerId points = manager.importLayer(files.points);
    const LayerId polygons = manager.importLayer(files.polygons);

    const std::vector<std::size_t> firstRow{0};
    const std::vector<std::size_t> secondRow{1};
    CHECK(manager.selectWithinRadius(points, 0, 100.0).empty());
    CHECK(manager.selectWithinRadius(points, 0, 150.0) == secondRow);
    CHECK(manager.selectWithinRadius(points, 1, 150.0) == firstRow);
    // Deux polygones dont les coins les plus proches sont à environ 141 m.
    CHECK(manager.selectWithinRadius(polygons, 0, 140.0).empty());
    CHECK(manager.selectWithinRadius(polygons, 0, 142.0) == secondRow);

    const std::string geographic = dir.file("points.geojson");
    std::ofstream(geographic) << R"({
        "type":"FeatureCollection","features":[
        {"type":"Feature","geometry":{"type":"Point","coordinates":[2.35,48.86]}},
        {"type":"Feature","geometry":{"type":"Point","coordinates":[2.351,48.86]}},
        {"type":"Feature","geometry":{"type":"Point","coordinates":[2.35,48.86]}}]
    })";
    const LayerId wgs84 = manager.importLayer(geographic);
    const std::vector<std::size_t> coincident{2};
    const std::vector<std::size_t> neighbours{1, 2};
    CHECK(manager.selectWithinRadius(wgs84, 0, 0.0) == coincident);
    CHECK(manager.selectWithinRadius(wgs84, 0, 60.0) == coincident);
    CHECK(manager.selectWithinRadius(wgs84, 0, 85.0) == neighbours);
    CHECK(manager.listLayers().size() == 3);

    CHECK_THROWS(manager.selectWithinRadius(points, 2, 150.0), Error);
    CHECK_THROWS(manager.selectWithinRadius(points, 0, -1.0), Error);
    CHECK_THROWS(manager.selectWithinRadius(points, 0,
                 std::numeric_limits<double>::quiet_NaN()), Error);
    CHECK_THROWS(manager.selectWithinRadius(InvalidLayerId, 0, 150.0), LayerNotFound);
    std::filesystem::remove(geographic);
    CHECK_THROWS(manager.selectWithinRadius(wgs84, 0, 10.0), SourceError);

    return summary();
}
