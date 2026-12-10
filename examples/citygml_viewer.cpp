// Visionneuse 3D de test des couches CityGML (et de toute couche vectorielle 3D).
//
//   ./build/citygml_viewer quartier.gml [autre.gml ...]
//   ./build/citygml_viewer --capture vue.ppm [--select 0] [--clic x y] [--aretes] quartier.gml
//         image de la vue de départ sans fenêtre ; --clic simule un clic (sélection réelle)
//
// Souris  : glisser gauche = tourner | glisser droit (ou Maj + gauche) = déplacer
//           molette = zoom | clic = sélectionner un bâtiment (ses attributs en console)
// Clavier : T = table attributaire | I = infos des couches | N / P = objet suivant / précédent
//           W = arêtes des triangles | R = recadrer | ÉCHAP = désélectionner | Q = quitter
//           O = ouvrir une couche (chemin tapé dans le terminal) | H = aide
//
// Elle n'utilise QUE l'API publique (geoback/layer_manager.h), comme le frontend.
// OpenGL « legacy » (tableaux côté client, sans shader) pour rester court : le vrai
// frontend enverra les mêmes données dans des VBO/EBO.
#include "geoback/layer_manager.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

// ---------------------------------------------------------------------------------------
// Couches affichées
// ---------------------------------------------------------------------------------------

// Un objet sélectionnable : (couche, ligne de la table). Son rang + 1 est sa couleur de
// sélection (rendu « hors écran » relu avec glReadPixels) ; 0 = rien sous le curseur.
struct Pickable {
    std::size_t layer;
    std::uint32_t feature;
};

// Triangles « dépliés » (3 sommets par triangle, sans indices) : chaque triangle peut
// ainsi avoir sa couleur ombrée selon son orientation.
struct ShownLayer {
    geoback::LayerId id;
    std::string name;
    const geoback::VectorData* data;  // valable jusqu'à l'événement Removed
    double offset[2];                 // décalage par rapport à la 1re couche (calcul en double)
    std::vector<float> positions;     // x, y, z par sommet
    std::vector<float> shade;         // ombrage par sommet (0..1), selon la normale du triangle
    std::vector<std::uint32_t> feature;  // featureId par sommet
    std::vector<unsigned char> colors;   // rgb par sommet, recalculé à chaque sélection
    std::vector<unsigned char> pickColors;
    std::size_t firstPickable = 0;
};

geoback::LayerManager g_manager;
std::vector<ShownLayer> g_layers;
std::vector<Pickable> g_pickables;
bool g_hasReference = false;
double g_reference[2] = {0, 0};
long g_selected = -1;  // rang dans g_pickables, -1 = aucun

// Couleur stable d'un objet (pastel, pour que l'ombrage reste lisible).
void featureColor(std::uint32_t feature, float rgb[3]) {
    std::uint32_t h = feature * 2654435761u + 12345u;
    for (int k = 0; k < 3; ++k) {
        h ^= h >> 13;
        h *= 0x5bd1e995u;
        rgb[k] = 0.45f + 0.5f * static_cast<float>((h >> 8) & 0xff) / 255.0f;
    }
}

void rebuildColors() {
    for (ShownLayer& layer : g_layers) {
        layer.colors.resize(layer.feature.size() * 3);
        for (std::size_t v = 0; v < layer.feature.size(); ++v) {
            float rgb[3];
            const bool selected =
                g_selected >= 0 &&
                static_cast<std::size_t>(g_selected) == layer.firstPickable + layer.feature[v];
            if (selected) {
                rgb[0] = 1.0f; rgb[1] = 0.85f; rgb[2] = 0.1f;  // jaune vif
            } else {
                featureColor(layer.feature[v], rgb);
            }
            for (int k = 0; k < 3; ++k) {
                layer.colors[v * 3 + k] =
                    static_cast<unsigned char>(std::min(255.0f, rgb[k] * layer.shade[v] * 255.0f));
            }
        }
    }
}

void rebuildPickables() {
    g_pickables.clear();
    for (std::size_t l = 0; l < g_layers.size(); ++l) {
        ShownLayer& layer = g_layers[l];
        layer.firstPickable = g_pickables.size();
        for (std::uint32_t f = 0; f < layer.data->table.rows.size(); ++f) g_pickables.push_back({l, f});
        layer.pickColors.resize(layer.feature.size() * 3);
        for (std::size_t v = 0; v < layer.feature.size(); ++v) {
            const std::uint32_t code = static_cast<std::uint32_t>(layer.firstPickable + layer.feature[v] + 1);
            layer.pickColors[v * 3] = code & 0xff;
            layer.pickColors[v * 3 + 1] = (code >> 8) & 0xff;
            layer.pickColors[v * 3 + 2] = (code >> 16) & 0xff;
        }
    }
    g_selected = -1;
    rebuildColors();
}

