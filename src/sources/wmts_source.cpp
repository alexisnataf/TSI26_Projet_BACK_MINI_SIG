#include "sources/wmts_source.h"

#include "common/gdal_utils.h"
#include "geoback/error.h"

#include <gdal_utils.h>   // GDALWarp (GDAL's own tool, not common/gdal_utils.h)
#include <cpl_string.h>
#include <ogr_spatialref.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace geoback {

namespace {

// "WMTS:<url>,layer=<id>": native connection syntax of GDAL's WMTS driver.
GDALDatasetUniquePtr openWmts(const std::string& url, const std::string& layer) {
    ensureGdalRegistered();
    CPLErrorReset();
    // An unresponsive server must not block the application forever.
    CPLSetThreadLocalConfigOption("GDAL_HTTP_TIMEOUT", "30");
    std::string connection = "WMTS:" + url;
    if (!layer.empty()) connection += ",layer=" + layer;
    return GDALDatasetUniquePtr(
        GDALDataset::Open(connection.c_str(), GDAL_OF_RASTER | GDAL_OF_READONLY));
}

}  // namespace

std::vector<WmtsLayerEntry> listWmtsLayers(const std::string& url) {
    if (url.empty()) throw SourceError("Empty WMTS service URL");

    GDALDatasetUniquePtr server = openWmts(url, "");
    if (!server) {
        throw SourceError("WMTS server unreachable: " + url + " (" +
                          lastGdalError("connection failed") + ")");
    }

    // With no layer chosen, GDAL exposes each layer as a "subdataset".
    std::vector<WmtsLayerEntry> layers;
    CSLConstList subdatasets = server->GetMetadata("SUBDATASETS");
    for (int i = 1;; ++i) {
        const std::string key = "SUBDATASET_" + std::to_string(i);
        const char* name = CSLFetchNameValue(subdatasets, (key + "_NAME").c_str());
        if (!name) break;
        const char* title = CSLFetchNameValue(subdatasets, (key + "_DESC").c_str());

        // name = WMTS:url,layer=XXX,tilematrixset=YYY,... : we keep XXX
        std::string id;
        CPLStringList tokens(CSLTokenizeString2(name, ",", 0));
        for (int k = 0; k < tokens.Count(); ++k) {
            if (std::string(tokens[k]).rfind("layer=", 0) == 0) id = tokens[k] + 6;
        }
        if (id.empty()) continue;
        // A layer shows up once per TileMatrixSet: keep it only once.
        const bool known = std::any_of(layers.begin(), layers.end(),
                                       [&](const WmtsLayerEntry& l) { return l.id == id; });
        if (!known) layers.push_back({id, title ? title : id});
    }

    // Single-layer server: no subdatasets, GDAL opens the layer directly.
    if (layers.empty() && server->GetRasterCount() > 0) {
        layers.push_back({"", "(the server's only layer)"});
    }
    if (layers.empty()) throw SourceError("No WMTS layer in the GetCapabilities: " + url);
    return layers;
}

