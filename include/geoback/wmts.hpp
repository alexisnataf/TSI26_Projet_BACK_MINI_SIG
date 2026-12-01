#pragma once
// ============================================================================
//  geoback / WMTS : chargement de données en flux WMTS (Web Map Tile Service)
//  Auteur : <ton nom>        Branche : <USxx_wmts>
//
//  Principe : on s'appuie sur le driver WMTS de GDAL. Aucune dépendance en plus.
//
//  Usage typique :
//     auto layers = geoback::WmtsClient::listLayers(url);      // 1. découvrir
//     geoback::WmtsClient wmts;
//     wmts.open({url, layers[0].id});                          // 2. ouvrir
//     auto info = wmts.info();                                 // 3. métadonnées
//     auto img  = wmts.readRegion(bbox, 512, 512);             // 4. pixels (front)
//     wmts.exportToFile("out.png", bbox, 1024, 1024);          // 5. ou fichier
// ============================================================================
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace geoback {
namespace wmts {

// --- Paramètres d'ouverture d'un flux --------------------------------------
struct Config {
    std::string url;                 // URL du GetCapabilities (ou du service)
    std::string layer;               // identifiant de la couche
    std::string tileMatrixSet;       // optionnel (ex: "PM", "EPSG:3857") ; vide = défaut
    std::string style;               // optionnel ; vide = défaut
    std::string format;              // optionnel (ex: "image/png") ; vide = défaut
    int         timeoutSec = 30;     // timeout réseau
};

// --- Une couche annoncée par le serveur ------------------------------------
struct LayerInfo {
    std::string id;                  // à passer dans Config::layer
    std::string title;
};

// --- Emprise rectangulaire dans le SRS du flux (cf. DatasetInfo::crsWkt) ---
struct BBox {
    double minX = 0, minY = 0, maxX = 0, maxY = 0;
};

// --- Métadonnées du flux ouvert --------------------------------------------
struct DatasetInfo {
    int         width = 0, height = 0;   // taille du raster au niveau max (px)
    int         bands = 0;               // 3 = RGB, 4 = RGBA
    std::string crsWkt;                  // système de coordonnées (WKT)
    BBox        extent;                  // emprise totale
    int         overviewCount = 0;       // nb de niveaux de zoom inférieurs
};

// --- Image récupérée : octets en mémoire, à donner au front ----------------
struct Image {
    int width = 0, height = 0, bands = 0;
    std::vector<std::uint8_t> pixels;    // entrelacé : R,G,B,(A) par pixel
    bool empty() const { return pixels.empty(); }
};

} // namespace wmts

// ============================================================================
class WmtsClient {
public:
    WmtsClient();
    ~WmtsClient();
    WmtsClient(const WmtsClient&)            = delete;   // détient une ressource GDAL
    WmtsClient& operator=(const WmtsClient&) = delete;

    // Liste les couches d'un serveur. Renvoie un vecteur vide + remplit `error`
    // en cas de souci.
    static std::vector<wmts::LayerInfo> listLayers(const std::string& url,
                                                   std::string* error = nullptr);

    // Ouvre une couche. false => voir lastError().
    bool open(const wmts::Config& cfg);
    bool isOpen() const;
    void close();

    // Métadonnées (valide seulement si isOpen()).
    wmts::DatasetInfo info() const;

    // Lit une zone en mémoire, rééchantillonnée en outW x outH pixels.
    // Image vide + lastError() en cas d'échec.
    wmts::Image readRegion(const wmts::BBox& bbox, int outW, int outH);

    // Écrit une zone dans un fichier ("PNG", "JPEG", "GTiff"...). Géoréférencé si GTiff.
    bool exportToFile(const std::string& path, const wmts::BBox& bbox,
                      int outW, int outH, const std::string& driver = "");

    const std::string& lastError() const { return error_; }

private:
    void* ds_ = nullptr;     // GDALDataset* (masqué : le front n'a pas besoin de GDAL)
    std::string error_;
};

} // namespace geoback
