#include "registry/layer_registry.h"

#include "geoback/error.h"

#include <limits>
#include <utility>

namespace geoback {

LayerId LayerRegistry::add(LayerEntry entry) {
    if (nextId_ == std::numeric_limits<LayerId>::max()) {
        throw Error("Plus d'identifiant de couche disponible");
    }
    const LayerId id = nextId_++;
    entry.info.id = id;
    entries_.emplace(id, std::move(entry));
    return id;
}

void LayerRegistry::remove(LayerId id) {
    if (entries_.erase(id) == 0) throw LayerNotFound(id);
}

const LayerEntry& LayerRegistry::get(LayerId id) const {
    const auto it = entries_.find(id);
    if (it == entries_.end()) throw LayerNotFound(id);
    return it->second;
}

LayerEntry& LayerRegistry::get(LayerId id) {
    const auto it = entries_.find(id);
    if (it == entries_.end()) throw LayerNotFound(id);
    return it->second;
}

std::vector<LayerInfo> LayerRegistry::list() const {
    std::vector<LayerInfo> infos;
    infos.reserve(entries_.size());
    for (const auto& [id, entry] : entries_) infos.push_back(entry.info);
    return infos;
}

}  // namespace geoback
