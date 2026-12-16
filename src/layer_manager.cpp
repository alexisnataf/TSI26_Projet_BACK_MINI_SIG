#include "geoback/layer_manager.h"
#include "sources/wfs_source.h"
#include "sources/wms_source.h"
#include "sources/wmts_source.h"
#include "citygml/citygml_loader.h"
#include "citygml/citygml_intersection.h"
#include "registry/layer_registry.h"
#include "vector/vector_exporter.h"
#include "vector/vector_loader.h"
#include "vector/extrusion.h"
#include "terrain/terrain_mesh.h"
#include "geoback/intersection.h"
#include "geoback/vecteurRectangleEmprise.h"
#include "geoback/rasterAspect.h"
#include "GeoTiff/LoaderGeoTiff.h"

#include <filesystem>
#include <utility>
#include <iostream>
#include <fstream>
#include <type_traits>

namespace geoback {

namespace {

// Nom affiché : la couche demandée, sinon le nom du fichier sans extension.
std::string displayName(const SourceDescriptor& source) {
    if (!source.layerName.empty()) return source.layerName;
    const std::string stem = std::filesystem::path(source.location).stem().string();
    return stem.empty() ? source.location : stem;
}

// Sorte de géométrie d'après les maillages remplis : c'est exactement ce que le
// frontend aura à dessiner.
GeometryType geometryTypeOf(const VectorData& data) {
    const int kinds = (data.points.empty() ? 0 : 1) + (data.lines.empty() ? 0 : 1) +
                      (data.polygons.empty() ? 0 : 1);
    if (kinds == 0) return GeometryType::None;
    if (kinds > 1) return GeometryType::Mixed;
    if (!data.points.empty()) return GeometryType::Point;
    if (!data.lines.empty()) return GeometryType::Line;
    return GeometryType::Polygon;
}

}  // namespace

class LayerManager::Impl {
public:
    LayerRegistry registry;
    LayerListener listener;

