#pragma once

#include "geoback/city_building.hpp"
#include "geoback/error.h"
#include "geoback/layer_events.h"
#include "geoback/layer_info.h"
#include "geoback/raster_data.h"
#include "geoback/source_descriptor.h"
#include "geoback/terrain_mesh.h"
#include "geoback/types.h"
#include "geoback/vector_data.h"
#include "geoback/zoneTampon.h"
#include "geoback/vecteurCentroides.h"
#include "geoback/vecteurMultipleToUnique.h"
#include "geoback/rasterAspect.h"
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include <tuple>

namespace geoback {

// Point d'entrée unique du backend : le frontend ne passe que par cette classe.
//
// Threads : la classe N'EST PAS thread-safe. Tous les appels doivent venir du
// même thread (en pratique celui de l'interface). Les événements sont émis
// de façon synchrone dans ce thread, avant le retour de la fonction appelée.
//
// Erreurs : toutes les fonctions lancent des exceptions dérivées de
// geoback::Error (voir error.h), jamais de code de retour.
class LayerManager {
public:
    LayerManager();  // sans base de données : couches gardées en mémoire
    ~LayerManager();

    // Une seule instance gère les couches : pas de copie, déplacement autorisé.
    LayerManager(const LayerManager&) = delete;
    LayerManager& operator=(const LayerManager&) = delete;
    LayerManager(LayerManager&&) noexcept;
    LayerManager& operator=(LayerManager&&) noexcept;

    // Un seul abonné : un nouvel appel remplace le précédent ; {} pour se désabonner.
    // L'abonné ne doit pas lancer d'exception (elle remonterait à l'appelant).
    void setListener(LayerListener listener);

    // Importe une couche et émet Added. Bloquant (quelques secondes sur un gros fichier).
    // En cas d'échec : SourceError, et aucune trace (pas de couche, pas
    // d'événement, l'identifiant n'est pas consommé).
    LayerId importLayer(const SourceDescriptor& source);
    LayerId importLayer(const std::string& path);  // raccourci : SourceDescriptor::file(path)

    // Supprime données et caches, PUIS émet Removed. Identifiant inconnu : LayerNotFound.
    void removeLayer(LayerId id);

    // Couches dans l'ordre d'import.
    std::vector<LayerInfo> listLayers() const;
    LayerInfo getLayerInfo(LayerId id) const;  // LayerNotFound si inconnu

    // Référence valable jusqu'à la suppression de la couche (removeLayer)
    // ou la destruction du LayerManager. LayerNotFound si inconnu.
    const VectorData& getVectorData(LayerId id) const;

    // Image d'une couche raster (kind == LayerKind::Raster). Référence valable jusqu'à
    // la suppression de la couche. LayerNotFound si inconnu, Error si ce n'est pas un raster.
    const RasterData& getRasterData(LayerId id) const;

    // Écrit la couche dans un NOUVEAU shapefile (`outPath` doit finir par .shp).
    // La géométrie est relue dans le fichier d'origine (double précision, même CRS) ;
    // les attributs viennent de la table de la couche. Le fichier d'origine et les
    // fichiers existants ne sont jamais écrasés. N'émet aucun événement.
    // Erreurs : LayerNotFound, ExportError (rien n'est laissé sur le disque).
    void exportLayer(LayerId id, const std::string& outPath) const;
    LayerId intersectLayers(LayerId inputId, LayerId maskId, const std::string& outPath);
    // Filtre un CityGML avec l'emprise polygonale d'un shapefile et écrit le résultat en GML.
    // Renvoie le maillage 3D retenu. Les deux couches doivent être des fichiers locaux.
    CityBuildingMesh intersectCityGmlWithShapefile(
        LayerId cityGmlId, LayerId maskId, const std::string& outPath) const;
    LayerId tampon(LayerId id, double distance, const std::string& outPath);
    LayerId centroides(LayerId id, const std::string& outPath);
    LayerId multiple2unique(LayerId id, const std::string& outPath);
    LayerId rectangle(LayerId id, const std::string& outPath);

    // Pareil pour les outils raster
    LayerId aspect(LayerId id, const std::string& outPath);

    // Indices de lignes des autres entités à distance <= rayonMetres (distance XY
    // minimale entre géométries, calculée en Lambert-93). La couche et la sélection
    // courante restent intactes. La source vectorielle locale doit rester inchangée.
    std::vector<std::size_t> selectWithinRadius(LayerId id, std::size_t referenceRow,
                                               double radiusMetres) const;

    // Extrusion 2,5D des bâtiments : crée une NOUVELLE couche 3D à partir d'une couche
    // de polygones (ex. BDTOPO_V3:batiment en WFS) et émet Added. Chaque polygone devient
    // un toit à la hauteur lue dans `heightField` + des murs verticaux, dans `polygons`
    // (GL_TRIANGLES, z en mètres). Hauteur absente ou illisible : defaultHeight.
    // `demId` (optionnel) : couche raster MNT pour poser les contours 2D (z = 0, ex.
    // shapefile) sur le terrain ; les contours 3D (BD TOPO) gardent leur altitude.
    // La couche d'origine n'est pas modifiée. Erreurs : LayerNotFound, Error si la couche
    // n'a pas de polygones ou si demId n'est pas une couche raster.
    LayerId extrudeLayer(LayerId id, const std::string& heightField = "hauteur",
                         float defaultHeight = 3.0f, LayerId demId = InvalidLayerId);

    // Maillage 3D du terrain à partir d'une couche raster MNT (bande 0 = altitudes).
    // `orthoId` (optionnel) : couche raster (WMS, WMTS...) à draper dessus, les UV sont
    // alors calculées sur son emprise. Ne crée pas de couche, n'émet aucun événement.
    // Positions relatives à `origin` (Lambert-93 trop grand pour un float).
    // Erreurs : LayerNotFound, Error si une couche n'est pas un raster,
    // SourceError si le MNT est inutilisable (moins de 2x2 pixels, pas de résolution).
    TerrainMesh getTerrainMesh(LayerId demId, LayerId orthoId = InvalidLayerId,
                               const TerrainOptions& options = TerrainOptions()) const;

    void save(std::string SaveFile, std::vector<std::string> ids, std::vector<bool> visible, std::string proj, double bearing, double zoom, std::string center); // Saves the project in a file
    std::tuple<std::vector<bool>,std::string,double,double,std::string> load(std::string SaveFile);

private:
    class Impl;  // cache GDAL et le registre : le frontend n'en dépend pas
    std::unique_ptr<Impl> impl_;
};

}  // namespace geoback
