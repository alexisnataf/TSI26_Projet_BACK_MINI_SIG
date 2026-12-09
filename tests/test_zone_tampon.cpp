#include "geoback/zoneTampon.h"

#include <gdal_priv.h>
#include <ogrsf_frmts.h>

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

GDALDatasetUniquePtr openVector(const std::string& path) {
    GDALDatasetUniquePtr dataset(
        GDALDataset::Open(path.c_str(), GDAL_OF_VECTOR));
    require(dataset != nullptr, "Impossible d'ouvrir le shapefile : " + path);
    return dataset;
}

bool sameCrs(const OGRSpatialReference* lhs, const OGRSpatialReference* rhs) {
    if (lhs == nullptr || rhs == nullptr) {
        return lhs == rhs;
    }
    return lhs->IsSame(rhs);
}

void verifyOutput(const std::string& inputPath, const std::string& outputPath) {
    auto input = openVector(inputPath);
    auto output = openVector(outputPath);

    OGRLayer* inputLayer = input->GetLayer(0);
    OGRLayer* outputLayer = output->GetLayer(0);
    require(inputLayer != nullptr, "Le shapefile d'entrée n'a pas de couche.");
    require(outputLayer != nullptr, "Le shapefile de sortie n'a pas de couche.");

    OGREnvelope inputExtent;
    OGREnvelope outputExtent;
    require(inputLayer->GetExtent(&inputExtent, TRUE) == OGRERR_NONE,
            "Impossible de lire l'emprise du shapefile d'entrée.");
    require(outputLayer->GetExtent(&outputExtent, TRUE) == OGRERR_NONE,
            "Impossible de lire l'emprise du shapefile de sortie.");

    require(sameCrs(inputLayer->GetSpatialRef(), outputLayer->GetSpatialRef()),
            "Le système de coordonnées de sortie diffère de celui d'entrée.");

    OGRFeatureDefn* inputDefinition = inputLayer->GetLayerDefn();
    OGRFeatureDefn* outputDefinition = outputLayer->GetLayerDefn();
    const int fieldCount = inputDefinition->GetFieldCount();
    require(outputDefinition->GetFieldCount() == fieldCount,
            "Le nombre de champs attributaires a changé.");

    std::vector<std::vector<std::string>> expectedAttributes;
    inputLayer->ResetReading();
    while (OGRFeature* rawFeature = inputLayer->GetNextFeature()) {
        OGRFeatureUniquePtr feature(rawFeature);
        const OGRGeometry* geometry = feature->GetGeometryRef();
        if (geometry != nullptr && !geometry->IsEmpty()) {
            std::vector<std::string> row;
            row.reserve(static_cast<std::size_t>(fieldCount));
            for (int field = 0; field < fieldCount; ++field) {
                row.emplace_back(feature->IsFieldSetAndNotNull(field)
                                     ? feature->GetFieldAsString(field)
                                     : "");
            }
            expectedAttributes.push_back(std::move(row));
        }
    }

    GIntBig actualFeatures = 0;
    outputLayer->ResetReading();
    while (OGRFeature* rawFeature = outputLayer->GetNextFeature()) {
        OGRFeatureUniquePtr feature(rawFeature);
        const OGRGeometry* geometry = feature->GetGeometryRef();
        require(geometry != nullptr && !geometry->IsEmpty(),
                "Une entité de sortie n'a pas de géométrie.");
        require(geometry->getDimension() == 2,
                "Une géométrie de sortie n'est pas polygonale.");
        require(actualFeatures < static_cast<GIntBig>(expectedAttributes.size()),
                "Le shapefile de sortie contient trop d'entités.");
        for (int field = 0; field < fieldCount; ++field) {
            const std::string actualValue = feature->IsFieldSetAndNotNull(field)
                                                ? feature->GetFieldAsString(field)
                                                : "";
            require(actualValue ==
                        expectedAttributes[static_cast<std::size_t>(actualFeatures)]
                                          [static_cast<std::size_t>(field)],
                    "Un attribut n'a pas été conservé pour l'entité " +
                        std::to_string(actualFeatures) + ".");
        }
        ++actualFeatures;
    }
    require(actualFeatures == static_cast<GIntBig>(expectedAttributes.size()),
            "Le nombre d'entités a changé : entrée=" +
                std::to_string(expectedAttributes.size()) + ", sortie=" +
                std::to_string(actualFeatures) + ".");

    constexpr double tolerance = 1e-6;
    require(outputExtent.MinX < inputExtent.MinX - tolerance &&
                outputExtent.MinY < inputExtent.MinY - tolerance &&
                outputExtent.MaxX > inputExtent.MaxX + tolerance &&
                outputExtent.MaxY > inputExtent.MaxY + tolerance,
            "L'emprise n'a pas grandi dans les quatre directions : le tampon "
            "semble absent ou trop petit.");

    std::cout << "Test réussi : " << actualFeatures
              << " géométries tamponnées, attributs et CRS conservés, emprise agrandie.\n";
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "Usage : test_zone_tampon entree.shp distance sortie.shp\n"
                  << "Exemple : test_zone_tampon "
                     "/home/formation/Téléchargements/espaces_verts/espaces_verts.shp "
                     "100 "
                     "/tmp/espaces_verts_tampon.shp\n";
        return 2;
    }

    try {
        GDALAllRegister();
        const std::string inputPath = argv[1];
        char* parseEnd = nullptr;
        const double distance = std::strtod(argv[2], &parseEnd);
        require(parseEnd != argv[2] && *parseEnd == '\0' &&
                    std::isfinite(distance) && distance > 0.0,
                "La distance doit être un nombre strictement positif.");
        const std::string outputPath = argv[3];

        geoback::ZoneTampon operation;
        operation.compute(geoback::SourceDescriptor::file(inputPath), distance,
                          outputPath);
        verifyOutput(inputPath, outputPath);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Échec du test : " << error.what() << '\n';
        return 1;
    }
}
