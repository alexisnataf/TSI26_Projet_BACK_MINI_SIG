#include "sources/wmts_source.h"

#include "common/gdal_utils.h"
#include "geoback/error.h"

#include <gdal_utils.h>   // GDALWarp (outil de GDAL, différent de common/gdal_utils.h)
#include <cpl_string.h>
#include <ogr_spatialref.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace geoback {

namespace {

constexpr int kMaxSide = 2048;  // plus grand côté de l'image (pixels) : ~16 Mo en RGBA

// "WMTS:<url>,layer=<id>" : syntaxe native du driver WMTS de GDAL.
GDALDatasetUniquePtr openWmts(const std::string& url, const std::string& layer) {
    ensureGdalRegistered();
    CPLErrorReset();
    // Un serveur qui ne répond pas ne doit pas bloquer l'application indéfiniment.
    CPLSetThreadLocalConfigOption("GDAL_HTTP_TIMEOUT", "30");
    std::string connection = "WMTS:" + url;
    if (!layer.empty()) connection += ",layer=" + layer;
    return GDALDatasetUniquePtr(
        GDALDataset::Open(connection.c_str(), GDAL_OF_RASTER | GDAL_OF_READONLY));
}

}  // namespace

std::vector<WmtsLayerEntry> listWmtsLayers(const std::string& url) {
    if (url.empty()) throw SourceError("URL du service WMTS vide");

    GDALDatasetUniquePtr server = openWmts(url, "");
    if (!server) {
        throw SourceError("Serveur WMTS inaccessible : " + url + " (" +
                          lastGdalError("connexion impossible") + ")");
    }

    // Sans couche précisée, GDAL expose chaque couche comme un « sous-jeu de données ».
    std::vector<WmtsLayerEntry> layers;
    CSLConstList subdatasets = server->GetMetadata("SUBDATASETS");
    for (int i = 1;; ++i) {
        const std::string key = "SUBDATASET_" + std::to_string(i);
        const char* name = CSLFetchNameValue(subdatasets, (key + "_NAME").c_str());
        if (!name) break;
        const char* title = CSLFetchNameValue(subdatasets, (key + "_DESC").c_str());

        // name = WMTS:url,layer=XXX,tilematrixset=YYY,... : on garde XXX
        std::string id;
        CPLStringList tokens(CSLTokenizeString2(name, ",", 0));
        for (int k = 0; k < tokens.Count(); ++k) {
            if (std::string(tokens[k]).rfind("layer=", 0) == 0) id = tokens[k] + 6;
        }
        if (id.empty()) continue;
        // Une couche apparaît une fois par TileMatrixSet : on ne la garde qu'une fois.
        const bool known = std::any_of(layers.begin(), layers.end(),
                                       [&](const WmtsLayerEntry& l) { return l.id == id; });
        if (!known) layers.push_back({id, title ? title : id});
    }

    // Serveur à une seule couche : pas de sous-jeu de données, GDAL ouvre directement.
    if (layers.empty() && server->GetRasterCount() > 0) {
        layers.push_back({"", "(couche unique du serveur)"});
    }
    if (layers.empty()) throw SourceError("Aucune couche WMTS dans le GetCapabilities : " + url);
    return layers;
}

RasterData loadWmts(const SourceDescriptor& source) {
    const double minX = source.bbox[0], minY = source.bbox[1];
    const double maxX = source.bbox[2], maxY = source.bbox[3];
    if (source.location.empty()) throw SourceError("URL du service WMTS vide");
    if (!(maxX > minX) || !(maxY > minY)) {
        throw SourceError("Emprise WMTS invalide (min >= max)");
    }

    // 1. Connexion au serveur
    GDALDatasetUniquePtr server = openWmts(source.location, source.layerName);
    if (!server) {
        throw SourceError("Serveur WMTS inaccessible : " + source.location + " (" +
                          lastGdalError("connexion impossible") + ")");
    }
    if (server->GetRasterCount() == 0) {
        // Plusieurs couches et aucune choisie : GDAL n'expose alors que des sous-jeux de données.
        throw SourceError("Plusieurs couches sur ce serveur WMTS : préciser layerName");
    }

    // 2. Taille de l'image : plus grand côté = kMaxSide, même proportions que l'emprise
    const double width = maxX - minX, height = maxY - minY;
    const int outW = width >= height ? kMaxSide
                                     : std::max(1, static_cast<int>(std::lround(kMaxSide * width / height)));
    const int outH = width >= height ? std::max(1, static_cast<int>(std::lround(kMaxSide * height / width)))
                                     : kMaxSide;

    // 3. Reprojection en Lambert-93 sur l'emprise exacte (comme gdalwarp), en mémoire.
    //    -dstalpha : ce qui est hors de la couche reste transparent.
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
    if (!options) throw SourceError("Options de reprojection WMTS invalides");

    CPLErrorReset();
    GDALDatasetH input = GDALDataset::ToHandle(server.get());
    GDALDatasetH output = GDALWarp("", nullptr, 1, &input, options, nullptr);
    GDALWarpAppOptionsFree(options);
    GDALDatasetUniquePtr warped(GDALDataset::FromHandle(output));
    if (!warped) {
        throw SourceError("Téléchargement WMTS impossible : " + source.location + " (" +
                          lastGdalError("erreur inconnue") + ")");
    }

    // 4. Lecture dans un tampon RGBA entrelacé (alpha opaque si la source n'en a pas)
    RasterData image;
    image.width = outW;
    image.height = outH;
    image.pixels.assign(static_cast<std::size_t>(outW) * outH * 4, 255);
    const int bands = std::min(warped->GetRasterCount(), 4);
    int bandMap[4] = {1, 2, 3, 4};
    const CPLErr status = warped->RasterIO(
        GF_Read, 0, 0, outW, outH, image.pixels.data(), outW, outH, GDT_Byte, bands, bandMap,
        /*pixelSpace*/ 4, /*lineSpace*/ static_cast<GSpacing>(4) * outW, /*bandSpace*/ 1, nullptr);
    if (status != CE_None) {
        throw SourceError("Lecture des tuiles WMTS impossible (" +
                          lastGdalError("erreur inconnue") + ")");
    }

    image.extent[0] = minX; image.extent[1] = minY;
    image.extent[2] = maxX; image.extent[3] = maxY;
    OGRSpatialReference lambert93;
    lambert93.importFromEPSG(2154);
    char* wkt = nullptr;
    lambert93.exportToWkt(&wkt);
    if (wkt) { image.crsWkt = wkt; CPLFree(wkt); }
    return image;
}

}  // namespace geoback
