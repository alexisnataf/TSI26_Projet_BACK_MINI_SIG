#include <gdal_priv.h>
#include <errno.h>


int LoaderGeoTiff(int argc, const std::string file)
{
    if (argc != 2){
        return EINVAL;
    }
    const char* pszFilename = file.c_str();

    GDALDatasetUniquePtr poDataset;
    GDALAllRegister();
    const GDALAccess eAccess = GA_ReadOnly;
    poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));
    if (!poDataset)
    {
        //handle error
    }
    return 0;
}
