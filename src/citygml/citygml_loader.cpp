#include "citygml/citygml_loader.h"

#include "common/gdal_utils.h"
#include "common/planar_triangulation.h"
#include "geoback/error.h"

#include <cpl_conv.h>
#include <cpl_error.h>
#include <cpl_minixml.h>
#include <ogr_api.h>
#include <ogr_geometry.h>
#include <ogr_spatialref.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <regex>
#include <utility>

namespace geoback {

namespace {

// Préfixes retirés (CPLStripXMLNamespace) : on compare les noms locaux seulement.
bool isElement(const CPLXMLNode* node, const char* name) {
    return node->eType == CXT_Element && std::strcmp(node->pszValue, name) == 0;
}

// Éléments de surface que GDAL sait convertir en polygone.
bool isSurface(const CPLXMLNode* node) {
    return isElement(node, "Polygon") || isElement(node, "PolygonPatch") ||
           isElement(node, "Triangle") || isElement(node, "Rectangle");
}

// « lod2MultiSurface », « lod1Solid »... → 2, 1 ; -1 sinon.
int lodOf(const char* name) {
    if (std::strncmp(name, "lod", 3) == 0 && name[3] >= '0' && name[3] <= '4') return name[3] - '0';
    return -1;
}

bool hasElementChild(const CPLXMLNode* node) {
    for (const CPLXMLNode* c = node->psChild; c; c = c->psNext) {
        if (c->eType == CXT_Element) return true;
    }
    return false;
}

// GDAL lit une posList en 2D si srsDimension n'est pas sur la posList elle-même.
// En CityGML il est souvent porté par un parent (MultiSurface) : on le recopie.
// Sans aucune indication, CityGML étant 3D, on suppose 3.
void propagateDimension(CPLXMLNode* node, const char* inherited) {
    for (CPLXMLNode* c = node->psChild; c; c = c->psNext) {
        if (c->eType != CXT_Element) continue;
        const char* own = CPLGetXMLValue(c, "srsDimension", nullptr);
        if (isElement(c, "posList") && !own) {
            CPLAddXMLAttributeAndValue(c, "srsDimension", inherited);
        }
        propagateDimension(c, own ? own : inherited);
    }
}

// Premier srsName rencontré (souvent sur l'Envelope du CityModel).
const char* findSrsName(const CPLXMLNode* node) {
    for (const CPLXMLNode* c = node->psChild; c; c = c->psNext) {
        if (c->eType != CXT_Element) continue;
        if (const char* srs = CPLGetXMLValue(c, "srsName", nullptr)) return srs;
        if (const char* srs = findSrsName(c)) return srs;
    }
    return nullptr;
}

// Fait taire GDAL le temps d'un bloc (CPLErrorStateBackuper n'existe pas partout).
struct QuietGdalErrors {
    QuietGdalErrors() { CPLPushErrorHandler(CPLQuietErrorHandler); }
    ~QuietGdalErrors() { CPLPopErrorHandler(); }
    QuietGdalErrors(const QuietGdalErrors&) = delete;
    QuietGdalErrors& operator=(const QuietGdalErrors&) = delete;
};

std::string crsWktOf(const char* srsName) {
    if (!srsName) return "";
    const QuietGdalErrors quiet;  // échec attendu sur les URN composées : repli ci-dessous
    OGRSpatialReference srs;
    if (srs.SetFromUserInput(srsName) != OGRERR_NONE) {
        // Formes non reconnues (URN composées...) : on garde le premier code EPSG.
        std::cmatch m;
        if (!std::regex_search(srsName, m, std::regex("EPSG:+([0-9]+)")) ||
            srs.importFromEPSG(std::stoi(m[1].str())) != OGRERR_NONE) {
            return "";
        }
    }
    char* wkt = nullptr;
    std::string result;
    if (srs.exportToWkt(&wkt) == OGRERR_NONE && wkt) result = wkt;
    CPLFree(wkt);
    return result;
}

struct Surface {
    const CPLXMLNode* node;
    int lod;
};

// Toutes les surfaces sous un objet (BuildingPart, boundedBy compris), avec le LOD
// de leur ancêtre lodX... le plus proche. Les références xlink:href n'ont pas
// d'enfant : elles sont ignorées, la surface étant définie ailleurs dans l'objet.
void collectSurfaces(const CPLXMLNode* node, int lod, std::vector<Surface>& out) {
    for (const CPLXMLNode* c = node->psChild; c; c = c->psNext) {
        if (c->eType != CXT_Element) continue;
        const int own = lodOf(c->pszValue);
        const int childLod = own >= 0 ? own : lod;
        if (isSurface(c)) {
            out.push_back({c, childLod});
        } else {
            collectSurfaces(c, childLod, out);
        }
    }
}

// Attributs « simples » : enfants directs sans sous-élément (measuredHeight,
// function...) et attributs génériques (gen:stringAttribute name=... <value>).
void collectAttributes(const CPLXMLNode* object,
                       std::vector<std::pair<std::string, std::string>>& out) {
    for (const CPLXMLNode* c = object->psChild; c; c = c->psNext) {
        if (c->eType != CXT_Element || lodOf(c->pszValue) >= 0) continue;
        const std::string name = c->pszValue;
        const bool generic = name.size() > 9 && name.compare(name.size() - 9, 9, "Attribute") == 0;
        if (generic) {
            if (const char* key = CPLGetXMLValue(c, "name", nullptr)) {
                out.emplace_back(key, CPLGetXMLValue(c, "value", ""));
            }
        } else if (!hasElementChild(c)) {
            out.emplace_back(name, CPLGetXMLValue(c, "", ""));
        }
    }
}

struct OgrGeometryDeleter {
    void operator()(OGRGeometry* g) const { OGRGeometryFactory::destroyGeometry(g); }
};
using GeometryPtr = std::unique_ptr<OGRGeometry, OgrGeometryDeleter>;

struct CityObject {
    std::vector<std::pair<std::string, std::string>> attributes;
    std::vector<GeometryPtr> surfaces;
};

// Construit les maillages ; l'origine doit être fixée avant le premier sommet.
class MeshBuilder {
public:
    explicit MeshBuilder(VectorData& data) : data_(data) {}

