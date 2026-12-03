#pragma once

#include <map>
#include <string>

namespace geoback {

// Un seul type de source dans cette version ; les flux (WFS...) pourront s'ajouter.
enum class SourceType {
    File,  // fichier vectoriel local (shapefile, GeoPackage...)
    Wfs    // flux WFS : location = URL du service, layerName = couche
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
};

}  // namespace geoback
