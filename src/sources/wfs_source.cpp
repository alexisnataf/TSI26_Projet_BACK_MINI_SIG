#include "sources/wfs_source.h"

#include "common/gdal_utils.h"
#include "geoback/error.h"
#include "vector/vector_loader.h"

#include <gdal_utils.h>   // GDALVectorTranslate (outil de GDAL, différent de common/gdal_utils.h)
#include <gdal_priv.h>
#include <cpl_string.h>
#include <ogr_spatialref.h>
#include <ogrsf_frmts.h>

#include <string>

namespace geoback {

namespace {
// Nom du pilote vecteur en mémoire : "MEM" depuis GDAL 3.11, "Memory" avant
// (sur un GDAL plus ancien, "MEM" ne sait faire que du raster).
const char* memoryVectorDriver() {
    GDALDriver* mem = GetGDALDriverManager()->GetDriverByName("MEM");
    if (mem && mem->GetMetadataItem(GDAL_DCAP_VECTOR)) return "MEM";
    return "Memory";
}
// Copie un jeu de données en mémoire avec les options de "ogr2ogr" ; nullptr si échec.
GDALDatasetUniquePtr translateToMemory(GDALDataset* input, CPLStringList& args) {
    GDALVectorTranslateOptions* options = GDALVectorTranslateOptionsNew(args.List(), nullptr);
    GDALDatasetH inputHandle = GDALDataset::ToHandle(input);
    GDALDatasetH output = GDALVectorTranslate("", nullptr, 1, &inputHandle, options, nullptr);
    GDALVectorTranslateOptionsFree(options);
    return GDALDatasetUniquePtr(GDALDataset::FromHandle(output));
}

}  // namespace

VectorData loadWfs(const SourceDescriptor& source) {
    // 1. Connexion au serveur
    GDALDatasetUniquePtr server = openVectorDataset("WFS:" + source.location);
    if (!server) {
        throw SourceError("Serveur WFS inaccessible : " + source.location + " (" +
                          lastGdalError("connexion impossible") + ")");
    }

    OGRLayer* serverLayer = server->GetLayerByName(source.layerName.c_str());
    if (!serverLayer) {
        throw SourceError("Couche WFS absente : " + source.layerName);
    }

    // 2. Emprise demandée (Lambert-93) convertie dans le système du serveur
    //    (EPSG:4326 pour la Géoplateforme : longitude, latitude)
    OGRSpatialReference lambert93;
    lambert93.importFromEPSG(2154);
    lambert93.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);

    double xs[2] = {source.bbox[0], source.bbox[2]};
    double ys[2] = {source.bbox[1], source.bbox[3]};
    if (const OGRSpatialReference* layerSrs = serverLayer->GetSpatialRef()) {
        OGRSpatialReference serverSrs(*layerSrs);
        serverSrs.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
        OGRCoordinateTransformation* toServer =
            OGRCreateCoordinateTransformation(&lambert93, &serverSrs);
        if (toServer) {
            toServer->Transform(2, xs, ys);
            OCTDestroyCoordinateTransformation(toServer);
        }
    }

    // 3. Première copie : serveur -> mémoire, dans le système du serveur.
    //    Seulement l'emprise, et courbes (MultiSurface du GML) converties en polygones.
    //    Pas de -t_srs ici : sinon GDAL demande du Lambert-93 au serveur et inverse les axes.
    CPLStringList downloadArgs;
    downloadArgs.AddString("-f");   downloadArgs.AddString(memoryVectorDriver());
    downloadArgs.AddString("-spat");
    downloadArgs.AddString(std::to_string(xs[0]).c_str());
    downloadArgs.AddString(std::to_string(ys[0]).c_str());
    downloadArgs.AddString(std::to_string(xs[1]).c_str());
    downloadArgs.AddString(std::to_string(ys[1]).c_str());
    downloadArgs.AddString("-nlt"); downloadArgs.AddString("CONVERT_TO_LINEAR");
    downloadArgs.AddString(source.layerName.c_str());

    GDALDatasetUniquePtr downloaded = translateToMemory(server.get(), downloadArgs);
    if (!downloaded) {
        throw SourceError("Couche WFS illisible : " + source.layerName + " (" +
                          lastGdalError("téléchargement impossible") + ")");
    }

    // 4. Deuxième copie : mémoire -> mémoire, reprojetée en Lambert-93
    CPLStringList reprojectArgs;
    reprojectArgs.AddString("-f");     reprojectArgs.AddString(memoryVectorDriver());
    reprojectArgs.AddString("-t_srs"); reprojectArgs.AddString("EPSG:2154");

    GDALDatasetUniquePtr reprojected = translateToMemory(downloaded.get(), reprojectArgs);
    if (!reprojected || !reprojected->GetLayer(0)) {
        throw SourceError("Reprojection impossible : " + source.layerName + " (" +
                          lastGdalError("erreur inconnue") + ")");
    }

    // 5. Même traitement que pour un shapefile (triangulation, table attributaire)
    return VectorLoader().load(*reprojected->GetLayer(0), source.location);
}

}  // namespace geoback