    void add(const OGRGeometry* geom, std::uint32_t featureId) {
        if (const auto* polygon = dynamic_cast<const OGRPolygon*>(geom)) {
            addPolygon(polygon, featureId);  // Polygon et Triangle
        } else if (const auto* collection = dynamic_cast<const OGRGeometryCollection*>(geom)) {
            for (const OGRGeometry* part : *collection) add(part, featureId);
        } else if (const auto* surface = dynamic_cast<const OGRPolyhedralSurface*>(geom)) {
            for (int i = 0; i < surface->getNumGeometries(); ++i) {
                add(surface->getGeometryRef(i), featureId);  // Solid, TIN
            }
        } else if (geom->hasCurveGeometry()) {
            GeometryPtr linear(geom->getLinearGeometry());
            if (linear) add(linear.get(), featureId);
        }
    }

private:
    void addPolygon(const OGRPolygon* polygon, std::uint32_t featureId) {
        Mesh& mesh = data_.polygons;
        const auto base = static_cast<std::uint32_t>(mesh.vertices.size() / 3);
        std::vector<std::vector<std::array<double, 3>>> rings;

        for (int r = -1; r < polygon->getNumInteriorRings(); ++r) {
            const OGRLinearRing* ring = r < 0 ? polygon->getExteriorRing() : polygon->getInteriorRing(r);
            if (!ring) return;
            int n = ring->getNumPoints();
            if (n > 1 && ring->get_IsClosed()) --n;  // dernier point = premier
            if (n < 3) {
                if (r < 0) return;  // contour extérieur invalide : face ignorée
                continue;
            }
            rings.emplace_back();
            for (int i = 0; i < n; ++i) {
                rings.back().push_back({ring->getX(i) - data_.origin[0],
                                        ring->getY(i) - data_.origin[1],
                                        ring->getZ(i) - data_.origin[2]});
            }
        }

        const std::vector<std::uint32_t> triangles = triangulatePlanar(rings);
        if (triangles.empty()) return;  // face dégénérée : aucun sommet inutile

        for (const auto& ring : rings) {
            for (const auto& p : ring) {
                for (const double c : p) mesh.vertices.push_back(static_cast<float>(c));
                mesh.featureIds.push_back(featureId);
            }
        }
        for (const auto i : triangles) mesh.indices.push_back(base + i);
    }

    VectorData& data_;
};

}  // namespace

bool isCityGmlFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    // L'espace de noms est déclaré sur l'élément racine, au début du fichier.
    std::string head(16384, '\0');
    in.read(&head[0], static_cast<std::streamsize>(head.size()));
    head.resize(static_cast<std::size_t>(in.gcount()));
    return head.find("http://www.opengis.net/citygml/") != std::string::npos;
}

