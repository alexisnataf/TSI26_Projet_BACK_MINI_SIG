#include "geoback/city_building.hpp"

#include <gdal_priv.h>
#include <ogrsf_frmts.h>

#include <memory>
#include <stdexcept>
#include <utility>

namespace geoback {
namespace {

std::string postgresLiteral(const std::string& value) {
    if (value.find('\0') != std::string::npos) {
        throw std::invalid_argument("A CityGML identifier cannot contain a null byte.");
    }

    std::string literal = "E'";
    for (char character : value) {
        if (character == '\'' || character == '\\') {
            literal += character;
        }
        literal += character;
    }
    literal += '\'';
    return literal;
}

CityRing readRing(const OGRLinearRing& ring) {
    CityRing points;
    points.reserve(ring.getNumPoints());
    for (int i = 0; i < ring.getNumPoints(); ++i) {
        points.push_back({ring.getX(i), ring.getY(i), ring.getZ(i)});
    }
    return points;
}

}

std::vector<CityFace> readCityBuilding(const std::string& connection,
                                      const std::string& objectId) {
    GDALAllRegister();
    GDALDatasetUniquePtr database(static_cast<GDALDataset*>(GDALOpenEx(
        connection.c_str(), GDAL_OF_VECTOR | GDAL_OF_READONLY,
        nullptr, nullptr, nullptr)));
    if (!database) {
        throw std::runtime_error("Cannot connect to PostGIS.");
    }

    const std::string query =
        "SELECT ST_SRID(g.geometry) AS srid, g.geometry "
        "FROM citydb.feature AS f "
        "JOIN citydb.geometry_data AS g ON g.feature_id = f.id "
        "WHERE ST_GeometryType(g.geometry) = 'ST_PolyhedralSurface' "
        "AND f.objectid = " + postgresLiteral(objectId) +
        " ORDER BY g.id";

    const auto releaseLayer = [&database](OGRLayer* layer) {
        database->ReleaseResultSet(layer);
    };
    std::unique_ptr<OGRLayer, decltype(releaseLayer)> result(
        database->ExecuteSQL(query.c_str(), nullptr, nullptr), releaseLayer);
    if (!result) {
        throw std::runtime_error("Cannot query CityGML building geometry.");
    }

    std::vector<CityFace> faces;
    while (OGRFeatureUniquePtr feature{result->GetNextFeature()}) {
        const auto* surface =
            dynamic_cast<const OGRPolyhedralSurface*>(feature->GetGeometryRef());
        if (!surface || !surface->Is3D() || feature->GetFieldAsInteger("srid") != 2154) {
            throw std::runtime_error("Expected a 3D polyhedral surface in EPSG:2154.");
        }

        for (int i = 0; i < surface->getNumGeometries(); ++i) {
            const OGRPolygon* polygon = surface->getGeometryRef(i);
            const OGRLinearRing* exterior = polygon->getExteriorRing();
            if (!exterior || exterior->getNumPoints() == 0) {
                continue;
            }

            CityFace face;
            face.exterior = readRing(*exterior);
            for (int hole = 0; hole < polygon->getNumInteriorRings(); ++hole) {
                face.holes.push_back(readRing(*polygon->getInteriorRing(hole)));
            }
            faces.push_back(std::move(face));
        }
    }

    if (faces.empty()) {
        throw std::runtime_error("No polyhedral building faces found for " + objectId + ".");
    }
    return faces;
}

}
