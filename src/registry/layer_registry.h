#pragma once

#include "geoback/layer_info.h"
#include "geoback/raster_data.h"
#include "geoback/types.h"
#include "geoback/vector_data.h"

#include <map>
#include <vector>

namespace geoback {

// Ce que le backend garde pour une couche.
struct LayerEntry {
    LayerInfo info;
    VectorData vector;   // rempli si info.kind == LayerKind::Vector
    RasterData raster;   // rempli si info.kind == LayerKind::Raster
};

// Liste interne des couches (id -> entrée).
// std::map : les entrées ne bougent pas en mémoire quand on en ajoute ou retire
// d'autres, donc les références renvoyées par getVectorData restent valides.
class LayerRegistry {
public:
    // Attribue un nouvel identifiant (jamais réutilisé) et enregistre l'entrée.
    LayerId add(LayerEntry entry);

    // LayerNotFound si l'identifiant est inconnu.
    void remove(LayerId id);
    const LayerEntry& get(LayerId id) const;
    LayerEntry& get(LayerId id);  // version modifiable (données non const pour le frontend)

    std::vector<LayerInfo> list() const;  // ordre croissant des id = ordre d'import

private:
    std::map<LayerId, LayerEntry> entries_;
    LayerId nextId_ = 1;  // 0 = InvalidLayerId
};

}  // namespace geoback
