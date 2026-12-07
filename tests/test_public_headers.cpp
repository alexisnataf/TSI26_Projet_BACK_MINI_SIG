// Vérifie qu'un fichier du frontend qui n'inclut que le header public compile
// SANS les en-têtes GDAL : cette cible ne reçoit ni src/ ni le chemin de GDAL.
// Si un header public incluait GDAL, la compilation échouerait ici.
#include "geoback/layer_manager.h"

#include <iostream>

int main() {
    geoback::LayerManager manager;
    int events = 0;
    manager.setListener([&](const geoback::LayerEvent&) { ++events; });

    try {
        manager.importLayer("fichier_qui_n_existe_pas.shp");
        std::cout << "[ÉCHEC] l'import aurait dû échouer\n";
        return 1;
    } catch (const geoback::SourceError& e) {
        std::cout << "[ OK ]  SourceError : " << e.what() << '\n';
    }

    // Le type de géométrie est utilisable sans GDAL ; None par défaut.
    const geoback::LayerInfo info;
    const bool ok = manager.listLayers().empty() && events == 0 &&
                    info.geometryType == geoback::GeometryType::None;
    std::cout << (ok ? "[ OK ]  aucune trace\n" : "[ÉCHEC] trace laissée\n");
    return ok ? 0 : 1;
}
