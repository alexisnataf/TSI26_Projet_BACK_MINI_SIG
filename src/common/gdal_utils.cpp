#include "common/gdal_utils.h"

#include <cpl_error.h>
#include <cpl_string.h>
#include <gdal_utils.h>

#include <mutex>

namespace geoback {

void ensureGdalRegistered() {
    // call_once : GDALAllRegister est coûteux et ne doit pas être répété.
    static std::once_flag once;
    std::call_once(once, [] { GDALAllRegister(); });
}

std::string lastGdalError(const std::string& fallback) {
    const char* message = CPLGetLastErrorMsg();
    return (message && *message) ? std::string(message) : fallback;
}

GDALDatasetUniquePtr openVectorDataset(const std::string& path) {
    ensureGdalRegistered();
    CPLErrorReset();  // pour que lastGdalError parle de cette ouverture-ci
    return GDALDatasetUniquePtr(GDALDataset::Open(path.c_str(), GDAL_OF_VECTOR | GDAL_OF_READONLY));
}

GDALDatasetUniquePtr translateVectorToMemory(GDALDataset& input, CPLStringList& args) {
    CPLErrorReset();
    GDALVectorTranslateOptions* options = GDALVectorTranslateOptionsNew(args.List(), nullptr);
    if (!options) return nullptr;

    GDALDatasetH inputHandle = GDALDataset::ToHandle(&input);
    GDALDatasetH output = GDALVectorTranslate("", nullptr, 1, &inputHandle, options, nullptr);
    GDALVectorTranslateOptionsFree(options);
    return GDALDatasetUniquePtr(GDALDataset::FromHandle(output));
}

}  // namespace geoback
