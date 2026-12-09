#include "../include/geoback/zoneTampon.h"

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

        // Dimension de la couche : 2 = polygones, 1 = lignes, 0 = points.
        int dimensionOf(const VectorData& d) {
            if (!d.polygons.empty()) return 2;
            if (!d.lines.empty()) return 1;
            return 0;
        }

        // Reconstruit les géométries à partir des maillages renvoyés par VectorLoader.
        Geometries rebuild(const VectorData& d) {
            const int dim = dimensionOf(d);
            const Mesh& mesh = dim == 2 ? d.polygons : dim == 1 ? d.lines : d.points;
            const std::size_t step = static_cast<std::size_t>(dim) + 1;  // indices par primitive

            std::vector<OGRGeometryCollection*> parts(d.table.rows.size(), nullptr);
            Geometries owners(d.table.rows.size());
            for (std::size_t k = 0; k + step <= mesh.indices.size(); k += step) {
                const std::uint32_t row = mesh.featureIds[mesh.indices[k]];
                if (!parts[row]) {
                    if (dim == 2) parts[row] = new OGRMultiPolygon();
                    else if (dim == 1) parts[row] = new OGRMultiLineString();
                    else parts[row] = new OGRMultiPoint();
                    owners[row].reset(parts[row]);
                }
                if (dim == 2) {  // un triangle
                    OGRLinearRing ring;
                    for (std::size_t c = 0; c < 3; ++c) {
                        const OGRPoint p = toPoint(d, mesh, mesh.indices[k + c]);
                        ring.addPoint(p.getX(), p.getY());
                    }
                    ring.closeRings();
                    OGRPolygon triangle;
                    triangle.addRing(&ring);
                    parts[row]->addGeometry(&triangle);
                } else if (dim == 1) {  // un segment
                    OGRLineString segment;
                    for (std::size_t c = 0; c < 2; ++c) {
                        const OGRPoint p = toPoint(d, mesh, mesh.indices[k + c]);
                        segment.addPoint(p.getX(), p.getY());
                    }
                    parts[row]->addGeometry(&segment);
                } else {
                    const OGRPoint p = toPoint(d, mesh, mesh.indices[k]);
                    parts[row]->addGeometry(&p);
                }
            }

            // Recolle les triangles d'un même objet pour retrouver ses polygones.
            if (dim == 2) {
                for (auto& geom : owners) {
                    if (!geom) continue;
                    geom.reset(geom->toMultiPolygon()->UnionCascaded());
                    if (!geom) throw Error("Impossible de reconstruire un polygone (GEOS)");
                }
            }
            return owners;
        }

        // Ne garde que les morceaux de la bonne dimension (ex. pas le simple contact par un bord).
        void collect(const OGRGeometry& geom, int dim, OGRGeometryCollection& out) {
            const OGRwkbGeometryType type = wkbFlatten(geom.getGeometryType());
            if (type == wkbMultiPoint || type == wkbMultiLineString || type == wkbMultiPolygon ||
                type == wkbGeometryCollection) {
                for (const OGRGeometry* part : *geom.toGeometryCollection()) collect(*part, dim, out);
            } else if (!geom.IsEmpty() && geom.getDimension() == dim) {
                out.addGeometry(&geom);
            }
        }

        // Ajoute les colonnes d'une table, avec un préfixe.
        void addFields(OGRLayer& layer, const AttributeTable& table, const std::string& prefix) {
            for (const std::string& name : table.fields) {
                OGRFieldDefn field((prefix + name).c_str(), OFTString);
                field.SetWidth(254);
                if (layer.CreateField(&field) != OGRERR_NONE) {
                    throw Error("Création de la colonne impossible : " + prefix + name);
                }
            }
        }

    } // namespace

    void ZoneTampon::compute(const SourceDescriptor& input, double distance,
                             const std::string& outPath) {
        if (!std::isfinite(distance) || distance <= 0.0) {
            throw Error("La distance de tampon doit être strictement supérieure à 0.");
        }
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
            write(a, distance, outPath);
        } catch (...) {  // aucun fichier à moitié écrit
            for (const char* ext : kParts) {
                std::error_code ignored;
                fs::remove(fs::path(outPath).replace_extension(ext), ignored);
            }
            throw;
        }
    }

    void ZoneTampon::write(const VectorData& a, double distance, const std::string& outPath) {
        const Geometries geomsA = rebuild(a);
        Geometries buffers(geomsA.size());
        bool hasMultiPolygon = false;

        //Calcul de la zone tampon pour chaque entité du shapefile
        for (std::size_t i = 0; i < geomsA.size(); ++i) {
            if (!geomsA[i] || geomsA[i]->IsEmpty()) continue;

            OGRGeometryUniquePtr buf(geomsA[i]->Buffer(distance));
            if (!buf) {
                throw Error("Calcul de zone tampon impossible : " + lastGdalError("erreur GEOS"));
            }
            if (buf->IsEmpty()) continue;

            if (wkbFlatten(buf->getGeometryType()) == wkbMultiPolygon) {
                hasMultiPolygon = true;
            }
            buffers[i] = std::move(buf);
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
        const OGRwkbGeometryType outType = hasMultiPolygon ? wkbMultiPolygon : wkbPolygon; //identifie les types de géométries
        OGRLayer* layer = out->CreateLayer(fs::path(outPath).stem().string().c_str(),
                                        a.crsWkt.empty() ? nullptr : &crs,
                                        outType,
                                        options.List());
        if (layer == nullptr) {
            throw Error("Impossible de créer la couche dans le shapefile de sortie.");
        }

        addFields(*layer, a.table, "");

        for (std::size_t i = 0; i < buffers.size(); ++i) {
            if (!buffers[i]) continue;

            OGRGeometryUniquePtr geomToWrite; //gère la mémoire des objets
            if (outType == wkbMultiPolygon && wkbFlatten(buffers[i]->getGeometryType()) == wkbPolygon) {
                auto* mp = new OGRMultiPolygon();
                mp->addGeometry(buffers[i].get());
                geomToWrite.reset(mp);
            } else {
                geomToWrite = std::move(buffers[i]);
            }

            OGRFeatureUniquePtr feature(OGRFeature::CreateFeature(layer->GetLayerDefn()));
            feature->SetGeometry(geomToWrite.get());

            for (std::size_t col = 0; col < a.table.rows[i].size(); ++col) {
                feature->SetField(static_cast<int>(col), a.table.rows[i][col].c_str());
            }
            if (layer->CreateFeature(feature.get()) != OGRERR_NONE) {
                throw Error("Écriture d'une entité impossible dans le shapefile de sortie.");
            }
        }
    }

} // namespace geoback
