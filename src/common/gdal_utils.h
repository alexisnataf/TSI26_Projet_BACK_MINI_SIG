#pragma once

// En-tête PRIVÉ : peut inclure GDAL, jamais inclus par un header public.
#include <gdal_priv.h>

#include <string>

class CPLStringList;

namespace geoback {

// Enregistre les pilotes GDAL une seule fois, quel que soit le module appelant.
void ensureGdalRegistered();

// Dernier message d'erreur GDAL, ou `fallback` si GDAL n'a rien dit.
std::string lastGdalError(const std::string& fallback);

// Ouvre un jeu de données vectoriel en lecture ; nullptr si échec.
GDALDatasetUniquePtr openVectorDataset(const std::string& path);

// Lance une traduction vectorielle GDAL vers un jeu de données en mémoire.
GDALDatasetUniquePtr translateVectorToMemory(GDALDataset& input, CPLStringList& args);

}  // namespace geoback