RasterData loadWmts(const SourceDescriptor& source) {
    const double minX = source.bbox[0], minY = source.bbox[1];
    const double maxX = source.bbox[2], maxY = source.bbox[3];
    if (source.location.empty()) throw SourceError("Empty WMTS service URL");
    if (!(maxX > minX) || !(maxY > minY)) {
        throw SourceError("Invalid WMTS extent (min >= max)");
    }
    if (source.imageWidth <= 0 || source.imageHeight <= 0) {
        throw SourceError("Invalid WMTS image size");
    }
    const int outW = source.imageWidth;
    const int outH = source.imageHeight;

    // 1. Connect to the server
    GDALDatasetUniquePtr server = openWmts(source.location, source.layerName);
    if (!server) {
        throw SourceError("WMTS server unreachable: " + source.location + " (" +
                          lastGdalError("connection failed") + ")");
    }
    if (server->GetRasterCount() == 0) {
        // Several layers and none chosen: GDAL then only exposes subdatasets.
        throw SourceError("Several layers on this WMTS server: set layerName");
    }

    // 2. Reproject to Lambert-93 over the exact extent (like gdalwarp), in memory.
    //    -dstalpha: whatever lies outside the layer stays transparent.
    CPLStringList args;
    args.AddString("-of");     args.AddString("MEM");
    args.AddString("-t_srs");  args.AddString("EPSG:2154");
    args.AddString("-te");
    args.AddString(std::to_string(minX).c_str());
    args.AddString(std::to_string(minY).c_str());
    args.AddString(std::to_string(maxX).c_str());
    args.AddString(std::to_string(maxY).c_str());
    args.AddString("-ts");
    args.AddString(std::to_string(outW).c_str());
    args.AddString(std::to_string(outH).c_str());
    args.AddString("-r");      args.AddString("bilinear");
    args.AddString("-dstalpha");

    GDALWarpAppOptions* options = GDALWarpAppOptionsNew(args.List(), nullptr);
    if (!options) throw SourceError("Invalid WMTS reprojection options");

    CPLErrorReset();
    GDALDatasetH input = GDALDataset::ToHandle(server.get());
    GDALDatasetH output = GDALWarp("", nullptr, 1, &input, options, nullptr);
    GDALWarpAppOptionsFree(options);
    GDALDatasetUniquePtr warped(GDALDataset::FromHandle(output));
    if (!warped) {
        throw SourceError("WMTS download failed: " + source.location + " (" +
                          lastGdalError("unknown error") + ")");
    }

    // 3. Read into an interleaved RGBA buffer (opaque alpha if the source has none)
    RasterData image;
    image.width = outW;
    image.height = outH;
    //image.pixels.assign(static_cast<std::size_t>(outW) * outH * 4, 255);


    GDALRasterBand *poBand;
    image.layer_count=warped->GetRasterCount();
    for (int band=1;band<image.layer_count+1;band++){
        image.pixels.push_back({});
        image.pixels[band-1].assign(static_cast<std::size_t>(image.width) * image.height ,255);
        poBand = warped->GetRasterBand(band);
        //GDALDataType datatype = poBand->GetRasterDataType();
        const CPLErr err = poBand->RasterIO(
            GF_Read,
            0, 0,
            image.width, image.height,
            image.pixels[band-1].data(),
            image.width, image.height,
            GDT_Float32,
            0, 0);
        if (err != CE_None) {
        throw SourceError("Could not read the WMTS tiles (" +
                          lastGdalError("unknown error") + ")");
    }
}
    


    double geotransform[6];
    warped->GetGeoTransform(geotransform); //Récupération des coordonnées du raster

    image.x_upper_left=geotransform[0];
    image.y_upper_left=geotransform[3];
    image.we_resolution=geotransform[1];
    image.ns_resolution=geotransform[5];
    image.row_rotation=geotransform[2];
    image.column_rotation=geotransform[4];

    // const int bands = std::min(warped->GetRasterCount(), 4);
    // int bandMap[4] = {1, 2, 3, 4};
    // const CPLErr status = warped->RasterIO(
    //     GF_Read, 0, 0, outW, outH, image.pixels.data(), outW, outH, GDT_Byte, bands, bandMap,
    //     /*pixelSpace*/ 4, /*lineSpace*/ static_cast<GSpacing>(4) * outW, /*bandSpace*/ 1, nullptr);
    // if (status != CE_None) {
    //     throw SourceError("Could not read the WMTS tiles (" +
    //                       lastGdalError("unknown error") + ")");
    // }

    for (int i = 0; i < 4; ++i) image.extent[i] = source.bbox[i];
    OGRSpatialReference lambert93;
    lambert93.importFromEPSG(2154);
    char* wkt = nullptr;
    lambert93.exportToWkt(&wkt);
    if (wkt) { image.crsWkt = wkt; CPLFree(wkt); }
    

return image;
} 
} // namespace geoback
