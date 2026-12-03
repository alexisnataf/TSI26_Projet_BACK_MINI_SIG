#pragma once

#include <map>
#include <string>

namespace geoback {

// Un seul type de source dans cette version ; les flux (WFS...) pourront s'ajouter.
enum class SourceType {
    File  // fichier vectoriel local (shapefile, GeoPackage...)
};

// Ce qu'il faut ouvrir. Ne contient JAMAIS de mot de passe :
// les identifiants d'accès viennent des variables d'environnement.
struct SourceDescriptor {
    SourceType type = SourceType::File;
    std::string location;   // chemin du fichier
    std::string layerName;  // couche à lire ; vide = la première du fichier
    std::map<std::string, std::string> options;  // réservé : ignoré dans cette version

    // Raccourci pour le cas le plus courant : un fichier local.
    static SourceDescriptor file(const std::string& path) {
        SourceDescriptor s;
        s.type = SourceType::File;
        s.location = path;
        return s;
    }
};

}  // namespace geoback
