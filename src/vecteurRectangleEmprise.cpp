#include "../include/geoback/vecteurRectangleEmprise.h"

#include "common/gdal_utils.h"
#include "geoback/error.h"
#include "vector/vector_loader.h"

#include <cpl_string.h>
#include <ogrsf_frmts.h>

#include <cmath>
#include <filesystem>
#include <vector>

namespace fs = std::filesystem;

namespace geoback {

    namespace {         // lecture des fichiers copiés depuis le intersection.cpp de Nolvides
        const char* const kParts[] = {".shp", ".shx", ".dbf"};

        using Geometries = std::vector<OGRGeometryUniquePtr>;  // une géométrie par ligne de table

        // Sommet recentré (float) -> point en coordonnées réelles (double).
        OGRPoint toPoint(const VectorData& d, const Mesh& mesh, std::uint32_t i) {
            return OGRPoint(d.origin[0] + mesh.vertices[3 * i], d.origin[1] + mesh.vertices[3 * i + 1]);
        }

        // Reconstruit les géométries d'un seul type depuis le maillage correspondant.
        Geometries rebuild(const VectorData& d, const Mesh& mesh, int dim) {
            const std::size_t step = static_cast<std::size_t>(dim) + 1;
            Geometries owners(d.table.rows.size());

            for (std::size_t k = 0; k + step <= mesh.indices.size(); k += step) {
                const std::uint32_t firstIndex = mesh.indices[k];
                if (firstIndex >= mesh.featureIds.size()) {
                    throw Error("Indice de géométrie invalide dans le maillage.");
                }
                const std::uint32_t row = mesh.featureIds[firstIndex];
                if (row >= owners.size()) {
                    throw Error("Identifiant d'entité invalide dans le maillage.");
                }

                if (!owners[row]) {
                    if (dim == 2) owners[row].reset(new OGRMultiPolygon());
                    else if (dim == 1) owners[row].reset(new OGRMultiLineString());
                    else owners[row].reset(new OGRMultiPoint());
                }
                OGRGeometryCollection* parts = owners[row]->toGeometryCollection();
                if (parts == nullptr) {
                    throw Error("Impossible de reconstruire le maillage vectoriel.");
                }

                if (dim == 2) {  // un triangle
                    OGRLinearRing ring;
                    for (std::size_t c = 0; c < 3; ++c) {
                        const std::uint32_t index = mesh.indices[k + c];
                        if (index >= mesh.vertices.size() / 3) {
                            throw Error("Indice de sommet invalide dans le maillage.");
                        }
                        const OGRPoint p = toPoint(d, mesh, index);
                        ring.addPoint(p.getX(), p.getY());
                    }
                    ring.closeRings();
                    OGRPolygon triangle;
                    triangle.addRing(&ring);
                    if (parts->addGeometry(&triangle) != OGRERR_NONE) {
                        throw Error("Impossible d'ajouter un triangle à sa géométrie.");
                    }
                } else if (dim == 1) {  // un segment
                    OGRLineString segment;
                    for (std::size_t c = 0; c < 2; ++c) {
                        const std::uint32_t index = mesh.indices[k + c];
                        if (index >= mesh.vertices.size() / 3) {
                            throw Error("Indice de sommet invalide dans le maillage.");
                        }
                        const OGRPoint p = toPoint(d, mesh, index);
                        segment.addPoint(p.getX(), p.getY());
                    }
                    if (parts->addGeometry(&segment) != OGRERR_NONE) {
                        throw Error("Impossible d'ajouter un segment à sa géométrie.");
                    }
                } else {
                    if (firstIndex >= mesh.vertices.size() / 3) {
                        throw Error("Indice de sommet invalide dans le maillage.");
                    }
                    const OGRPoint p = toPoint(d, mesh, firstIndex);
                    if (parts->addGeometry(&p) != OGRERR_NONE) {
                        throw Error("Impossible d'ajouter un point à sa géométrie.");
                    }
                }
            }

            // Recolle les triangles d'un même objet pour retrouver ses polygones.
            if (dim == 2) {
                for (auto& geom : owners) {
                    if (!geom) continue;
                    OGRGeometryUniquePtr polygonal(
                        geom->toMultiPolygon()->UnionCascaded());
                    if (!polygonal) {
                        throw Error("Impossible de reconstruire un polygone (GEOS).");
                    }
                    geom = std::move(polygonal);
                }
            }
            return owners;
        }

    } // namespace

