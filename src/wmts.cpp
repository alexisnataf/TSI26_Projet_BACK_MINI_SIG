#include "geoback/wmts.hpp"

#include <gdal_priv.h>
#include <gdal_utils.h>
#include <cpl_string.h>

#include <algorithm>
#include <cmath>
#include <mutex>

namespace geoback {
namespace {

using namespace wmts;

void ensureGdalInit() {
    static std::once_flag f;
    std::call_once(f, [] { GDALAllRegister(); });
}

// "WMTS:<url>,layer=..,tilematrixset=.." : syntaxe native du driver GDAL.
std::string buildConnectionString(const Config& c) {
    std::string s = "WMTS:" + c.url;
    if (!c.layer.empty())         s += ",layer=" + c.layer;
    if (!c.tileMatrixSet.empty()) s += ",tilematrixset=" + c.tileMatrixSet;
    if (!c.style.empty())         s += ",style=" + c.style;
    if (!c.format.empty())        s += ",format=" + c.format;
    return s;
}

std::string lastGdalError(const std::string& fallback) {
    const char* m = CPLGetLastErrorMsg();
    return (m && *m) ? std::string(m) : fallback;
}

bool validRequest(const BBox& b, int w, int h, std::string& err) {
    if (w <= 0 || h <= 0)                 { err = "Taille de sortie invalide";   return false; }
    if (!(b.maxX > b.minX) || !(b.maxY > b.minY)) { err = "Emprise invalide (min >= max)"; return false; }
    return true;
}

} // namespace

// ---------------------------------------------------------------------------
WmtsClient::WmtsClient()  { ensureGdalInit(); }
WmtsClient::~WmtsClient() { close(); }

// ---------------------------------------------------------------------------
std::vector<LayerInfo> WmtsClient::listLayers(const std::string& url, std::string* error) {
    ensureGdalInit();
    std::vector<LayerInfo> out;

    // Sans layer précisé, GDAL expose chaque couche comme un "sous-dataset".
    GDALDataset* ds = static_cast<GDALDataset*>(
        GDALOpenEx(("WMTS:" + url).c_str(), GDAL_OF_RASTER | GDAL_OF_READONLY,
                   nullptr, nullptr, nullptr));
    if (!ds) {
        if (error) *error = lastGdalError("Impossible d'ouvrir le service WMTS");
        return out;
    }

    CSLConstList subs = ds->GetMetadata("SUBDATASETS");
    for (int i = 1;; ++i) {
        const std::string key = "SUBDATASET_" + std::to_string(i);
        const char* name = CSLFetchNameValue(subs, (key + "_NAME").c_str());
        if (!name) break;
        const char* desc = CSLFetchNameValue(subs, (key + "_DESC").c_str());

        // name = WMTS:url,layer=XXX,tilematrixset=YYY,...
        std::string id;
        char** tok = CSLTokenizeString2(name, ",", 0);
        for (int k = 0; tok && tok[k]; ++k)
            if (std::string(tok[k]).rfind("layer=", 0) == 0) id = tok[k] + 6;
        CSLDestroy(tok);

        if (id.empty()) continue;
        // Une couche peut apparaître 1x par TileMatrixSet : on dédoublonne.
        if (std::any_of(out.begin(), out.end(), [&](const LayerInfo& l){ return l.id == id; })) continue;
        out.push_back({id, desc ? desc : id});
    }

    // Cas serveur à une seule couche : pas de sous-datasets, GDAL ouvre directement.
    if (out.empty() && ds->GetRasterCount() > 0)
        out.push_back({"", "(couche unique par défaut)"});

    GDALClose(ds);
    if (out.empty() && error) *error = "Aucune couche trouvée dans le GetCapabilities";
    return out;
}

// ---------------------------------------------------------------------------
bool WmtsClient::open(const Config& cfg) {
    close();
    error_.clear();
    if (cfg.url.empty()) { error_ = "URL vide"; return false; }

    CPLSetThreadLocalConfigOption("GDAL_HTTP_TIMEOUT", std::to_string(cfg.timeoutSec).c_str());

    CPLErrorReset();
    ds_ = GDALOpenEx(buildConnectionString(cfg).c_str(),
                     GDAL_OF_RASTER | GDAL_OF_READONLY, nullptr, nullptr, nullptr);
    if (!ds_) {
        error_ = lastGdalError("Ouverture du flux WMTS impossible");
        return false;
    }
    // Si l'utilisateur n'a pas choisi de couche et qu'il y en a plusieurs : pas de raster.
    if (static_cast<GDALDataset*>(ds_)->GetRasterCount() == 0) {
        close();
        error_ = "Plusieurs couches disponibles : précisez Config::layer (cf. listLayers)";
        return false;
    }
    return true;
}

bool WmtsClient::isOpen() const { return ds_ != nullptr; }

void WmtsClient::close() {
    if (ds_) { GDALClose(static_cast<GDALDataset*>(ds_)); ds_ = nullptr; }
}

// ---------------------------------------------------------------------------
DatasetInfo WmtsClient::info() const {
    DatasetInfo i;
    if (!ds_) return i;
    auto* ds = static_cast<GDALDataset*>(ds_);
    i.width  = ds->GetRasterXSize();
    i.height = ds->GetRasterYSize();
    i.bands  = ds->GetRasterCount();
    if (const char* wkt = ds->GetProjectionRef()) i.crsWkt = wkt;
    double gt[6];
    if (ds->GetGeoTransform(gt) == CE_None) {
        i.extent.minX = gt[0];
        i.extent.maxY = gt[3];
        i.extent.maxX = gt[0] + gt[1] * i.width;
        i.extent.minY = gt[3] + gt[5] * i.height;   // gt[5] < 0
    }
    i.overviewCount = ds->GetRasterBand(1)->GetOverviewCount();
    return i;
}

// ---------------------------------------------------------------------------
Image WmtsClient::readRegion(const BBox& bbox, int outW, int outH) {
    Image img;
    error_.clear();
    if (!ds_)                                  { error_ = "Flux non ouvert"; return img; }
    if (!validRequest(bbox, outW, outH, error_)) return img;

    auto* ds = static_cast<GDALDataset*>(ds_);
    double gt[6];
    if (ds->GetGeoTransform(gt) != CE_None)    { error_ = "Pas de géotransformation"; return img; }

    // coordonnées géographiques -> fenêtre en pixels du raster source
    const double x0 = (bbox.minX - gt[0]) / gt[1];
    const double x1 = (bbox.maxX - gt[0]) / gt[1];
    const double y0 = (bbox.maxY - gt[3]) / gt[5];
    const double y1 = (bbox.minY - gt[3]) / gt[5];

    const int bands = ds->GetRasterCount();
    img.width = outW; img.height = outH; img.bands = bands;
    img.pixels.assign(static_cast<size_t>(outW) * outH * bands, 0);   // 0 = transparent (RGBA) / noir (RGB)

    // La zone demandée peut dépasser l'emprise du raster (vue plus large que la couche) :
    // on la rogne, et la partie hors couche reste à 0 dans l'image de sortie.
    const double W = ds->GetRasterXSize(), H = ds->GetRasterYSize();
    const double cx0 = std::max(x0, 0.0), cx1 = std::min(x1, W);
    const double cy0 = std::max(y0, 0.0), cy1 = std::min(y1, H);
    if (cx1 <= cx0 || cy1 <= cy0) return img;                          // entièrement hors couche

    // position de la partie rognée dans l'image de sortie
    const double sx = outW / (x1 - x0), sy = outH / (y1 - y0);
    const int ox0 = std::clamp(static_cast<int>(std::lround((cx0 - x0) * sx)), 0, outW);
    const int ox1 = std::clamp(static_cast<int>(std::lround((cx1 - x0) * sx)), 0, outW);
    const int oy0 = std::clamp(static_cast<int>(std::lround((cy0 - y0) * sy)), 0, outH);
    const int oy1 = std::clamp(static_cast<int>(std::lround((cy1 - y0) * sy)), 0, outH);
    const int ow = ox1 - ox0, oh = oy1 - oy0;
    if (ow <= 0 || oh <= 0) return img;

    GDALRasterIOExtraArg extra;
    INIT_RASTERIO_EXTRA_ARG(extra);
    extra.eResampleAlg = GRIORA_Bilinear;
    extra.bFloatingPointWindowValidity = TRUE;
    extra.dfXOff = cx0;  extra.dfYOff = cy0;
    extra.dfXSize = cx1 - cx0;  extra.dfYSize = cy1 - cy0;

    // GDAL demande des entiers + `extra` pour la précision sub-pixel.
    const int xOff = static_cast<int>(std::floor(cx0));
    const int yOff = static_cast<int>(std::floor(cy0));
    const int xSz  = std::max(1, std::min(static_cast<int>(W) - xOff, static_cast<int>(std::ceil(cx1)) - xOff));
    const int ySz  = std::max(1, std::min(static_cast<int>(H) - yOff, static_cast<int>(std::ceil(cy1)) - yOff));

    std::uint8_t* dst = img.pixels.data() + (static_cast<size_t>(oy0) * outW + ox0) * bands;

    CPLErrorReset();
    const CPLErr err = ds->RasterIO(GF_Read, xOff, yOff, xSz, ySz,
                                    dst, ow, oh, GDT_Byte, bands, nullptr,
                                    /*pixelSpace*/ bands,
                                    /*lineSpace*/  static_cast<GSpacing>(bands) * outW,
                                    /*bandSpace*/  1, &extra);
    if (err != CE_None) {
        error_ = lastGdalError("Échec de lecture des tuiles");
        return Image{};
    }
    return img;
}

// ---------------------------------------------------------------------------
bool WmtsClient::exportToFile(const std::string& path, const BBox& bbox,
                              int outW, int outH, const std::string& driver) {
    error_.clear();
    if (!ds_)                                  { error_ = "Flux non ouvert"; return false; }
    if (!validRequest(bbox, outW, outH, error_)) return false;

    // Déduit le format depuis l'extension si non précisé.
    std::string drv = driver;
    if (drv.empty()) {
        auto dot = path.find_last_of('.');
        std::string ext = dot == std::string::npos ? "" : path.substr(dot + 1);
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        drv = ext == "png" ? "PNG" : (ext == "jpg" || ext == "jpeg") ? "JPEG" : "GTiff";
    }

    char** argv = nullptr;
    argv = CSLAddString(argv, "-of");      argv = CSLAddString(argv, drv.c_str());
    argv = CSLAddString(argv, "-projwin");
    argv = CSLAddString(argv, std::to_string(bbox.minX).c_str());   // ulx
    argv = CSLAddString(argv, std::to_string(bbox.maxY).c_str());   // uly
    argv = CSLAddString(argv, std::to_string(bbox.maxX).c_str());   // lrx
    argv = CSLAddString(argv, std::to_string(bbox.minY).c_str());   // lry
    argv = CSLAddString(argv, "-outsize");
    argv = CSLAddString(argv, std::to_string(outW).c_str());
    argv = CSLAddString(argv, std::to_string(outH).c_str());
    if (drv == "JPEG") {                    // JPEG ne gère pas l'alpha
        argv = CSLAddString(argv, "-b"); argv = CSLAddString(argv, "1");
        argv = CSLAddString(argv, "-b"); argv = CSLAddString(argv, "2");
        argv = CSLAddString(argv, "-b"); argv = CSLAddString(argv, "3");
    }

    GDALTranslateOptions* o = GDALTranslateOptionsNew(argv, nullptr);
    CSLDestroy(argv);
    if (!o) { error_ = "Options d'export invalides"; return false; }

    CPLErrorReset();
    int usageErr = FALSE;
    GDALDatasetH out = GDALTranslate(path.c_str(), static_cast<GDALDataset*>(ds_), o, &usageErr);
    GDALTranslateOptionsFree(o);
    if (!out) { error_ = lastGdalError("Échec de l'export"); return false; }
    GDALClose(out);   // flush sur disque
    return true;
}

} // namespace geoback