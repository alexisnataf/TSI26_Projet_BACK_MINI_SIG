#include <gdal_priv.h>
#include <errno.h>
#include <iostream>
#include <typeinfo>
#include <cpl_string.h>
#include "geoback/LoaderGeoTiff.h"

void LoaderGeoTiff::load(std::string file_path){
    /////////////////Opening the file/////////////////////


    const char* pszFilename = file_path.c_str();
    GDALDatasetUniquePtr poDataset;
    GDALAllRegister();
    const GDALAccess eAccess = GA_ReadOnly;
    poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));
    if (!poDataset)
    {
        //handle error
    }

    layer_count=poDataset->GetRasterCount();
    projection_ref=poDataset->GetProjectionRef();
    std::cout<<projection_ref<<"\n";
    width = poDataset->GetRasterXSize();
    height = poDataset->GetRasterYSize();
    file=file_path;
    GDALClose(&poDataset);

}

float *LoaderGeoTiff::BufferRasterLayer(int layer_index){
    const char* pszFilename = file.c_str();
    GDALDatasetUniquePtr poDataset;
    GDALAllRegister();
    const GDALAccess eAccess = GA_ReadOnly;
    poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));
    //std::cout<<"Début fonction\n";
    GDALRasterBand *poBand;
    //std::cout<<"Variable Band créée\n";
    poBand = poDataset->GetRasterBand(layer_index);
    //std::cout<<"Bande récupérée\n";
    GDALDataType datatype = poBand->GetRasterDataType();
    //std::cout<<"Type de la bande récupéré\n";
    //float *pafScanline = new ;
    int x=width;
    int y=height;
    //std::cout<<"Création pafScanline\n";
    //float* pafScanline = new (float);
    float *pafScanline= (float*) CPLMalloc(sizeof(float)*x*y);
    //std::cout<<"pafScanline créé\n";
    poBand->RasterIO(GF_Read, //Mode lecture ou écriture
                     0,0, // Offset en X et en Y pour le début de la lecture
                     x,y, // Taille en X et en Y pour la lecture
                     pafScanline, // Memory buffer the data is read into or written from
                     x,y, // Taille du buffer en X et en Y
                     datatype, // Type de données dans le buffer
                     0,0); // Normalement 0, servent à controler l'accès aux données du buffer
    //std::cout<<"Donnée lue\n";
    //GDALClose(&poDataset);
    //std::cout<<"Sortie fonction\n";
    return pafScanline;
}

int LoaderGeoTiff::GetWidth(){
    return width;
}

int LoaderGeoTiff::GetHeight(){
    return height;
}

int LoaderGeoTiff::GetLayerCount(){
    return layer_count;
}

const char* LoaderGeoTiff::GetProjectionRef(){
    return projection_ref;
}



// GDALDatasetUniquePtr LoaderGeoTiff(const std::string file)
// {
//     // Lit le fichierGeoTiff à l'adresse fournie et renvoie un pointeur vers un GDALDataset contenant le fichier ouvert

//     /////////////////Opening the file/////////////////////


//     const char* pszFilename = file.c_str();
//     GDALDatasetUniquePtr poDataset;
//     GDALAllRegister();
//     const GDALAccess eAccess = GA_ReadOnly;
//     poDataset = GDALDatasetUniquePtr(GDALDataset::FromHandle(GDALOpen( pszFilename, eAccess)));
//     if (!poDataset)
//     {
//         //handle error
//     }
    

//     //////////////////Fetching a Raster Band////////////////////////////
//     GDALRasterBand *poBand;
//     int nBlockXSize, nBlockYSize;
//     int bGotMin, bGotMax;
//     double adfMinMax[2];
//     poBand = poDataset->GetRasterBand(2);
//     poBand->GetBlockSize(&nBlockXSize,&nBlockYSize);
//     printf("Block=%dx%d Type=%s, ColorInterp=%s\n",
//            nBlockXSize,nBlockYSize,
//            GDALGetDataTypeName(poBand->GetRasterDataType()),
//            GDALGetColorInterpretationName(
//                poBand->GetColorInterpretation()));
//     adfMinMax[0]=poBand->GetMinimum(&bGotMin);
//     adfMinMax[1]=poBand->GetMaximum(&bGotMax);
//     if (!(bGotMin && bGotMax))
//         GDALComputeRasterMinMax((GDALRasterBandH)poBand, TRUE, adfMinMax);
//     printf("Min=%.3fd, Max=%.3f\n",adfMinMax[0],adfMinMax[1]);
//     if (poBand->GetOverviewCount()>0)
//         printf("Band has %d overviews.\n",poBand->GetOverviewCount());
//     if (poBand->GetColorTable()!= NULL)
//         printf("Band has a color table with %d entries.\n",
//                poBand->GetColorTable()->GetColorEntryCount());

