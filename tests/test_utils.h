#pragma once

// Outils communs aux tests : vérifications simples et création des shapefiles
// de test à partir des CSV en WKT de data/ (aucun binaire dans Git).
#include <gdal_priv.h>
#include <gdal_utils.h>

#include <cmath>
#include <filesystem>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>

namespace testutils {

inline int failures = 0;

// Pas de framework de test : une vérification affiche OK / ÉCHEC et compte les échecs.
#define CHECK(condition)                                                          \
    do {                                                                          \
        if (condition) {                                                          \
            std::cout << "[ OK ]  " << #condition << '\n';                        \
        } else {                                                                  \
            std::cout << "[ÉCHEC] " << #condition << "  (" << __FILE__ << ':'     \
                      << __LINE__ << ")\n";                                       \
            ++testutils::failures;                                                \
        }                                                                         \
    } while (0)

// Vérifie que l'expression lance bien l'exception attendue.
#define CHECK_THROWS(expression, ExceptionType)                                   \
    do {                                                                          \
        bool thrown_ = false;                                                     \
        try {                                                                     \
            (void)(expression);                                                   \
        } catch (const ExceptionType&) {                                          \
            thrown_ = true;                                                       \
        } catch (...) {                                                           \
        }                                                                         \
        CHECK(thrown_ && "lance " #ExceptionType ": " #expression);               \
    } while (0)

inline bool near(double a, double b, double tolerance = 1e-3) {
    return std::fabs(a - b) <= tolerance;
}

inline std::string dataPath(const std::string& name) {
    return std::string(GEOBACK_TEST_DATA_DIR) + "/" + name;
}

// Dossier temporaire propre à cette exécution, supprimé à la fin du test.
class TempDir {
public:
    TempDir() {
        std::random_device random;
        path_ = std::filesystem::temp_directory_path() /
                ("geoback_test_" + std::to_string(random()));
        std::filesystem::create_directories(path_);
    }
    ~TempDir() {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }
    std::string file(const std::string& name) const { return (path_ / name).string(); }

private:
    std::filesystem::path path_;
};

// Équivalent de :
//   ogr2ogr -f "ESRI Shapefile" -a_srs EPSG:2154 -nlt <type> -oo KEEP_GEOM_COLUMNS=NO
//           -oo AUTODETECT_TYPE=YES -lco ENCODING=UTF-8 <shp> <csv>
inline void csvToShapefile(const std::string& csv, const std::string& shp,
                           const std::string& geometryType, const char* crs = "EPSG:2154") {
    GDALAllRegister();
    // KEEP_GEOM_COLUMNS=NO : la colonne WKT n'est pas un attribut ;
    // AUTODETECT_TYPE=YES : les colonnes numériques (surface) deviennent des entiers.
    const char* openOptions[] = {"KEEP_GEOM_COLUMNS=NO", "AUTODETECT_TYPE=YES", nullptr};
    GDALDatasetH source = GDALOpenEx(csv.c_str(), GDAL_OF_VECTOR, nullptr, openOptions, nullptr);
    if (!source) throw std::runtime_error("CSV de test illisible : " + csv);

    const char* args[] = {"-f", "ESRI Shapefile", "-a_srs", crs, "-nlt",
                          geometryType.c_str(), "-lco", "ENCODING=UTF-8", nullptr};
    GDALVectorTranslateOptions* options =
        GDALVectorTranslateOptionsNew(const_cast<char**>(args), nullptr);
    int usageError = 0;
    GDALDatasetH result = GDALVectorTranslate(shp.c_str(), nullptr, 1, &source, options, &usageError);
    GDALVectorTranslateOptionsFree(options);
    GDALClose(source);
    if (!result) throw std::runtime_error("Conversion en shapefile impossible : " + csv);
    GDALClose(result);  // écrit le fichier sur le disque
}

// Fichiers de test usuels, créés dans `dir`.
struct TestFiles {
    std::string points, lines, polygons, empty;

    explicit TestFiles(const TempDir& dir)
        : points(dir.file("points.shp")),
          lines(dir.file("lines.shp")),
          polygons(dir.file("polygons.shp")),
          empty(dir.file("empty.shp")) {
        csvToShapefile(dataPath("points.csv"), points, "MULTIPOINT");
        csvToShapefile(dataPath("lines.csv"), lines, "MULTILINESTRING");
        csvToShapefile(dataPath("polygons.csv"), polygons, "MULTIPOLYGON");
        csvToShapefile(dataPath("empty.csv"), empty, "POINT");
    }
};

inline int summary() {
    std::cout << (failures == 0 ? "\nTOUT OK\n" : "\nÉCHECS : " + std::to_string(failures) + "\n");
    return failures == 0 ? 0 : 1;
}

}  // namespace testutils
