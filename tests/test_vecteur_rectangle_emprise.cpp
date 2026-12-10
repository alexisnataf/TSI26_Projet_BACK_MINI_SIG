#include "test_utils.h"

#include "geoback/layer_manager.h"

#include <ogrsf_frmts.h>

using namespace geoback;
using namespace testutils;

int main() {
    TempDir dir;
    TestFiles files(dir);
    LayerManager manager;

    const LayerId source = manager.importLayer(files.polygons);
    const LayerInfo sourceInfo = manager.getLayerInfo(source);
    const std::string outputPath = dir.file("rectangle_emprise.shp");

    const LayerId result = manager.rectangle(source, outputPath);
    const LayerInfo resultInfo = manager.getLayerInfo(result);
    CHECK(result != source);
    CHECK(manager.listLayers().size() == 2);
    CHECK(resultInfo.kind == LayerKind::Vector);
    CHECK(resultInfo.geometryType == GeometryType::Polygon);
    CHECK(resultInfo.featureCount == 1);
    for (int i = 0; i < 4; ++i) {
        CHECK(near(resultInfo.extent[i], sourceInfo.extent[i]));
    }

    GDALAllRegister();
    GDALDatasetUniquePtr output(
        static_cast<GDALDataset*>(GDALOpenEx(outputPath.c_str(), GDAL_OF_VECTOR,
                                             nullptr, nullptr, nullptr)));
    CHECK(output != nullptr);
    if (output) {
        OGRLayer* layer = output->GetLayer(0);
        CHECK(layer != nullptr);
        if (layer) {
            CHECK(layer->GetFeatureCount() == 1);
            OGRFeatureDefn* definition = layer->GetLayerDefn();
            CHECK(definition->GetFieldCount() <= 1);
            if (definition->GetFieldCount() == 1) {
                CHECK(definition->GetFieldDefn(0)->GetNameRef() == std::string("FID"));
            }
            CHECK(definition->GetFieldIndex("nom") == -1);
            CHECK(definition->GetFieldIndex("surface") == -1);

            layer->ResetReading();
            OGRFeatureUniquePtr feature(layer->GetNextFeature());
            const OGRGeometry* geometry =
                feature ? feature->GetGeometryRef() : nullptr;
            CHECK(geometry != nullptr);
            if (geometry) {
                CHECK(wkbFlatten(geometry->getGeometryType()) == wkbPolygon);
                OGREnvelope extent;
                geometry->getEnvelope(&extent);
                CHECK(near(extent.MinX, sourceInfo.extent[0]));
                CHECK(near(extent.MinY, sourceInfo.extent[1]));
                CHECK(near(extent.MaxX, sourceInfo.extent[2]));
                CHECK(near(extent.MaxY, sourceInfo.extent[3]));
            }
        }
    }

    const LayerId raster =
        manager.importLayer(SourceDescriptor::GeoTiffFile(dataPath("flood.tif")));
    const std::size_t layerCountBeforeRasterError = manager.listLayers().size();
    const std::string rasterOutput = dir.file("rectangle_raster.shp");
    CHECK_THROWS(manager.rectangle(raster, rasterOutput), Error);
    CHECK(manager.listLayers().size() == layerCountBeforeRasterError);
    CHECK(!std::filesystem::exists(rasterOutput));

    return summary();
}