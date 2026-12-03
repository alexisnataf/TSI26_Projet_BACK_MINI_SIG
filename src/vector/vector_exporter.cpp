#include "vector/vector_exporter.h"

#include "common/gdal_utils.h"
#include "geoback/error.h"

#include <cpl_string.h>
#include <ogrsf_frmts.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace geoback {

namespace {

// Fichiers qui composent un shapefile : aucun ne doit déjà exister.
const char* const kShapefileParts[] = {".shp", ".shx", ".dbf", ".prj", ".cpg"};

std::string lowercase(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// Chemin sans extension, absolu et normalisé : deux chemins qui désignent le même
// shapefile (relatif / absolu, « ./ ») donnent la même valeur.
fs::path shapefileBase(const std::string& path) {
    std::error_code error;  // variante sans exception : seules des geoback::Error doivent sortir
    fs::path p = fs::weakly_canonical(fs::absolute(path, error), error);
    if (error) p = fs::path(path).lexically_normal();
    return p.replace_extension();
}

// Vérifications faites AVANT d'écrire quoi que ce soit.
void checkOutputPath(const SourceDescriptor& source, const std::string& outPath) {
    const fs::path out(outPath);
    if (lowercase(out.extension().string()) != ".shp") {
        throw ExportError("Le fichier d'export doit avoir l'extension .shp : " + outPath);
    }
    if (shapefileBase(outPath) == shapefileBase(source.location)) {
        throw ExportError("Export refusé : le fichier d'origine ne doit jamais être écrasé (" +
                          outPath + ")");
    }
    for (const char* ext : kShapefileParts) {
        fs::path part = out;
        part.replace_extension(ext);
        if (fs::exists(part)) {
            throw ExportError("Export refusé : le fichier existe déjà : " + part.string());
        }
    }
    const fs::path dir = out.has_parent_path() ? out.parent_path() : fs::path(".");
    if (!fs::is_directory(dir)) {
        throw ExportError("Dossier d'export introuvable : " + dir.string());
    }
}

// La table doit toujours décrire la source : mêmes colonnes, une ligne par objet.
void checkTableMatchesSource(OGRLayer& layer, const AttributeTable& table) {
    OGRFeatureDefn* defn = layer.GetLayerDefn();
    bool sameFields = defn->GetFieldCount() == static_cast<int>(table.fields.size());
    for (int i = 0; sameFields && i < defn->GetFieldCount(); ++i) {
        sameFields = table.fields[i] == defn->GetFieldDefn(i)->GetNameRef();
    }
    if (!sameFields) {
        throw ExportError("Les colonnes de la table ne correspondent plus à la source");
    }

    const GIntBig count = layer.GetFeatureCount(TRUE);  // TRUE : compte exact
    if (count != static_cast<GIntBig>(table.rows.size())) {
        throw ExportError("La source contient " + std::to_string(count) + " objets, la table " +
                          std::to_string(table.rows.size()) + " lignes");
    }
    for (const auto& row : table.rows) {
        if (row.size() != table.fields.size()) {
            throw ExportError("Une ligne de la table n'a pas le bon nombre de valeurs");
        }
    }
}

// Écrit le fichier ; lance une exception à la première erreur.
void writeShapefile(OGRLayer& sourceLayer, const AttributeTable& table, const std::string& outPath) {
    GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("ESRI Shapefile");
    if (!driver) throw ExportError("Pilote GDAL « ESRI Shapefile » indisponible");

    GDALDatasetUniquePtr out(driver->Create(outPath.c_str(), 0, 0, 0, GDT_Unknown, nullptr));
    if (!out) throw ExportError("Création impossible : " + outPath + " (" + lastGdalError("?") + ")");

    // ENCODING=UTF-8 : les accents sont écrits tels quels et un .cpg l'indique aux lecteurs.
    char** options = CSLSetNameValue(nullptr, "ENCODING", "UTF-8");
    const std::string layerName = fs::path(outPath).stem().string();
    OGRLayer* layer = out->CreateLayer(layerName.c_str(), sourceLayer.GetSpatialRef(),
                                       sourceLayer.GetGeomType(), options);
    CSLDestroy(options);
    if (!layer) throw ExportError("Création de la couche impossible : " + outPath);

    // Colonnes : même définition (nom, type, largeur) que la source. Si une valeur est
    // plus longue, le pilote shapefile de GDAL élargit lui-même la colonne texte, jusqu'à
    // 254 octets (maximum d'un .dbf) ; au-delà il tronque avec un avertissement.
    OGRFeatureDefn* sourceDefn = sourceLayer.GetLayerDefn();
    for (int j = 0; j < sourceDefn->GetFieldCount(); ++j) {
        OGRFieldDefn field(sourceDefn->GetFieldDefn(j));
        if (layer->CreateField(&field) != OGRERR_NONE) {
            throw ExportError("Création de la colonne impossible : " +
                              std::string(field.GetNameRef()));
        }
    }

    // Objets : géométrie de la source, attributs de la table (même ordre de lecture qu'à l'import).
    sourceLayer.ResetReading();
    std::size_t row = 0;
    for (const auto& sourceFeature : sourceLayer) {
        OGRFeatureUniquePtr feature(OGRFeature::CreateFeature(layer->GetLayerDefn()));
        feature->SetGeometry(sourceFeature->GetGeometryRef());  // copie, en double
        const auto& values = table.rows[row];
        for (std::size_t j = 0; j < values.size(); ++j) {
            const int field = static_cast<int>(j);
            if (values[j].empty()) {
                // NULL plutôt que "" : dans une colonne numérique, "" deviendrait 0.
                feature->SetFieldNull(field);
            } else {
                feature->SetField(field, values[j].c_str());
            }
        }
        if (layer->CreateFeature(feature.get()) != OGRERR_NONE) {
            throw ExportError("Écriture de l'objet " + std::to_string(row) + " impossible (" +
                              lastGdalError("?") + ")");
        }
        ++row;
    }

    if (out->FlushCache() != CE_None) throw ExportError("Écriture sur le disque impossible : " + outPath);
}

}  // namespace

void VectorExporter::exportShapefile(const SourceDescriptor& source, const AttributeTable& table,
                                     const std::string& outPath) {
    checkOutputPath(source, outPath);

    // La source peut avoir été déplacée ou modifiée depuis l'import.
    GDALDatasetUniquePtr dataset = openVectorDataset(source.location);
    if (!dataset) throw ExportError("Source d'origine illisible : " + source.location);
    OGRLayer* sourceLayer = source.layerName.empty()
                                ? dataset->GetLayer(0)
                                : dataset->GetLayerByName(source.layerName.c_str());
    if (!sourceLayer) throw ExportError("Couche absente de la source : " + source.location);

    checkTableMatchesSource(*sourceLayer, table);

    try {
        writeShapefile(*sourceLayer, table, outPath);
    } catch (...) {
        // Export raté : on retire les fichiers partiels (ils n'existaient pas avant, vérifié plus haut).
        for (const char* ext : kShapefileParts) {
            fs::path part(outPath);
            part.replace_extension(ext);
            std::error_code ignored;
            fs::remove(part, ignored);
        }
        throw;
    }
}

}  // namespace geoback