// Déplie les triangles du Mesh et calcule l'ombrage : lumière fixe venant d'en haut,
// face éclairée des deux côtés (le sens des triangles n'est pas garanti par le backend).
void buildLayer(ShownLayer& layer) {
    const geoback::Mesh& m = layer.data->polygons;
    static const float light[3] = {-0.42f, -0.56f, 0.71f};  // soleil au sud-ouest, haut
    for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
        float p[3][3];
        for (int j = 0; j < 3; ++j) {
            const std::uint32_t i = m.indices[t + j];
            p[j][0] = m.vertices[i * 3] + static_cast<float>(layer.offset[0]);
            p[j][1] = m.vertices[i * 3 + 1] + static_cast<float>(layer.offset[1]);
            p[j][2] = m.vertices[i * 3 + 2];
        }
        const float u[3] = {p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]};
        const float w[3] = {p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]};
        float n[3] = {u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]};
        const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        const float diffuse = len > 0 ? std::fabs(n[0] * light[0] + n[1] * light[1] + n[2] * light[2]) / len : 0;
        for (int j = 0; j < 3; ++j) {
            layer.positions.insert(layer.positions.end(), p[j], p[j] + 3);
            layer.shade.push_back(0.55f + 0.45f * diffuse);
            layer.feature.push_back(m.featureIds[m.indices[t]]);
        }
    }
}

// ---------------------------------------------------------------------------------------
// Console : table attributaire et fiche d'un objet
// ---------------------------------------------------------------------------------------

// Largeur affichée d'une chaîne UTF-8 (les octets de continuation ne comptent pas).
std::size_t displayWidth(const std::string& s) {
    std::size_t n = 0;
    for (const unsigned char c : s) n += (c & 0xC0) != 0x80;
    return n;
}

std::string fit(const std::string& s, std::size_t width) {
    std::string out;
    std::size_t shown = 0;
    for (std::size_t i = 0; i < s.size();) {
        std::size_t len = 1;
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c >= 0xF0) len = 4; else if (c >= 0xE0) len = 3; else if (c >= 0xC0) len = 2;
        if (shown + 1 > width || (shown + 1 == width && i + len < s.size())) {
            out += "…";
            ++shown;
            break;
        }
        out += s.substr(i, len);
        i += len;
        ++shown;
    }
    return out + std::string(width - std::min(width, shown), ' ');
}

void printTable(const ShownLayer& layer) {
    const geoback::AttributeTable& t = layer.data->table;
    const std::size_t maxRows = 200;
    std::vector<std::size_t> widths(t.fields.size());
    for (std::size_t c = 0; c < t.fields.size(); ++c) {
        widths[c] = displayWidth(t.fields[c]);
        for (std::size_t r = 0; r < t.rows.size() && r < maxRows; ++r) {
            widths[c] = std::max(widths[c], displayWidth(t.rows[r][c]));
        }
        widths[c] = std::min<std::size_t>(widths[c], 24);
    }
    std::cout << "\n=== Table attributaire de « " << layer.name << " » : " << t.rows.size()
              << " objets, " << t.fields.size() << " colonnes ===\n   n° | ";
    for (std::size_t c = 0; c < t.fields.size(); ++c) std::cout << fit(t.fields[c], widths[c]) << " | ";
    std::cout << "\n------+";
    for (const std::size_t w : widths) std::cout << std::string(w + 2, '-') << '+';
    std::cout << '\n';
    for (std::size_t r = 0; r < t.rows.size() && r < maxRows; ++r) {
        char num[16];
        std::snprintf(num, sizeof num, "%5zu", r);
        std::cout << num << " | ";
        for (std::size_t c = 0; c < t.fields.size(); ++c) std::cout << fit(t.rows[r][c], widths[c]) << " | ";
        std::cout << '\n';
    }
    if (t.rows.size() > maxRows) std::cout << "  ... " << t.rows.size() - maxRows << " objets de plus\n";
    std::cout.flush();
}

