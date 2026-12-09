#include "sources/wms_source.h"

#include "common/gdal_utils.h"
#include "geoback/error.h"

#include <cpl_conv.h>
#include <gdal_priv.h>
#include <ogr_spatialref.h>

#include <cstddef>
#include <string>

namespace geoback {

RasterData loadWms(const SourceDescriptor& source) {
    if (source.imageWidth <= 0 || source.imageHeight <= 0) {
        throw SourceError("Taille d'image WMS invalide");
    }
    ensureGdalRegistered();
    CPLErrorReset();

    // Requête GetMap sur l'emprise demandée, directement en Lambert-93
    // (en WMS 1.3.0, EPSG:2154 s'écrit X puis Y : testé sur la Géoplateforme)
    const std::string request = "WMS:" + source.location +
        "?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetMap" +
        "&LAYERS=" + source.layerName +
        "&CRS=EPSG:2154" +
        "&BBOX=" + std::to_string(source.bbox[0]) + "," + std::to_string(source.bbox[1]) + "," +
                   std::to_string(source.bbox[2]) + "," + std::to_string(source.bbox[3]);

    GDALDatasetUniquePtr dataset(
        GDALDataset::Open(request.c_str(), GDAL_OF_RASTER | GDAL_OF_READONLY));
    if (!dataset) {
        throw SourceError("Couche WMS inaccessible : " + source.layerName + " (" +
                          lastGdalError("serveur ou couche introuvable") + ")");
    }

    const int bandCount = dataset->GetRasterCount();
    if (bandCount == 0) {
        throw SourceError("Image WMS vide : " + source.layerName);
    }

    RasterData data;
    data.width = source.imageWidth;
    data.height = source.imageHeight;
    //data.pixels.assign(static_cast<std::size_t>(data.width) * data.height * 4, 255);  // alpha = 255
    for (int i = 0; i < 4; ++i) data.extent[i] = source.bbox[i];

    // Système de référence de l'image
    if (const OGRSpatialReference* srs = dataset->GetSpatialRef()) {
        char* wkt = nullptr;
        if (srs->exportToWkt(&wkt) == OGRERR_NONE && wkt) data.crsWkt = wkt;
        CPLFree(wkt);
    }

    // Lecture des bandes (R, G, B, éventuellement A), redimensionnées à la taille demandée.
    // Une image en niveaux de gris (1 bande) est recopiée dans R, G et B.
    GDALRasterBand *poBand;
    for (int band=1;band<data.layer_count+1;band++){
        data.pixels.push_back({});
        data.pixels[band-1].assign(static_cast<std::size_t>(data.width) * data.height ,255);
        poBand = dataset->GetRasterBand(band);
        //GDALDataType datatype = poBand->GetRasterDataType();
        const CPLErr err = poBand->RasterIO(
            GF_Read,
            0, 0,
            data.width, data.height,
            data.pixels[band-1].data(),
            data.width, data.height,
            GDT_Float32,
            0, 0);
    if (err != CE_None) {
            throw SourceError("Lecture de l'image WMS impossible : " + source.layerName + " (" +
                              lastGdalError("erreur de téléchargement") + ")");
        }
    }
    
    data.layer_count=dataset->GetRasterCount();


    double geotransform[6];
    dataset->GetGeoTransform(geotransform); //Récupération des coordonnées du raster

    data.x_upper_left=geotransform[0];
    data.y_upper_left=geotransform[3];
    data.we_resolution=geotransform[1];
    data.ns_resolution=geotransform[5];
    data.row_rotation=geotransform[2];
    data.column_rotation=geotransform[4];

    
    // for (int channel = 0; channel < 4; ++channel) {
    //     int band = channel + 1;
    //     if (bandCount == 1 && channel < 3) band = 1;  // gris -> R, G, B
    //     if (band > bandCount) continue;               // pas d'alpha : reste à 255

    //     const CPLErr err = dataset->GetRasterBand(band)->RasterIO(
    //         GF_Read, 0, 0, dataset->GetRasterXSize(), dataset->GetRasterYSize(),
    //         data.pixels.data() + channel, data.width, data.height,
    //         GDT_Byte, 0, 0);
    //     if (err != CE_None) {
    //         throw SourceError("Lecture de l'image WMS impossible : " + source.layerName + " (" +
    //                           lastGdalError("erreur de téléchargement") + ")");
    //     }
    // }
    return data;
}

}  // namespace geoback
