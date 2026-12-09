#include "../include/geoback/vecteurMultipleToUnique.h"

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

    void vecteurMultipleToUnique::compute(const SourceDescriptor& input,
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

    void vecteurMultipleToUnique::write(const VectorData& a, const std::string& outPath) {
        const Mesh* mesh = nullptr;
        int dimension = -1;
        int nonEmptyTypes = 0;
        const auto selectMesh = [&](const Mesh& candidate, int candidateDimension) {
            if (!candidate.empty()) {
                ++nonEmptyTypes;
                mesh = &candidate;
                dimension = candidateDimension;
            }
        };
        selectMesh(a.points, 0);
        selectMesh(a.lines, 1);
        selectMesh(a.polygons, 2);

        if (nonEmptyTypes == 0 || mesh == nullptr) {
            throw Error("La couche ne contient aucune géométrie à fusionner.");
        }
        if (nonEmptyTypes > 1) {
            throw Error("Un shapefile de sortie ne peut contenir qu'une seule famille "
                        "de géométrie.");
        }

        const Geometries geometries = rebuild(a, *mesh, dimension);
        OGRGeometryUniquePtr collectionGeometry(new OGRGeometryCollection());
        OGRGeometryCollection* collection = collectionGeometry->toGeometryCollection();
        for (const auto& geometry : geometries) {
            if (!geometry || geometry->IsEmpty()) continue;
            if (collection->addGeometry(geometry.get()) != OGRERR_NONE) {
                throw Error("Impossible de regrouper les géométries avant leur union.");
            }
        }

        OGRGeometryUniquePtr unionGeometry(collection->UnaryUnion());
        if (!unionGeometry || unionGeometry->IsEmpty()) {
            throw Error("L'union des géométries est vide ou impossible.");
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
        const OGRwkbGeometryType outType =
            wkbFlatten(unionGeometry->getGeometryType());
        if (outType != wkbPoint && outType != wkbMultiPoint &&
            outType != wkbLineString && outType != wkbMultiLineString &&
            outType != wkbPolygon && outType != wkbMultiPolygon) {
            throw Error("Le résultat de l'union a un type de géométrie non pris en charge.");
        }
        OGRLayer* layer = out->CreateLayer(fs::path(outPath).stem().string().c_str(),
                                        a.crsWkt.empty() ? nullptr : &crs,
                                        outType,
                                        options.List());
        if (layer == nullptr) {
            throw Error("Impossible de créer la couche dans le shapefile de sortie.");
        }

        std::vector<std::size_t> commonFields;

        if (!a.table.rows.empty()) {
            for (std::size_t col = 0; col < a.table.fields.size(); ++col) {
                if (a.table.rows.front().size() <= col) {
                    throw Error("La table attributaire ne correspond pas à ses champs.");
                }

                const std::string& commonValue = a.table.rows.front()[col];
                bool isCommon = true;

                for (const auto& row : a.table.rows) {
                    if (row.size() <= col) {
                        throw Error("La table attributaire ne correspond pas à ses champs.");
                    }
                    if (row[col] != commonValue) {
                        isCommon = false;
                        break;
                    }
                }

                if (isCommon) {
                    OGRFieldDefn field(a.table.fields[col].c_str(), OFTString);
                    field.SetWidth(254);

                    if (layer->CreateField(&field) != OGRERR_NONE) {
                        throw Error("Création du champ commun impossible : " +
                                    a.table.fields[col]);
                    }

                    commonFields.push_back(col);
                }
            }
        }

        OGRFeatureUniquePtr feature(OGRFeature::CreateFeature(layer->GetLayerDefn()));

        if (feature->SetGeometry(unionGeometry.get()) != OGRERR_NONE) {
            throw Error("Impossible d'associer l'union à l'entité de sortie.");
        }

        if (!a.table.rows.empty()) {
            for (std::size_t outputCol = 0; outputCol < commonFields.size(); ++outputCol) {
                const std::size_t inputCol = commonFields[outputCol];
                feature->SetField(
                    static_cast<int>(outputCol),
                    a.table.rows.front()[inputCol].c_str());
            }
        }

        if (layer->CreateFeature(feature.get()) != OGRERR_NONE) {
            throw Error("Écriture de l'entité fusionnée impossible.");
        }
    }

} // namespace geoback