void printSelection() {
    if (g_selected < 0) {
        std::cout << "Aucun objet sélectionné\n" << std::flush;
        return;
    }
    const Pickable& p = g_pickables[static_cast<std::size_t>(g_selected)];
    const ShownLayer& layer = g_layers[p.layer];
    const geoback::VectorData& d = *layer.data;

    // Géométrie de l'objet d'après le Mesh : triangles, aire, altitudes
    std::size_t triangles = 0;
    double area = 0, zMin = 1e300, zMax = -1e300;
    for (std::size_t v = 0; v + 2 < layer.feature.size(); v += 3) {
        if (layer.feature[v] != p.feature) continue;
        ++triangles;
        const float* a = &layer.positions[v * 3];
        const float* b = a + 3;
        const float* c = a + 6;
        const double u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const double w[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        area += std::sqrt(std::pow(u[1] * w[2] - u[2] * w[1], 2) + std::pow(u[2] * w[0] - u[0] * w[2], 2) +
                          std::pow(u[0] * w[1] - u[1] * w[0], 2)) / 2;
        for (int j = 0; j < 3; ++j) {
            zMin = std::min<double>(zMin, a[j * 3 + 2]);
            zMax = std::max<double>(zMax, a[j * 3 + 2]);
        }
    }

    std::cout << "\n--- Objet " << p.feature << " de « " << layer.name << " » (featureId "
              << p.feature << ") ---\n";
    std::size_t width = 0;
    for (const std::string& f : d.table.fields) width = std::max(width, displayWidth(f));
    for (std::size_t c = 0; c < d.table.fields.size(); ++c) {
        const std::string& value = d.table.rows[p.feature][c];
        std::cout << "  " << fit(d.table.fields[c], width) << " : " << (value.empty() ? "(vide)" : value) << '\n';
    }
    char line[160];
    std::snprintf(line, sizeof line, "  %s : %zu triangles, %.1f m² de surface, Z de %.2f à %.2f\n",
                  fit("géométrie", width).c_str(), triangles, area, zMin, zMax);
    std::cout << line << std::flush;
}

void printLayers() {
    std::cout << "\n=== " << g_layers.size() << " couche(s) ouverte(s) ===\n";
    for (const ShownLayer& layer : g_layers) {
        const geoback::LayerInfo info = g_manager.getLayerInfo(layer.id);
        const geoback::VectorData& d = *layer.data;
        const char* types[] = {"aucune", "points", "lignes", "polygones", "mixte"};
        std::cout << "  [" << layer.id << "] " << info.name << " : " << info.featureCount << " objets, "
                  << types[static_cast<int>(info.geometryType)] << ", " << d.polygons.indices.size() / 3
                  << " triangles\n";
        char line[200];
        std::snprintf(line, sizeof line, "      emprise %.2f %.2f -> %.2f %.2f, origine %.2f %.2f\n",
                      d.extent[0], d.extent[1], d.extent[2], d.extent[3], d.origin[0], d.origin[1]);
        std::cout << line << "      SRS : "
                  << (d.crsWkt.empty() ? "inconnu" : d.crsWkt.substr(0, d.crsWkt.find(',')) + "...") << '\n';
        if (!d.points.empty() || !d.lines.empty()) {
            std::cout << "      (points et lignes non dessinés par cette visionneuse)\n";
        }
    }
    std::cout.flush();
}

void printHelp() {
    std::cout << "\nSouris : glisser gauche = tourner | glisser droit ou Maj+gauche = déplacer\n"
                 "         molette = zoom | clic = sélectionner (attributs en console)\n"
                 "Clavier : T = table | I = couches | N/P = objet suivant/précédent | W = arêtes\n"
                 "          R = recadrer | ÉCHAP = désélectionner | Q = quitter | H = aide\n"
                 "O = ouvrir une couche : taper son chemin dans ce terminal.\n"
              << std::flush;
}

// Comme le frontend : la liste des couches suit les événements du backend.
void onLayerEvent(const geoback::LayerEvent& e) {
    if (e.type == geoback::LayerEventType::Added) {
        const geoback::LayerInfo info = g_manager.getLayerInfo(e.id);
        if (info.kind != geoback::LayerKind::Vector) return;
        const geoback::VectorData& data = g_manager.getVectorData(e.id);
        if (!g_hasReference) {
            g_reference[0] = data.origin[0];
            g_reference[1] = data.origin[1];
            g_hasReference = true;
        }
        ShownLayer layer{e.id, info.name, &data,
                         {data.origin[0] - g_reference[0], data.origin[1] - g_reference[1]},
                         {}, {}, {}, {}, {}, 0};
        buildLayer(layer);
        g_layers.push_back(std::move(layer));
        rebuildPickables();
    } else if (e.type == geoback::LayerEventType::Removed) {
        g_layers.erase(std::remove_if(g_layers.begin(), g_layers.end(),
                                      [&](const ShownLayer& l) { return l.id == e.id; }),
                       g_layers.end());
        if (g_layers.empty()) g_hasReference = false;
        rebuildPickables();
    }
}

bool openFile(const std::string& path) {
    try {
        const geoback::LayerId id = g_manager.importLayer(path);
        std::cout << "Ouvert : " << path << '\n';
        printTable(g_layers.back());
        (void)id;
        return true;
    } catch (const geoback::Error& e) {
        std::cout << "Impossible d'ouvrir " << path << " : " << e.what() << '\n' << std::flush;
        return false;
    }
}

// ---------------------------------------------------------------------------------------
// Caméra en orbite autour d'un point cible (Z vers le haut)
// ---------------------------------------------------------------------------------------

struct Camera {
    float target[3] = {0, 0, 0};
    float distance = 100;
    float yaw = -30;    // rotation autour de Z, en degrés
    float pitch = 55;   // 0 = vue du dessus, 90 = vue rasante
} g_camera;

bool g_edges = false;

void fitView() {
    float minV[3] = {1e30f, 1e30f, 1e30f}, maxV[3] = {-1e30f, -1e30f, -1e30f};
    for (const ShownLayer& layer : g_layers) {
        for (std::size_t i = 0; i < layer.positions.size(); i += 3) {
            for (int k = 0; k < 3; ++k) {
                minV[k] = std::min(minV[k], layer.positions[i + k]);
                maxV[k] = std::max(maxV[k], layer.positions[i + k]);
            }
        }
    }
    if (minV[0] > maxV[0]) return;  // rien à cadrer
    float size = 1;
    for (int k = 0; k < 3; ++k) {
        g_camera.target[k] = (minV[k] + maxV[k]) / 2;
        size = std::max(size, maxV[k] - minV[k]);
    }
    g_camera.distance = size * 1.6f;
    g_camera.yaw = -30;
    g_camera.pitch = 55;
}

void applyCamera(int width, int height) {
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    const double nearPlane = g_camera.distance * 0.01, farPlane = g_camera.distance * 100;
    const double top = nearPlane * std::tan(45.0 / 2 * M_PI / 180);
    const double aspect = height > 0 ? static_cast<double>(width) / height : 1.0;
    glFrustum(-top * aspect, top * aspect, -top, top, nearPlane, farPlane);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslatef(0, 0, -g_camera.distance);
    glRotatef(-g_camera.pitch, 1, 0, 0);
    glRotatef(-g_camera.yaw, 0, 0, 1);
    glTranslatef(-g_camera.target[0], -g_camera.target[1], -g_camera.target[2]);
}

void draw(GLFWwindow* window, bool picking) {
    int width = 0, height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    applyCamera(width, height);
    if (picking) glClearColor(0, 0, 0, 1); else glClearColor(0.93f, 0.95f, 0.97f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);  // sens des triangles non garanti
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1, 1);  // les arêtes passent devant les faces
    for (const ShownLayer& layer : g_layers) {
        if (layer.positions.empty()) continue;
        glVertexPointer(3, GL_FLOAT, 0, layer.positions.data());
        glColorPointer(3, GL_UNSIGNED_BYTE, 0, picking ? layer.pickColors.data() : layer.colors.data());
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(layer.positions.size() / 3));
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDisableClientState(GL_COLOR_ARRAY);
    if (g_edges && !picking) {
        glColor3f(0.2f, 0.2f, 0.25f);
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        for (const ShownLayer& layer : g_layers) {
            glVertexPointer(3, GL_FLOAT, 0, layer.positions.data());
            glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(layer.positions.size() / 3));
        }
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
    glDisableClientState(GL_VERTEX_ARRAY);
}

