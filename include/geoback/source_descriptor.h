#pragma once

#include <map>
#include <string>

namespace geoback {

// Un seul type de source dans cette version ; les flux (WFS...) pourront s'ajouter.
enum class SourceType {
    File,  // fichier vectoriel local (shapefile, GeoPackage...)
    Wfs,   // flux WFS : location = URL du service, layerName = couche
    Wms,,   // flux WMS : location = URL du service, layerName = couche (raster)
    Wmts   // flux WMTS : location = URL du GetCapabilities, layerName = couche (raster)
    GeoTiffFile, // fichier raster geotiff local
};

// Ce qu'il faut ouvrir. Ne contient JAMAIS de mot de passe :
// les identifiants d'accès viennent des variables d'environnement.
struct SourceDescriptor {
    SourceType type = SourceType::File;
    std::string location;   // chemin du fichier
    std::string layerName;  // couche à lire ; vide = la première du fichier
    std::map<std::string, std::string> options;  // réservé : ignoré dans cette version
    // Emprise demandée pour un flux, en Lambert-93 (EPSG:2154) : minX, minY, maxX, maxY.
    double bbox[4] = {0.0, 0.0, 0.0, 0.0};

    // Taille de l'image demandée pour un flux raster (WMS, WMTS), en pixels.
    int imageWidth = 1024;
    int imageHeight = 1024;

    // Raccourci pour une couche WMS sur une zone (Lambert-93), image de width x height pixels.
    static SourceDescriptor wms(const std::string& url, const std::string& layer,
                                double minX, double minY, double maxX, double maxY,
                                int width = 1024, int height = 1024) {
        SourceDescriptor s;
        s.type = SourceType::Wms;
        s.location = url;
        s.layerName = layer;
        s.bbox[0] = minX; s.bbox[1] = minY; s.bbox[2] = maxX; s.bbox[3] = maxY;
        s.imageWidth = width;
        s.imageHeight = height;
        return s;
    }

    // Raccourci pour une couche WMTS sur une zone (Lambert-93), image de width x height pixels.
    // layerName vide = couche unique du serveur.
    static SourceDescriptor wmts(const std::string& url, const std::string& layer,
                                 double minX, double minY, double maxX, double maxY,
                                 int width = 1024, int height = 1024) {
        SourceDescriptor s;
        s.type = SourceType::Wmts;
        s.location = url;
        s.layerName = layer;
        s.bbox[0] = minX; s.bbox[1] = minY; s.bbox[2] = maxX; s.bbox[3] = maxY;
        s.imageWidth = width;
        s.imageHeight = height;
        return s;
    }

    // Raccourci pour une couche WFS sur une zone (coordonnées en Lambert-93).
    static SourceDescriptor wfs(const std::string& url, const std::string& layer,
                                    double minX, double minY, double maxX, double maxY) {
        SourceDescriptor s;
        s.type = SourceType::Wfs;
        s.location = url;
        s.layerName = layer;
        s.bbox[0] = minX; s.bbox[1] = minY; s.bbox[2] = maxX; s.bbox[3] = maxY;
        return s;
    }

    // Raccourci pour le cas le plus courant : un fichier local.
    static SourceDescriptor file(const std::string& path) {
        SourceDescriptor s;
        s.type = SourceType::File;
        s.location = path;
        return s;
    }

    static SourceDescriptor GeoTiffFile(const std::string& path) {
        SourceDescriptor s;
        s.type = SourceType::GeoTiffFile;
        s.location = path;
        return s;
    }
};

}  // namespace geoback
