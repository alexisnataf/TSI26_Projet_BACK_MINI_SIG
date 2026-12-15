#include "geoback/rasterAspect.h"
#include "geoback/error.h"

#include <gdal_priv.h>
#include <gdal_utils.h>

#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;
namespace geoback {

namespace {

constexpr const char* kExtensions[] = { ".tif", ".tiff" };

GDALDatasetUniquePtr openRasterDataset(const std::string& path) {
    GDALDatasetUniquePtr ds(GDALDataset::FromHandle(GDALOpen(path.c_str(), GA_ReadOnly)));
    if (!ds) throw Error("Raster introuvable ou illisible : " + path);
    if (ds->GetRasterCount() < 1)
        throw Error("Aucune bande raster dans : " + path);
    return ds;
}

std::string lastGdalError(const std::string& prefix) {
    const char* msg = CPLGetLastErrorMsg();
    std::string result = prefix;
    if (msg && msg[0] != '\0')
        result += " : " + std::string(msg);
    return result;
}


}  // namespace

void RasterAspect::compute(const SourceDescriptor& input, const std::string& outPath) {
    GDALAllRegister();
    // --- Validation de la sortie ---
    GDALDatasetUniquePtr hSrc = openRasterDataset(input.location);

    try {
        CPLStringList argv;
        // Calcul de la pente a partir de données raster DEM (altimétriques)
        GDALDEMProcessingOptions* psOpts = GDALDEMProcessingOptionsNew(argv.List(), nullptr);

        CPLErrorReset();
        GDALDatasetUniquePtr hDst(
            GDALDataset::FromHandle(GDALDEMProcessing(
                outPath.c_str(), hSrc.get(), "aspect",
                nullptr, psOpts, nullptr)));

        GDALDEMProcessingOptionsFree(psOpts);
        if (!hDst){
            throw Error("Échec du calcul d'aspect : " + lastGdalError("erreur GDAL"));
        }

        if (hDst->FlushCache() != CE_None)
            throw Error("Écriture impossible : " + outPath);
    } catch (...) {
        std::error_code ignored;
        fs::remove(outPath, ignored);
        throw;
    }
}

}  // namespace geoback   