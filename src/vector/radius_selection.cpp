#include "geoback/layer_manager.h"

#include "common/gdal_utils.h"

#include <ogrsf_frmts.h>

#include <cmath>
#include <memory>

namespace geoback {
namespace {

OGRGeometry* projectGeometry(OGRFeature& feature, OGRCoordinateTransformation& transform) {
    OGRGeometry* geometry = feature.GetGeometryRef();
    if (!geometry || geometry->IsEmpty()) {
        return nullptr;
    }
    if (geometry->transform(&transform) != OGRERR_NONE) {
        throw Error("Sélection par rayon : reprojection de la géométrie impossible");
    }
    return geometry;
}

}  // namespace

std::vector<std::size_t> LayerManager::selectWithinRadius(LayerId id, std::size_t referenceRow,
                                                        double radiusMetres) const {
    const LayerInfo info = getLayerInfo(id);
    if (info.kind != LayerKind::Vector || info.source.type != SourceType::File) {
        throw Error("Sélection par rayon : une couche vectorielle locale est nécessaire");
    }
    if (!std::isfinite(radiusMetres) || radiusMetres < 0.0) {
        throw Error("Sélection par rayon : le rayon doit être fini et positif ou nul");
    }
    if (referenceRow >= info.featureCount) {
        throw Error("Sélection par rayon : entité de référence introuvable");
    }

    auto dataset = openVectorDataset(info.source.location);
    if (!dataset) {
        throw SourceError("Source d'origine illisible : " + info.source.location);
    }
    OGRLayer* layer = info.source.layerName.empty()
        ? dataset->GetLayer(0)
        : dataset->GetLayerByName(info.source.layerName.c_str());
    if (!layer) {
        throw SourceError("Couche absente de la source : " + info.source.location);
    }
    if (layer->GetFeatureCount(TRUE) != static_cast<GIntBig>(info.featureCount)) {
        throw SourceError("Sélection par rayon : la source a changé, réimportez la couche");
    }

    const OGRSpatialReference* sourceCrs = layer->GetSpatialRef();
    if (!sourceCrs || sourceCrs->IsEmpty()) {
        throw Error("Sélection par rayon : le SCR de la couche est inconnu");
    }
    OGRSpatialReference lambert93;
    if (lambert93.importFromEPSG(2154) != OGRERR_NONE) {
        throw Error("Sélection par rayon : le SCR Lambert-93 est indisponible");
    }
    lambert93.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
    std::unique_ptr<OGRCoordinateTransformation, decltype(&OCTDestroyCoordinateTransformation)>
        transform(OGRCreateCoordinateTransformation(sourceCrs, &lambert93),
                  OCTDestroyCoordinateTransformation);
    if (!transform) {
        throw Error("Sélection par rayon : transformation vers Lambert-93 impossible");
    }

    // Les identifiants du front sont des numéros de ligne, pas les FID du fichier.
    layer->ResetReading();
    if (layer->SetNextByIndex(static_cast<GIntBig>(referenceRow)) != OGRERR_NONE) {
        throw SourceError("Sélection par rayon : entité de référence illisible");
    }
    OGRFeatureUniquePtr referenceFeature(layer->GetNextFeature());
    const OGRGeometry* reference = referenceFeature
        ? projectGeometry(*referenceFeature, *transform) : nullptr;
    if (!reference) {
        throw Error("Sélection par rayon : l'entité de référence n'a pas de géométrie");
    }

    std::vector<std::size_t> selected;
    std::size_t row = 0;
    layer->ResetReading();
    for (const auto& feature : *layer) {
        const std::size_t candidateRow = row++;
        if (candidateRow == referenceRow) {
            continue;
        }
        const OGRGeometry* candidate = projectGeometry(*feature, *transform);
        if (!candidate) {
            continue;
        }
        const double distance = reference->Distance(candidate);
        if (distance < 0.0 || !std::isfinite(distance)) {
            throw Error("Sélection par rayon : calcul de distance impossible");
        }
        if (distance <= radiusMetres) {
            selected.push_back(candidateRow);
        }
    }
    if (row != info.featureCount) {
        throw SourceError("Sélection par rayon : lecture incomplète de la source");
    }
    return selected;
}

}  // namespace geoback
