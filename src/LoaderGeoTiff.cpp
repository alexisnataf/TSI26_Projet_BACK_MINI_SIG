#include <gdal_priv.h>
#include <errno.h>
#include <iostream>
#include <typeinfo>
#include <cpl_string.h>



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
    poBand->RasterIO(GF_Read, //Mode lecture ou écriture
                    0,40000, // Offset en X et en Y pour le début de la lecture
                    nXSize,1, // Taille en X et en Y pour la lecture
                    pafScanline, // Memory buffer the data is read into or written from 
                    nXSize,1, // Taille du buffer en X et en Y
                    GDT_Float32, // Type de données dans le buffer
                    0,0); // Normalement 0, servent à controler l'accès aux données du buffer
    
    //////////////////////Tentative infructueuses de vérifier que les données lues sont correctes////////////////////
    std::cout<<"pafScanline :\n"<<*pafScanline<<"\n";
    int zero =0;
    int non_zero=0;
    for (int i=0;i<10;i++){
        std::cout<<"Le pointeur est "<<(&pafScanline+i)<<"\n";
        std::cout<<"La valeur à ce pointeur est : "<<*(pafScanline+i)<<"\n";
    }
    for (int i=0;i<nXSize;i++){
        //std::cout<<"pafScanline :\n"<<*(pafScanline+i)<<"\n";
        if(*(pafScanline+i)){zero+=1;}
        else{non_zero+=1;}
    }
    std::cout<<"Il y a "<<zero<<" zeros et "<<non_zero<<" non zeros dans pafScanline\n";
    std::cout << typeid(pafScanline).name() << "\n";

    //////////////////////Tentative d'écrire un nouveau fichier avec les données lues/////////////////////////////
    ////Vérifie les méthodes de création gérées par le driver de geotiff
    const char *pszFormat = "GTiff";
    GDALDriver *poDriver;
    char **papszMetaData;
    poDriver = GetGDALDriverManager()->GetDriverByName(pszFormat);
    if (poDriver == NULL)
        exit(1);
    papszMetaData = poDriver->GetMetadata();
    if (CSLFetchBoolean(papszMetaData,GDAL_DCAP_CREATE,FALSE))
        printf("Driver %s supports Create() method.\n",pszFormat);
    if (CSLFetchBoolean(papszMetaData,GDAL_DCAP_CREATECOPY,FALSE))
        printf("Driver %s supports CreateCopy() method.\n",pszFormat);
    
    return poDataset;
}