// Sélection : on redessine chaque objet avec une couleur = son numéro, puis on lit le pixel.
void pick(GLFWwindow* window, double x, double y) {
    int winW = 0, winH = 0, fbW = 0, fbH = 0;
    glfwGetWindowSize(window, &winW, &winH);
    glfwGetFramebufferSize(window, &fbW, &fbH);
    if (winW == 0 || winH == 0) return;
    const int px = static_cast<int>(x * fbW / winW);
    const int py = fbH - 1 - static_cast<int>(y * fbH / winH);
    glDisable(GL_DITHER);
    draw(window, true);
    unsigned char rgb[3] = {0, 0, 0};
    glReadPixels(px, py, 1, 1, GL_RGB, GL_UNSIGNED_BYTE, rgb);
    glEnable(GL_DITHER);
    const std::uint32_t code = rgb[0] | (rgb[1] << 8) | (rgb[2] << 16);
    g_selected = code == 0 || code > g_pickables.size() ? -1 : static_cast<long>(code - 1);
    rebuildColors();
    printSelection();
}

void select(long rank) {
    if (g_pickables.empty()) return;
    const long n = static_cast<long>(g_pickables.size());
    g_selected = ((rank % n) + n) % n;
    rebuildColors();
    printSelection();
}

// ---------------------------------------------------------------------------------------
// Entrées
// ---------------------------------------------------------------------------------------

