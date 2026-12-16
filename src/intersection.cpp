#include "geoback/intersection.h"

#include "common/gdal_utils.h"
#include "geoback/error.h"

#include <cpl_string.h>
#include <ogrsf_frmts.h>

#include <filesystem>
#include <numeric>
#include <vector>

namespace fs = std::filesystem;

namespace geoback {

namespace {

const char* const kParts[] = {".shp", ".shx", ".dbf", ".prj", ".cpg"};


// Récupérer les couche
OGRLayer* openLayer(GDALDataset* dataset, const SourceDescriptor& source) {
    if (!dataset) throw Error("Source illisible : " + source.location);
    OGRLayer* layer = source.layerName.empty() ? dataset->GetLayer(0)
                                               : dataset->GetLayerByName(source.layerName.c_str());
    if (!layer) throw Error("Couche absente de : " + source.location);
    return layer;
}

void writeMultiPoints(OGRLayer& source, OGRLayer& target) {
    OGRFeatureDefn* fields = source.GetLayerDefn();
    std::vector<int> fieldMap(fields->GetFieldCount());
    std::iota(fieldMap.begin(), fieldMap.end(), 0);
    for (int index : fieldMap) {
        if (target.CreateField(fields->GetFieldDefn(index)) != OGRERR_NONE) {
            throw Error("Création des champs impossible : " + lastGdalError("erreur GDAL"));
        }
    }

    source.ResetReading();
    while (OGRFeatureUniquePtr feature{source.GetNextFeature()}) {
        OGRFeature row(target.GetLayerDefn());
        OGRGeometry* geometry = feature->StealGeometry();
        if (geometry && wkbFlatten(geometry->getGeometryType()) == wkbPoint) {
            geometry = OGRGeometryFactory::forceToMultiPoint(geometry);
        }
        if (row.SetGeometryDirectly(geometry) != OGRERR_NONE ||
            row.SetFieldsFrom(feature.get(), fieldMap.data(), FALSE) != OGRERR_NONE ||
            target.CreateFeature(&row) != OGRERR_NONE) {
            throw Error("Écriture de l'intersection impossible : " + lastGdalError("erreur GDAL"));
        }
    }
}

}  // namespace

// Ouvrir les deux couches et conrôler le contenu
void Intersection::compute(const SourceDescriptor& input, const SourceDescriptor& mask,
                           const std::string& outPath) {
    if (fs::path(outPath).extension() != ".shp") throw Error("La sortie doit finir par .shp");
    for (const char* ext : kParts) {  // jamais d'écrasement (protège aussi les entrées)
        if (fs::exists(fs::path(outPath).replace_extension(ext))) {
            throw Error("Le fichier de sortie existe déjà : " + outPath);
        }
    }

    GDALDatasetUniquePtr inputData = openVectorDataset(input.location);
    GDALDatasetUniquePtr maskData = openVectorDataset(mask.location);
    OGRLayer* a = openLayer(inputData.get(), input);
    OGRLayer* b = openLayer(maskData.get(), mask);

    const OGRwkbGeometryType maskType = wkbFlatten(b->GetGeomType());
    if (maskType != wkbPolygon && maskType != wkbMultiPolygon) {
        throw Error("La deuxième couche doit être une couche de polygones");
    }
    // Vérifier que le système de coordonnées est le même 
    if (!a->GetSpatialRef() || !b->GetSpatialRef() || !a->GetSpatialRef()->IsSame(b->GetSpatialRef())) {
        throw Error("Les deux couches doivent avoir le même système de coordonnées (.prj)");
    }

    // Créer le fichier de sortie 
    try {
        GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("ESRI Shapefile");
        if (!driver) throw Error("Pilote shapefile indisponible");
        GDALDatasetUniquePtr out(driver->Create(outPath.c_str(), 0, 0, 0, GDT_Unknown, nullptr));
        if (!out) throw Error("Création impossible : " + outPath);

        CPLStringList layerOptions;
        layerOptions.SetNameValue("ENCODING", "UTF-8");
        OGRLayer* result = out->CreateLayer(fs::path(outPath).stem().string().c_str(),
                                            a->GetSpatialRef(), a->GetGeomType(), layerOptions.List());
        if (!result) throw Error("Création de la couche impossible : " + outPath);
        
        // Options de l'intersection
        CPLStringList options;
        options.SetNameValue("INPUT_PREFIX", "a_");
        options.SetNameValue("METHOD_PREFIX", "b_");
        options.SetNameValue("KEEP_LOWER_DIMENSION_GEOMETRIES", "NO");  // pas de simple contact
        
        GDALDatasetUniquePtr temporary;
        OGRLayer* clipped = result;
        if (wkbFlatten(a->GetGeomType()) == wkbMultiPoint) {
            // GEOS peut renvoyer un Point seul. GDAL 3.8 ne le convertit pas
            // en MultiPoint pendant Intersection, donc on le convertit à l'écriture.
            GDALDriver* memory = GetGDALDriverManager()->GetDriverByName("Memory");
            if (!memory) throw Error("Pilote mémoire indisponible");
            temporary.reset(memory->Create("", 0, 0, 0, GDT_Unknown, nullptr));
            if (!temporary) throw Error("Création du jeu de données temporaire impossible");
            clipped = temporary->CreateLayer("intersection", a->GetSpatialRef(), a->GetGeomType());
            if (!clipped) throw Error("Création de la couche temporaire impossible");
        }

        // Calcul de l'intersection
        CPLErrorReset();
        if (a->Intersection(b, clipped, options.List()) != OGRERR_NONE) {
            throw Error("Intersection impossible : " + lastGdalError("erreur GDAL/GEOS"));
        }
        if (clipped->GetFeatureCount(TRUE) == 0) {
            throw Error("Les deux couches ne se croisent pas : résultat vide");
        }
        if (temporary) writeMultiPoints(*clipped, *result);
        if (out->FlushCache() != CE_None) throw Error("Écriture impossible : " + outPath);
    } catch (...) {
        for (const char* ext : kParts) {
            std::error_code ignored;
            fs::remove(fs::path(outPath).replace_extension(ext), ignored);
        }
        throw;
    }
}

}  // namespace geoback