VectorData loadCityGml(const std::string& path) {
    ensureGdalRegistered();
    CPLErrorReset();
    std::unique_ptr<CPLXMLNode, decltype(&CPLDestroyXMLNode)> root(
        CPLParseXMLFile(path.c_str()), &CPLDestroyXMLNode);
    if (!root) {
        throw SourceError("Impossible de lire le CityGML : " + path + " (" +
                          lastGdalError("fichier introuvable ou XML invalide") + ")");
    }
    CPLStripXMLNamespace(root.get(), nullptr, TRUE);

    CPLXMLNode* model = CPLSearchXMLNode(root.get(), "=CityModel");
    if (!model) throw SourceError("Pas de CityModel dans : " + path);
    propagateDimension(model, "3");

    // 1) Lecture des objets et conversion des surfaces (coordonnées réelles)
    std::vector<CityObject> objects;
    OGREnvelope3D envelope;
    {
        // Une surface que GDAL ne sait pas lire est ignorée, sans message.
        const QuietGdalErrors quiet;
        for (const CPLXMLNode* member = model->psChild; member; member = member->psNext) {
            if (!isElement(member, "cityObjectMember") && !isElement(member, "featureMember") &&
                !isElement(member, "featureMembers")) {
                continue;
            }
            for (const CPLXMLNode* node = member->psChild; node; node = node->psNext) {
                if (node->eType != CXT_Element) continue;

                std::vector<Surface> surfaces;
                collectSurfaces(node, -1, surfaces);
                int bestLod = -1;
                for (const Surface& s : surfaces) bestLod = std::max(bestLod, s.lod);

                CityObject object;
                object.attributes = {{"gml_id", CPLGetXMLValue(node, "id", "")},
                                     {"type", node->pszValue},
                                     {"lod", bestLod >= 0 ? std::to_string(bestLod) : ""}};
                collectAttributes(node, object.attributes);

                for (const Surface& s : surfaces) {
                    if (s.lod != bestLod) continue;  // LOD moins détaillé : doublon
                    GeometryPtr geom(OGRGeometry::FromHandle(OGR_G_CreateFromGMLTree(s.node)));
                    if (!geom || geom->IsEmpty()) continue;
                    OGREnvelope3D e;
                    geom->getEnvelope(&e);
                    envelope.Merge(e);
                    object.surfaces.push_back(std::move(geom));
                }
                objects.push_back(std::move(object));
            }
        }
    }
    if (objects.empty()) throw SourceError("Couche vide : " + path);
    if (!envelope.IsInit()) throw SourceError("Aucune surface lisible dans : " + path);

    // 2) Table attributaire : colonnes dans l'ordre de première apparition
    VectorData data;
    std::map<std::string, std::size_t> columns;
    for (const CityObject& object : objects) {
        for (const auto& attr : object.attributes) {
            if (columns.emplace(attr.first, data.table.fields.size()).second) {
                data.table.fields.push_back(attr.first);
            }
        }
    }
    for (const CityObject& object : objects) {
        std::vector<std::string> row(data.table.fields.size());
        for (const auto& attr : object.attributes) {
            std::string& cell = row[columns[attr.first]];
            cell += cell.empty() ? attr.second : " ; " + attr.second;  // attribut répété
        }
        data.table.rows.push_back(std::move(row));
    }

    // 3) Emprise et origine (même convention que VectorLoader), puis maillages
    data.origin[0] = (envelope.MinX + envelope.MaxX) / 2.0;
    data.origin[1] = (envelope.MinY + envelope.MaxY) / 2.0;
    data.halfWidth = static_cast<float>((envelope.MaxX - envelope.MinX) / 2.0);
    data.halfHeight = static_cast<float>((envelope.MaxY - envelope.MinY) / 2.0);
    data.extent[0] = envelope.MinX;
    data.extent[1] = envelope.MinY;
    data.extent[2] = envelope.MaxX;
    data.extent[3] = envelope.MaxY;
    data.crsWkt = crsWktOf(findSrsName(model));

    MeshBuilder builder(data);
    for (std::size_t i = 0; i < objects.size(); ++i) {
        for (const GeometryPtr& geom : objects[i].surfaces) {
            builder.add(geom.get(), static_cast<std::uint32_t>(i));
        }
    }
    if (data.polygons.empty()) throw SourceError("Aucune surface lisible dans : " + path);
    return data;
}

}  // namespace geoback