struct Mouse {
    bool rotating = false, panning = false;
    double pressX = 0, pressY = 0, lastX = 0, lastY = 0;
} g_mouse;

void onMouseButton(GLFWwindow* window, int button, int action, int mods) {
    double x, y;
    glfwGetCursorPos(window, &x, &y);
    if (action == GLFW_PRESS) {
        g_mouse.pressX = g_mouse.lastX = x;
        g_mouse.pressY = g_mouse.lastY = y;
        const bool pan = button == GLFW_MOUSE_BUTTON_RIGHT ||
                         (button == GLFW_MOUSE_BUTTON_LEFT && (mods & GLFW_MOD_SHIFT));
        g_mouse.panning = pan;
        g_mouse.rotating = !pan && button == GLFW_MOUSE_BUTTON_LEFT;
    } else if (action == GLFW_RELEASE) {
        // Un clic sans déplacement = sélection
        if (button == GLFW_MOUSE_BUTTON_LEFT && !(mods & GLFW_MOD_SHIFT) &&
            std::hypot(x - g_mouse.pressX, y - g_mouse.pressY) < 4) {
            pick(window, x, y);
        }
        g_mouse.rotating = g_mouse.panning = false;
    }
}

void onCursor(GLFWwindow*, double x, double y) {
    const float dx = static_cast<float>(x - g_mouse.lastX), dy = static_cast<float>(y - g_mouse.lastY);
    g_mouse.lastX = x;
    g_mouse.lastY = y;
    if (g_mouse.rotating) {
        g_camera.yaw -= dx * 0.4f;
        g_camera.pitch = std::clamp(g_camera.pitch - dy * 0.4f, 0.0f, 89.0f);
    } else if (g_mouse.panning) {
        const float yaw = g_camera.yaw * static_cast<float>(M_PI) / 180;
        const float scale = g_camera.distance * 0.0015f;
        g_camera.target[0] += (-dx * std::cos(yaw) - dy * std::sin(yaw)) * scale;
        g_camera.target[1] += (-dx * std::sin(yaw) + dy * std::cos(yaw)) * scale;
    }
}

void onScroll(GLFWwindow*, double, double dy) {
    g_camera.distance *= static_cast<float>(std::pow(0.88, dy));
}

// Le chemin tapé n'est pas interprété par le shell : on gère nous-mêmes « ~ » et,
// sous WSL, les chemins copiés depuis l'explorateur Windows.
//   ~/dossier/a.gml                          -> $HOME/dossier/a.gml
//   C:\Users\moi\a.gml                      -> /mnt/c/Users/moi/a.gml
//   \\wsl.localhost\Ubuntu\home\moi\a.gml   -> /home/moi/a.gml
std::string toLinuxPath(std::string path) {
    if (path.size() >= 3 && std::isalpha(static_cast<unsigned char>(path[0])) && path[1] == ':' &&
        (path[2] == '\\' || path[2] == '/')) {
        path = std::string("/mnt/") + static_cast<char>(std::tolower(static_cast<unsigned char>(path[0]))) +
               path.substr(2);
    } else if (path.rfind("\\\\wsl", 0) == 0) {  // \\wsl$\Distribution\... ou \\wsl.localhost\...
        const auto share = path.find('\\', 2);                  // fin de « \\wsl.localhost »
        const auto root = share == std::string::npos ? share : path.find('\\', share + 1);
        if (root != std::string::npos) path = path.substr(root);
    }
    std::replace(path.begin(), path.end(), '\\', '/');
    if (path == "~" || path.rfind("~/", 0) == 0) {
        if (const char* home = std::getenv("HOME")) path = home + path.substr(1);
    }
    return path;
}

