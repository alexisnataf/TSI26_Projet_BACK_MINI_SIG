#pragma once

#include <string>
#include <vector>

namespace geoback {

// Table attributaire d'une couche vectorielle.
// rows[i][j] est la valeur de la colonne fields[j] pour l'objet i.
// Les valeurs sont en texte (UTF-8) ; une valeur absente est une chaîne vide.
struct AttributeTable {
    std::vector<std::string> fields;             // noms des colonnes
    std::vector<std::vector<std::string>> rows;  // une ligne par objet
    // Prévu en Phase 2 : une clé par ligne (identifiant dans la base)
    // pour que setValue vise la bonne ligne en SQL.
};

}  // namespace geoback
