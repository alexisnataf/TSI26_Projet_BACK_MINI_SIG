#include "geoback/wfs.hpp"
#include <gdal_priv.h>
#include <ogrsf_frmts.h>
#include <iostream>
#include <ogr_spatialref.h>

namespace geoback {

std::vector<std::string> getWfsLayers(const std::string& url)
{
    std::vector<std::string> names;
    GDALAllRegister();

    // "WFS:" tells GDAL to use its WFS driver (vector data)
    std::string request = "WFS:" + url;
    GDALDataset* dataset = (GDALDataset*) GDALOpenEx(request.c_str(), GDAL_OF_VECTOR,
                                                     nullptr, nullptr, nullptr);
    if (dataset == nullptr) {
        std::cerr << "Could not connect to the WFS server: " << url << std::endl;
        return names;
    }

    // each WFS feature type is a layer for GDAL
    for (int i = 0; i < dataset->GetLayerCount(); i++) {
        OGRLayer* layer = dataset->GetLayer(i);
        names.push_back(layer->GetName());
    }

    GDALClose(dataset);
    return names;
}

// adds the points of a line (or a polygon outline) to the feature
static void addLine(const OGRLineString* line, WfsFeature& feature)
{
    std::vector<Point2D> part;
    for (int i = 0; i < line->getNumPoints(); i++) {
        part.push_back({line->getX(i), line->getY(i)});
    }
    feature.parts.push_back(part);
}

// converts an OGR geometry into our simple format
static void addGeometry(const OGRGeometry* geom, WfsFeature& feature)
{
    switch (wkbFlatten(geom->getGeometryType())) {
    case wkbPoint: {
        const OGRPoint* p = geom->toPoint();
        feature.parts.push_back({{p->getX(), p->getY()}});
        break;
    }
    case wkbLineString:
        addLine(geom->toLineString(), feature);
        break;
    case wkbPolygon:
        addLine(geom->toPolygon()->getExteriorRing(), feature); // outline only, holes ignored
        break;
    case wkbMultiPoint:
    case wkbMultiLineString:
    case wkbMultiPolygon:
    case wkbGeometryCollection: {
        const OGRGeometryCollection* collection = geom->toGeometryCollection();
        for (int i = 0; i < collection->getNumGeometries(); i++) {
            addGeometry(collection->getGeometryRef(i), feature);
        }
        break;
    }
    default:
        break;
    }
}

std::vector<WfsFeature> getWfsFeatures(const std::string& url, const std::string& layerName,
                                       double minX, double minY, double maxX, double maxY)
{
    std::vector<WfsFeature> features;
    GDALAllRegister();

    std::string request = "WFS:" + url;
    GDALDataset* dataset = (GDALDataset*) GDALOpenEx(request.c_str(), GDAL_OF_VECTOR,
                                                     nullptr, nullptr, nullptr);
    if (dataset == nullptr) {
        std::cerr << "Could not connect to the WFS server: " << url << std::endl;
        return features;
    }

    OGRLayer* layer = dataset->GetLayerByName(layerName.c_str());
    if (layer == nullptr) {
        std::cerr << "Layer not found: " << layerName << std::endl;
        GDALClose(dataset);
        return features;
    }

    // Lambert-93 (our project) and the system of the server
    OGRSpatialReference lambert93;
    lambert93.importFromEPSG(2154);
    lambert93.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);

    OGRSpatialReference serverSrs(*layer->GetSpatialRef());
    serverSrs.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);

    OGRCoordinateTransformation* toServer = OGRCreateCoordinateTransformation(&lambert93, &serverSrs);
    OGRCoordinateTransformation* toLambert = OGRCreateCoordinateTransformation(&serverSrs, &lambert93);

    // convert our area into the system of the server, then keep only objects inside it
    double xs[2] = {minX, maxX};
    double ys[2] = {minY, maxY};
    toServer->Transform(2, xs, ys);
    layer->SetSpatialFilterRect(xs[0], ys[0], xs[1], ys[1]);

    layer->ResetReading();
    OGRFeature* ogrFeature;
    while ((ogrFeature = layer->GetNextFeature()) != nullptr) {
        WfsFeature feature;

        // attributes
        for (int i = 0; i < ogrFeature->GetFieldCount(); i++) {
            std::string name = ogrFeature->GetFieldDefnRef(i)->GetNameRef();
            feature.attributes[name] = ogrFeature->GetFieldAsString(i);
        }

        // geometry, converted to Lambert-93
        OGRGeometry* geom = ogrFeature->GetGeometryRef();
        if (geom != nullptr) {
            geom->transform(toLambert);
            // MultiSurface / CurvePolygon -> MultiPolygon / Polygon
            OGRGeometry* simpleGeom = geom->getLinearGeometry();
            addGeometry(simpleGeom, feature);
            delete simpleGeom;
        }

        features.push_back(feature);
        OGRFeature::DestroyFeature(ogrFeature);
    }

    OCTDestroyCoordinateTransformation(toServer);
    OCTDestroyCoordinateTransformation(toLambert);
    GDALClose(dataset);
    return features;
}

}