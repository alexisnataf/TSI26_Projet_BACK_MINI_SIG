#pragma once

#include "geoback/types.h"

#include <stdexcept>
#include <string>

namespace geoback {

// Base de toutes les erreurs du backend : le frontend peut tout attraper
// avec un seul catch (const geoback::Error&).
class Error : public std::runtime_error {
public:
    explicit Error(const std::string& message) : std::runtime_error(message) {}
};

// L'identifiant ne correspond à aucune couche (jamais créée ou déjà supprimée).
class LayerNotFound : public Error {
public:
    explicit LayerNotFound(LayerId id)
        : Error("Couche introuvable : " + std::to_string(id)), id_(id) {}
    LayerId id() const { return id_; }

private:
    LayerId id_;
};

// La source ne peut pas être lue : fichier introuvable, illisible, vide,
// ou type de source pas encore pris en charge.
class SourceError : public Error {
public:
    explicit SourceError(const std::string& message) : Error(message) {}
};

// Opération demandée sur une couche du mauvais type
// (par exemple getVectorData sur un raster).
class WrongLayerKind : public Error {
public:
    explicit WrongLayerKind(const std::string& message) : Error(message) {}
};

}  // namespace geoback
