#include <gdal_priv.h>
#include <errno.h>



GDALDatasetUniquePtr LoaderGeoTiff(const std::string file)
{
    // Lit le fichierGeoTiff à l'adresse fournie et renvoie un pointeur vers un GDALDataset contenant le fichier ouvert

    /////////////////Opening the file/////////////////////


    const char* pszFilename = file.c_str();
    GDALDatasetUniquePtr poDataset;
    GDALAllRegister();
    const GDALAccess eAccess = GA_ReadOnly;
    poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));
    if (!poDataset)
    {
        //handle error
    }
    

    //////////////////Fetching a Raster Band////////////////////////////
    GDALRasterBand *poBand;
    int nBlockXSize, nBlockYSize;
    int bGotMin, bGotMax;
    double adfMinMax[2];
    poBand = poDataset->GetRasterBand(1);
    poBand->GetBlockSize(&nBlockXSize,&nBlockYSize);
    printf("Block=%dx%d Type=%s, ColorInterp=%s\n",
           nBlockXSize,nBlockYSize,
           GDALGetDataTypeName(poBand->GetRasterDataType()),
           GDALGetColorInterpretationName(
               poBand->GetColorInterpretation()));
    adfMinMax[0]=poBand->GetMinimum(&bGotMin);
    adfMinMax[1]=poBand->GetMaximum(&bGotMax);
    if (!(bGotMin && bGotMax))
        GDALComputeRasterMinMax((GDALRasterBandH)poBand, TRUE, adfMinMax);
    printf("Min=%.3fd, Max=%.3f\n",adfMinMax[0],adfMinMax[1]);
    if (poBand->GetOverviewCount()>0)
        printf("Band has %d overviews.\n",poBand->GetOverviewCount());
    if (poBand->GetColorTable()!= NULL)
        printf("Band has a color table with %d entries.\n",
               poBand->GetColorTable()->GetColorEntryCount());

    /////////////////Reading Raster Data////////////////////////////////

    float *pafScanline;
    int nXSize=poBand->GetXSize();
    pafScanline = (float*) CPLMalloc(sizeof(float)*nXSize);
    poBand->RasterIO(GF_Read,0,0,nXSize,1,pafScanline,nXSize,1,GDT_Float32,0,0);


    return poDataset;
}
