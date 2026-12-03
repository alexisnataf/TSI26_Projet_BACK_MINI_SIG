#pragma once

#include <map>
#include <string>

namespace geoback {

enum class SourceType {
    File,  // shapefile, GeoPackage, GeoTIFF... (chemin local)
    Wfs,   // flux vectoriel (URL) : Phase 3
    Wms,   // flux raster (URL) : Phase 3
    Wmts   // flux raster tuilé (URL) : Phase 3
};

// Ce qu'il faut ouvrir. Ne contient JAMAIS de mot de passe :
// les identifiants d'accès viennent des variables d'environnement.
struct SourceDescriptor {
    SourceType type = SourceType::File;
    std::string location;   // chemin du fichier ou URL du service
    std::string layerName;  // couche à lire ; vide = la première du fichier
    std::map<std::string, std::string> options;  // options propres au type de source

    // Raccourci pour le cas le plus courant : un fichier local.
    static SourceDescriptor file(const std::string& path) {
        SourceDescriptor s;
        s.type = SourceType::File;
        s.location = path;
        return s;
    }
};

}  // namespace geoback
