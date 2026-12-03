#pragma once

#include "geoback/types.h"

#include <functional>

namespace geoback {

enum class LayerEventType {
    Added,     // la couche est prête : getVectorData / getLayerInfo fonctionnent
    Removed    // la couche est déjà supprimée : libérer les buffers OpenGL associés
};

struct LayerEvent {
    LayerEventType type;
    LayerId id;
};

// Appelé de façon synchrone, dans le thread qui a fait l'appel au LayerManager.
using LayerListener = std::function<void(const LayerEvent&)>;

}  // namespace geoback