    void vecteurRectangleEmprise::compute(const SourceDescriptor& input,
                             const std::string& outPath) {

        if (fs::path(outPath).extension() != ".shp") {
            throw Error("Le fichier de sortie doit finir par .shp");
        }
        for (const char* ext : kParts) {  // jamais d'écrasement
            if (fs::exists(fs::path(outPath).replace_extension(ext))) {
                throw Error("Le fichier de sortie existe déjà : " + outPath);
            }
        }

        // Lecture de la couche avec le chargeur existant.
        const VectorData a = VectorLoader().load(input.location, input.layerName);

        try {
            write(a, outPath);
        } catch (...) {  // aucun fichier à moitié écrit
            for (const char* ext : kParts) {
                std::error_code ignored;
                fs::remove(fs::path(outPath).replace_extension(ext), ignored);
            }
            throw;
        }
    }

    void vecteurRectangleEmprise::write(const VectorData& a, const std::string& outPath) {
        OGREnvelope extent;
        bool hasGeometry = false;
        const auto extend = [&](const Mesh& mesh, int dimension) {
            if (mesh.empty()) return;

            const Geometries geometries = rebuild(a, mesh, dimension);
            for (const auto& geometry : geometries) {
                if (!geometry || geometry->IsEmpty()) continue;
                OGREnvelope geometryExtent;
                geometry->getEnvelope(&geometryExtent);
                if (!hasGeometry) {
                    extent = geometryExtent;
                    hasGeometry = true;
                } else {
                    extent.Merge(geometryExtent);
                }
            }
        };
        extend(a.points, 0);
        extend(a.lines, 1);
        extend(a.polygons, 2);

        if (!hasGeometry) {
            throw Error("La couche ne contient aucune géométrie pour calculer son emprise.");
        }

        OGRLinearRing ring;
        ring.addPoint(extent.MinX, extent.MinY);
        ring.addPoint(extent.MaxX, extent.MinY);
        ring.addPoint(extent.MaxX, extent.MaxY);
        ring.addPoint(extent.MinX, extent.MaxY);
        ring.addPoint(extent.MinX, extent.MinY);
        OGRPolygon envelopeGeometry;
        if (envelopeGeometry.addRing(&ring) != OGRERR_NONE) {
            throw Error("Impossible de créer le polygone d'emprise.");
        }

        ensureGdalRegistered(); //reconnaissance du format du fichier
        GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("ESRI Shapefile");
        if (driver == nullptr) {
            throw Error("Le pilote ESRI Shapefile de GDAL est indisponible.");
        }
        GDALDatasetUniquePtr out(
            driver->Create(outPath.c_str(), 0, 0, 0, GDT_Unknown, nullptr));
        if (!out) {
            throw Error("Impossible de créer le shapefile de sortie : " + outPath);
        }

        OGRSpatialReference crs;
        if (!a.crsWkt.empty()) {
            const char* wkt = a.crsWkt.c_str();
            if (crs.importFromWkt(&wkt) != OGRERR_NONE) {
                throw Error("Impossible de lire le système de coordonnées de la couche.");
            }
        }
        CPLStringList options; //gère le bon encodage des données
        options.SetNameValue("ENCODING", "UTF-8");
        OGRLayer* layer = out->CreateLayer(fs::path(outPath).stem().string().c_str(),
                                        a.crsWkt.empty() ? nullptr : &crs,
                                        wkbPolygon,
                                        options.List());
        if (layer == nullptr) {
            throw Error("Impossible de créer la couche dans le shapefile de sortie.");
        }

        OGRFeatureUniquePtr feature(OGRFeature::CreateFeature(layer->GetLayerDefn()));
        if (feature->SetGeometry(&envelopeGeometry) != OGRERR_NONE) {
            throw Error("Impossible d'associer le polygone d'emprise à l'entité.");
        }

        if (layer->CreateFeature(feature.get()) != OGRERR_NONE) {
            throw Error("Écriture de l'entité d'emprise impossible.");
        }
    }

} // namespace geoback
