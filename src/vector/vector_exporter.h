#pragma once

#include "geoback/attribute_table.h"
#include "geoback/source_descriptor.h"

#include <string>

namespace geoback {

// Écrit une couche dans un NOUVEAU shapefile.
//
// La géométrie est relue dans la source d'origine (en double précision, avec son CRS) :
// les maillages OpenGL, recentrés en float et triangulés, ne permettent pas de
// reconstruire le fichier. Seuls les attributs viennent de `table`.
class VectorExporter {
public:
    // ExportError si : chemin sans extension .shp, fichier d'origine visé, fichier de
    // sortie déjà présent, dossier absent, source illisible, ou table qui ne correspond
    // plus à la source (colonnes ou nombre de lignes). En cas d'échec, rien n'est laissé.
    static void exportShapefile(const SourceDescriptor& source, const AttributeTable& table,
                                const std::string& outPath);
};

}  // namespace geoback