// Demande un chemin dans le terminal et ouvre la couche. La fenêtre reste figée
// pendant la saisie (lecture bloquante) : suffisant pour une visionneuse de test.
void askPath() {
    std::cout << "\nChemin du fichier à ouvrir (Entrée vide = annuler) : " << std::flush;
    std::string path;
    if (!std::getline(std::cin, path)) return;
    // Espaces et guillemets autour du chemin (copier-coller depuis l'explorateur)
    const auto first = path.find_first_not_of(" \t\"'");
    if (first == std::string::npos) {
        std::cout << "Annulé\n" << std::flush;
        return;
    }
    path = path.substr(first, path.find_last_not_of(" \t\"'\r") - first + 1);
    path = toLinuxPath(path);
    const bool wasEmpty = g_layers.empty();
    if (openFile(path) && wasEmpty) fitView();
}

void onKey(GLFWwindow* window, int key, int, int action, int) {
    if (action != GLFW_PRESS) return;
    switch (key) {
    case GLFW_KEY_Q: glfwSetWindowShouldClose(window, GLFW_TRUE); break;
    case GLFW_KEY_ESCAPE: g_selected = -1; rebuildColors(); break;
    case GLFW_KEY_T: for (const ShownLayer& l : g_layers) printTable(l); break;
    case GLFW_KEY_I: printLayers(); break;
    case GLFW_KEY_N: select(g_selected + 1); break;
    case GLFW_KEY_P: select(g_selected < 0 ? -1 : g_selected - 1); break;
    case GLFW_KEY_W: g_edges = !g_edges; break;
    case GLFW_KEY_R: fitView(); break;
    case GLFW_KEY_H: printHelp(); break;
    case GLFW_KEY_O: askPath(); break;
    default: break;
    }
}


bool savePpm(GLFWwindow* window, const std::string& path) {
    int width = 0, height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    std::ofstream out(path, std::ios::binary);
    out << "P6\n" << width << ' ' << height << "\n255\n";
    for (int row = height - 1; row >= 0; --row) {  // OpenGL lit de bas en haut
        out.write(reinterpret_cast<const char*>(&pixels[static_cast<std::size_t>(row) * width * 3]), width * 3);
    }
    return static_cast<bool>(out);
}

}  // namespace

int main(int argc, char** argv) {
    std::string capture;
    long initialSelection = -1;
    double clickX = -1, clickY = -1;
    std::vector<std::string> files;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--capture" && i + 1 < argc) capture = argv[++i];
        else if (arg == "--select" && i + 1 < argc) initialSelection = std::atol(argv[++i]);
        else if (arg == "--clic" && i + 2 < argc) { clickX = std::atof(argv[++i]); clickY = std::atof(argv[++i]); }
        else if (arg == "--aretes") g_edges = true;
        else files.push_back(arg);
    }

    g_manager.setListener(onLayerEvent);
    for (const std::string& f : files) openFile(f);
    if (!capture.empty() && g_layers.empty()) return 1;

    if (!glfwInit()) {
        std::cerr << "GLFW : initialisation impossible (pas d'affichage ?)\n";
        return 1;
    }
    if (!capture.empty()) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    GLFWwindow* window = glfwCreateWindow(1100, 750, "geoback - visionneuse CityGML 3D", nullptr, nullptr);
    if (!window) {
        std::cerr << "GLFW : fenêtre impossible\n";
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    glfwSetMouseButtonCallback(window, onMouseButton);
    glfwSetCursorPosCallback(window, onCursor);
    glfwSetScrollCallback(window, onScroll);
    glfwSetKeyCallback(window, onKey);

    fitView();
    if (initialSelection >= 0) select(initialSelection);

    if (!capture.empty()) {
        if (clickX >= 0) pick(window, clickX, clickY);
        draw(window, false);
        const bool ok = savePpm(window, capture);
        std::cout << (ok ? "Image écrite : " : "Échec de l'écriture : ") << capture << '\n';
        glfwDestroyWindow(window);
        glfwTerminate();
        return ok ? 0 : 1;
    }

    printLayers();
    printHelp();
    while (!glfwWindowShouldClose(window)) {
        draw(window, false);
        glfwSwapBuffers(window);
        glfwWaitEvents();
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