    void emit(LayerEventType type, LayerId id) const {
        if (listener) listener(LayerEvent{type, id});
    }
};

LayerManager::LayerManager() : impl_(std::make_unique<Impl>()) {}
LayerManager::~LayerManager() = default;
LayerManager::LayerManager(LayerManager&&) noexcept = default;
LayerManager& LayerManager::operator=(LayerManager&&) noexcept = default;

void LayerManager::setListener(LayerListener listener) {
    impl_->listener = std::move(listener);
}

LayerId LayerManager::importLayer(const std::string& path) {
    return importLayer(SourceDescriptor::file(path));
}

LayerId LayerManager::importLayer(const SourceDescriptor& source) {
    // Tout est lu AVANT de toucher au registre : un échec ne laisse aucune trace.
    LayerEntry entry;

    if (source.type == SourceType::Wms || source.type == SourceType::Wmts) {
        // Couche raster : une image (WMS et WMTS donnent le même format)
        entry.raster = source.type == SourceType::Wms ? loadWms(source) : loadWmts(source);
        entry.info.kind = LayerKind::Raster;
        entry.info.crsWkt = entry.raster.crsWkt;
        for (int i = 0; i < 4; ++i) entry.info.extent[i] = entry.raster.extent[i];
        entry.info.featureCount = 0;
    } else if (source.type == SourceType::GeoTiffFile){
        entry.raster = LoaderGeoTiff().load(source.location);
        entry.info.kind = LayerKind::Raster;
        entry.info.crsWkt = entry.raster.crsWkt;
        for (int i = 0; i < 4; ++i) entry.info.extent[i] = entry.raster.extent[i];
        entry.info.featureCount = 0;
    }else {
        // Couche vectorielle : fichier ou WFS
        if (source.type == SourceType::Wfs) {
            entry.vector = loadWfs(source);
        }
        else if (isCityGmlFile(source.location)){
            // CityGML : lecteur dédié (bâtiments 3D), pas le pilote GML de GDAL
            entry.vector = loadCityGml(source.location);
        }
        else {
            entry.vector = VectorLoader().load(source.location, source.layerName);
        }
        entry.info.kind = LayerKind::Vector;
        entry.info.geometryType = geometryTypeOf(entry.vector);
        entry.info.crsWkt = entry.vector.crsWkt;
        for (int i = 0; i < 4; ++i) entry.info.extent[i] = entry.vector.extent[i];
        entry.info.featureCount = entry.vector.table.rows.size();
    }

    entry.info.name = displayName(source);
    entry.info.source = source;

    const LayerId id = impl_->registry.add(std::move(entry));
    impl_->emit(LayerEventType::Added, id);
    return id;
}

void LayerManager::removeLayer(LayerId id) {
    impl_->registry.remove(id);  // LayerNotFound si inconnu (et rien n'est émis)
    // Émis après la suppression : le frontend peut libérer ses buffers sans risque.
    impl_->emit(LayerEventType::Removed, id);
}

std::vector<LayerInfo> LayerManager::listLayers() const {
    return impl_->registry.list();
}

LayerInfo LayerManager::getLayerInfo(LayerId id) const {
    return impl_->registry.get(id).info;
}

const VectorData& LayerManager::getVectorData(LayerId id) const {
    return impl_->registry.get(id).vector;
}

void LayerManager::exportLayer(LayerId id, const std::string& outPath) const {
    const LayerEntry& entry = impl_->registry.get(id);  // LayerNotFound si inconnu
    if (entry.info.kind != LayerKind::Vector) {
        throw ExportError("Seules les couches vectorielles s'exportent en shapefile");
    }
    if (entry.info.source.type == SourceType::File && isCityGmlFile(entry.info.source.location)) {
        // L'export relit la source avec le pilote GML de GDAL, qui ne voit pas les mêmes objets.
        throw ExportError("L'export en shapefile d'une couche CityGML n'est pas géré"); 
    }
    VectorExporter::exportShapefile(entry.info.source, entry.vector.table, outPath);
}

const RasterData& LayerManager::getRasterData(LayerId id) const {
    const LayerEntry& entry = impl_->registry.get(id);  // LayerNotFound si inconnu
    if (entry.info.kind != LayerKind::Raster) {
        throw Error("La couche " + std::to_string(id) + " n'est pas un raster");
    }
    return entry.raster;
}

LayerId LayerManager::intersectLayers(LayerId inputId, LayerId maskId,
                                      const std::string& outPath) {
    const LayerInfo input = getLayerInfo(inputId);  // LayerNotFound si inconnu
    const LayerInfo mask = getLayerInfo(maskId);
    for (const LayerInfo* info : {&input, &mask}) {
        if (info->kind != LayerKind::Vector || info->source.type != SourceType::File) {
            throw Error("Intersection : seules les couches vectorielles issues d'un fichier sont gérées");
        }
    }
    Intersection().compute(input.source, mask.source, outPath);
    return importLayer(outPath);  // le résultat devient une couche, événement Added
}

CityBuildingMesh LayerManager::intersectCityGmlWithShapefile(
    LayerId cityGmlId, LayerId maskId, const std::string& outPath) const {
    const LayerEntry& cityGml = impl_->registry.get(cityGmlId);
    const LayerEntry& mask = impl_->registry.get(maskId);
    if (cityGml.info.kind != LayerKind::Vector ||
        cityGml.info.source.type != SourceType::File ||
        !isCityGmlFile(cityGml.info.source.location)) {
        throw Error("Intersection CityGML : la première couche doit être un fichier CityGML");
    }
    if (mask.info.kind != LayerKind::Vector || mask.info.source.type != SourceType::File) {
        throw Error("Intersection CityGML : le masque doit être un fichier vectoriel local");
    }
    return intersectionGMLShp(cityGml.info.source.location, mask.info.source, outPath);
}

LayerId LayerManager::extrudeLayer(LayerId id, const std::string& heightField,
                                   float defaultHeight, LayerId demId) {
    const LayerEntry& source = impl_->registry.get(id);  // LayerNotFound si inconnu
    if (source.info.kind != LayerKind::Vector || source.vector.polygons.empty()) {
        throw Error("Extrusion : la couche " + std::to_string(id) + " n'a pas de polygones");
    }

    // MNT optionnel, pour poser les bâtiments 2D sur le terrain
    const RasterData* dem = nullptr;
    if (demId != InvalidLayerId) {
        const LayerEntry& demEntry = impl_->registry.get(demId);  // LayerNotFound si inconnu
        if (demEntry.info.kind != LayerKind::Raster) {
            throw Error("Extrusion : la couche " + std::to_string(demId) + " n'est pas un MNT (raster)");
        }
        dem = &demEntry.raster;
    }

    // Tout est calculé AVANT de toucher au registre : un échec ne laisse aucune trace.
    LayerEntry entry;
    entry.vector = extrude(source.vector, heightField, defaultHeight, dem);
    entry.info = source.info;  // même source, même emprise, même nombre d'objets
    entry.info.name = source.info.name + " 3D";

    const LayerId newId = impl_->registry.add(std::move(entry));
    impl_->emit(LayerEventType::Added, newId);
    return newId;
}
TerrainMesh LayerManager::getTerrainMesh(LayerId demId, LayerId orthoId,
                                         const TerrainOptions& options) const {
    const LayerEntry& demEntry = impl_->registry.get(demId);  // LayerNotFound si inconnu
    if (demEntry.info.kind != LayerKind::Raster) {
        throw Error("Terrain : la couche " + std::to_string(demId) + " n'est pas un MNT (raster)");
    }

    // Orthophoto optionnelle, seulement pour les coordonnées de texture
    const RasterData* ortho = nullptr;
    if (orthoId != InvalidLayerId) {
        const LayerEntry& orthoEntry = impl_->registry.get(orthoId);
        if (orthoEntry.info.kind != LayerKind::Raster) {
            throw Error("Terrain : la couche " + std::to_string(orthoId) + " n'est pas un raster");
        }
        ortho = &orthoEntry.raster;
    }

    return buildTerrainMesh(demEntry.raster, ortho, options);
}

LayerId LayerManager::centroides(
    LayerId id,
    const std::string& outPath) {
        LayerInfo couche = getLayerInfo(id);
        if (couche.kind == LayerKind::Vector) {
            vecteurCentroides centroides;
            centroides.compute(couche.source, outPath);
            return importLayer(outPath);
        } else {
            throw Error ("La couche doit être vectorielle");
        }
    }

LayerId LayerManager::multiple2unique(
    LayerId id,
    const std::string& outPath) {
        LayerInfo couche = getLayerInfo(id);
        if (couche.kind == LayerKind::Vector) {
            vecteurMultipleToUnique uniqueGeom;
            uniqueGeom.compute(couche.source, outPath);
            return importLayer(outPath);
        } else {
            throw Error ("La couche doit être vectorielle");
        }
    }

LayerId LayerManager::tampon(
    LayerId id,
    double distance,
    const std::string& outPath) {
        LayerInfo couche = getLayerInfo(id);
        if (couche.kind == LayerKind::Vector) {
            ZoneTampon tampon;
            tampon.compute(couche.source, distance, outPath);
            return importLayer(outPath);
        } else {
            throw Error ("La couche doit être vectorielle");
        }
    }

LayerId LayerManager::rectangle(
    LayerId id, 
    const std::string& outPath) {
        LayerInfo couche = getLayerInfo(id);
        if (couche.kind == LayerKind::Vector) {
            vecteurRectangleEmprise rectangle;
            rectangle.compute(couche.source, outPath);
            return importLayer(outPath);
        } else {
            throw Error ("La couche doit être vectorielle");
        }
    }

LayerId LayerManager::aspect(LayerId inputId, const std::string& outPath) {
    LayerInfo couche = getLayerInfo(inputId);
    if (couche.kind == LayerKind::Raster) {
        RasterAspect asp;
        asp.compute(couche.source, outPath);
        return importLayer(outPath);
    } else {
        throw Error ("La couche doit être une couche raster.");
    }
}

void LayerManager::save(std::string FilePath,std::vector<std::string> ids, std::vector<bool> visible ,std::string proj, double bearing, double zoom, std::string center){
    //Create and open save file (overwrites the file if it already exists)
    std::ofstream savefile(FilePath);

    //Amount of layers to save
    savefile<<listLayers().size()<<"\n";

    //Position of camera on the map
    savefile<<proj<<"\n";
    savefile<<bearing<<"\n";
    savefile<<zoom<<"\n";
    savefile<<center<<"\n";

    //Writes data in savefile
    LayerInfo layer;
    
    for (int i=0;i<int(ids.size());i++){
        //Data type
        layer = getLayerInfo(std::stoi(ids[i]));
        switch(layer.source.type){
        case SourceType::File:
            savefile<<"file\n";
            savefile<<visible[i]<<"\n";
            savefile<<layer.source.location<<"\n";
            break;
        case SourceType::Wfs:
            savefile<<"wfs\n";
            savefile<<visible[i]<<"\n";
            savefile<<layer.source.location<<"\n";
            savefile<<layer.source.layerName<<"\n";
            savefile<<layer.source.bbox[0]<<"\n";
            savefile<<layer.source.bbox[1]<<"\n";
            savefile<<layer.source.bbox[2]<<"\n";
            savefile<<layer.source.bbox[3]<<"\n";
            break;
        case SourceType::Wms:
            savefile<<"wms\n";
            savefile<<visible[i]<<"\n";
            savefile<<layer.source.location<<"\n";
            savefile<<layer.source.layerName<<"\n";
            savefile<<layer.source.imageWidth<<"\n";
            savefile<<layer.source.imageHeight<<"\n";
            savefile<<layer.source.bbox[0]<<"\n";
            savefile<<layer.source.bbox[1]<<"\n";
            savefile<<layer.source.bbox[2]<<"\n";
            savefile<<layer.source.bbox[3]<<"\n";
            break;
        case SourceType::Wmts:
            savefile<<"wmts\n";
            savefile<<visible[i]<<"\n";
            savefile<<layer.source.location<<"\n";
            savefile<<layer.source.layerName<<"\n";
            savefile<<layer.source.imageWidth<<"\n";
            savefile<<layer.source.imageHeight<<"\n";
            savefile<<layer.source.bbox[0]<<"\n";
            savefile<<layer.source.bbox[1]<<"\n";
            savefile<<layer.source.bbox[2]<<"\n";
            savefile<<layer.source.bbox[3]<<"\n";
            break;
        case SourceType::GeoTiffFile:
            savefile<<"geotiff\n";
            savefile<<visible[i]<<"\n";
            savefile<<layer.source.location<<"\n";
            break;
        }
        
    }

    //Close savefile
    savefile.close();
}


std::tuple<std::vector<bool>,std::string,double,double,std::string> LayerManager::load(std::string FilePath){
    ///Open save file
    std::ifstream savefile(FilePath);

    ///Get amount of layers to load
    int layers;
    savefile>>layers;

    //Get position of camera on the map
    std::string proj;
    double bearing;
    double zoom;
    std::string center;
    savefile>>proj;
    savefile>>bearing;
    savefile>>zoom;
    savefile>>center;

    ///Initialize string lines for reading data
    std::string type;
    bool visible;
    std::vector<bool> visible_list;
    std::string location;
    std::string layerName;
    int imageWidth;
    int imageHeight;
    double bbox0;
    double bbox1;
    double bbox2;
    double bbox3; 

    for (int i=0;i<layers;i++){
        savefile>>type;
        savefile>>visible;
        visible_list.push_back(visible);
        savefile>>location;
        std::cout<<"Fichier de type "<<type<<" dans le fichier "<<location<<"\n";
        SourceDescriptor source;
        ///Type read in the file
        if (type == "file"){
            std::cout<<"This is a shapefile\n";
            source = SourceDescriptor::file(location);
        }
        else if (type == "wfs"){
            std::cout<<"This is a wfs flux\n";
            savefile>>layerName;
            savefile>>bbox0;
            savefile>>bbox1;
            savefile>>bbox2;
            savefile>>bbox3;
            source = SourceDescriptor::wfs(
                location,
                layerName,
                bbox0,
                bbox1,
                bbox2,
                bbox3
            );
        }
        else if (type == "wms"){
            std::cout<<"This is a wms flux\n";
            savefile>>layerName;
            savefile>>imageWidth;
            savefile>>imageHeight;
            savefile>>bbox0;
            savefile>>bbox1;
            savefile>>bbox2;
            savefile>>bbox3;
            source = SourceDescriptor::wms(
                location,
                layerName,
                bbox0,
                bbox1,
                bbox2,
                bbox3,
                imageWidth,
                imageHeight
            );
        }
        else if (type == "wmts"){
            std::cout<<"This is a wmts flux\n";
            savefile>>layerName;
            savefile>>imageWidth;
            savefile>>imageHeight;
            savefile>>bbox0;
            savefile>>bbox1;
            savefile>>bbox2;
            savefile>>bbox3;
            source = SourceDescriptor::wmts(
                location,
                layerName,
                bbox0,
                bbox1,
                bbox2,
                bbox3,
                imageWidth,
                imageHeight
            );
        }
        else if (type == "geotiff"){
            std::cout<<"This is a geotiff file\n";
            source = SourceDescriptor::GeoTiffFile(location);
        }
        importLayer(source);

        }
        std::tuple<std::vector<bool>,std::string,double,double,std::string> sortie{visible_list,proj,bearing,zoom,center};
        return sortie;
}
}  // namespace geoback
