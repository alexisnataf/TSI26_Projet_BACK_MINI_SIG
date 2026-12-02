#include <gdal_priv.h>
#include <errno.h>


GDALDatasetUniquePtr LoaderGeoTiff(const std::string file)
{
    // Lit le fichierGeoTiff à l'adresse fournie et renvoie un pointeur vers un GDALDataset contenant le fichier ouvert

    /////////////////Lecture du fichier GeoTiff/////////////////////


    const char* pszFilename = file.c_str();
    GDALDatasetUniquePtr poDataset;
    GDALAllRegister();
    const GDALAccess eAccess = GA_ReadOnly;
    poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));
    if (!poDataset)
    {
        //handle error
    }

    return poDataset;
}