//     /////////////////Reading Raster Data////////////////////////////////

//     float *pafScanline;
//     int nXSize=poBand->GetXSize();
//     int x=127;
//     int y=193;
//     pafScanline = (float*) CPLMalloc(sizeof(float)*x*y);
//     poBand->RasterIO(GF_Read, //Mode lecture ou écriture
//                     0,0, // Offset en X et en Y pour le début de la lecture
//                     x,y, // Taille en X et en Y pour la lecture
//                     pafScanline, // Memory buffer the data is read into or written from 
//                     x,y, // Taille du buffer en X et en Y
//                     GDT_Float32, // Type de données dans le buffer
//                     0,0); // Normalement 0, servent à controler l'accès aux données du buffer
    
//     //////////////////////Tentative infructueuses de vérifier que les données lues sont correctes////////////////////
//     // std::cout<<"pafScanline :\n"<<*pafScanline<<"\n";
//     // int zero =0;
//     // int non_zero=0;
//     // // for (int i=0;i<10;i++){
//     // //     std::cout<<"Le pointeur est "<<(&pafScanline+i)<<"\n";
//     // //     std::cout<<"La valeur à ce pointeur est : "<<*(pafScanline+i)<<"\n";
//     // // }
//     // for (int i=0;i<x*y;i++){
//     //     std::cout<<"pafScanline :\n"<<*(pafScanline+i)<<"\n";
//     //     if(*(pafScanline+i)){zero+=1;}
//     //     else{non_zero+=1;}
//     // }
//     // std::cout<<"Il y a "<<zero<<" zeros et "<<non_zero<<" non zeros dans pafScanline\n";
//     // std::cout << typeid(pafScanline).name() << "\n";

//     //////////////////////Tentative d'écrire un nouveau fichier avec les données lues/////////////////////////////
//     ////Vérifie les méthodes de création gérées par le driver de geotiff
//     const char *pszFormat = "GTiff";
//     GDALDriver *poDriver;
//     char **papszMetaData;
//     poDriver = GetGDALDriverManager()->GetDriverByName(pszFormat);
//     if (poDriver == NULL)
//         exit(1);
//     papszMetaData = poDriver->GetMetadata();
//     if (CSLFetchBoolean(papszMetaData,GDAL_DCAP_CREATE,FALSE))
//         printf("Driver %s supports Create() method.\n",pszFormat);
//     if (CSLFetchBoolean(papszMetaData,GDAL_DCAP_CREATECOPY,FALSE))
//         printf("Driver %s supports CreateCopy() method.\n",pszFormat);
    
//     ///////Crée un nouveau fichier geotiff
//     GDALDataset *poDstDS;
//     char **papszOptions = NULL;
//     std::string outputfile = "/home/formation/Documents/projet_decembre/TSI26_Projet_BACK_MINI_SIG/tests/geoTiff/test3.tif";
//     poDstDS = poDriver->Create(outputfile.c_str(),x,y,1,GDT_Float32,papszOptions);
//     double adfGeoTransform[6]={444720,30,0,3751320,0,-30};
//     OGRSpatialReference oSRS;
//     char *pszSRS_WKT = NULL;
//     GDALRasterBand *poBand2;
//     GByte abyRaster[512*512];
//     poDstDS->SetGeoTransform(adfGeoTransform);
//     oSRS.SetUTM(11,TRUE);
//     oSRS.SetWellKnownGeogCS("NAD27");
//     oSRS.exportToWkt(&pszSRS_WKT);
//     poDstDS->SetProjection(pszSRS_WKT);
//     CPLFree(pszSRS_WKT);
//     poBand2 = poDstDS->GetRasterBand(1);
//     //poBand2->RasterIO(GF_Write,0,0,512,512,abyRaster,512,512,GDT_Int8,0,0);
//     poBand2->RasterIO(GF_Write,0,0,x,y,pafScanline,x,y,GDT_Float32,0,0);
//     GDALClose((GDALDatasetH)poDstDS);



//     return poDataset;
// }
