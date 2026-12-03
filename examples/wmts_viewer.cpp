// Visionneuse de test : charge un (ou deux) flux WMTS et les affiche dans une texture OpenGL.
//
//   ./wmts_viewer URL COUCHE [--overlay COUCHE2] [--center LON LAT] [--size METRES]
//
//   Exemple (photo aérienne + cadastre, centré sur Paris) :
//   ./wmts_viewer "https://data.geopf.fr/wmts?SERVICE=WMTS&VERSION=1.0.0&REQUEST=GetCapabilities"
//        ORTHOIMAGERY.ORTHOPHOTOS --overlay CADASTRALPARCELS.PARCELLAIRE_EXPRESS
//        --center 2.2945 48.8584 --size 600
//
//   Souris : glisser = déplacer | molette = zoom
//   Clavier : R = vue complète | T = incliner / remettre à plat | flèches haut/bas = inclinaison
//             O = afficher / masquer la superposition | ESC = quitter
// OpenGL "legacy" volontairement (pas de shader, pas de loader) pour rester minimal.
#include "geoback/wmts.hpp"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using geoback::WmtsClient;
using geoback::wmts::BBox;

static BBox   g_view, g_full;       // zone visible / emprise totale (CRS du flux)
static bool   g_dirty = true;       // true => il faut recharger les images
static bool   g_drag = false;
static double g_lastX = 0, g_lastY = 0;
static int    g_winW = 900, g_winH = 700;
static float  g_tilt = 0.f;         // inclinaison en degrés (0 = vue à plat)
static bool   g_showOverlay = true;

static double vw() { return g_view.maxX - g_view.minX; }
static double vh() { return g_view.maxY - g_view.minY; }

// Ajuste la vue pour que son ratio = celui de la fenêtre (sinon image déformée).
static void fitAspect(BBox& b, double aspect) {
    double w = b.maxX - b.minX, h = b.maxY - b.minY, cx = (b.minX + b.maxX) / 2, cy = (b.minY + b.maxY) / 2;
    if (w / h < aspect) w = h * aspect; else h = w / aspect;
    b = {cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2};
}

// lon/lat (degrés) -> Web Mercator (EPSG:3857, mètres)
static void lonLatToMercator(double lon, double lat, double& x, double& y) {
    const double R = 6378137.0, d2r = M_PI / 180.0;
    x = R * lon * d2r;
    y = R * std::log(std::tan(M_PI / 4 + lat * d2r / 2));
}

static void onScroll(GLFWwindow*, double, double yoff) {
    double cx, cy; glfwGetCursorPos(glfwGetCurrentContext(), &cx, &cy);
    double wx = g_view.minX + cx / g_winW * vw();          // point sous le curseur
    double wy = g_view.maxY - cy / g_winH * vh();
    double f = yoff > 0 ? 0.8 : 1.25;                       // zoom avant / arrière
    g_view = {wx - (wx - g_view.minX) * f, wy - (wy - g_view.minY) * f,
              wx + (g_view.maxX - wx) * f, wy + (g_view.maxY - wy) * f};
    g_dirty = true;
}
static void onButton(GLFWwindow* w, int btn, int act, int) {
    if (btn == GLFW_MOUSE_BUTTON_LEFT) { g_drag = (act == GLFW_PRESS); glfwGetCursorPos(w, &g_lastX, &g_lastY); }
}
static void onMove(GLFWwindow*, double x, double y) {
    if (!g_drag) return;
    double dx = x - g_lastX, dy = y - g_lastY; g_lastX = x; g_lastY = y;
    double mx = dx / g_winW * vw(), my = dy / g_winH * vh();
    g_view.minX -= mx; g_view.maxX -= mx;                   // la carte suit la souris
    g_view.minY += my; g_view.maxY += my;
    g_dirty = true;
}
static void onKey(GLFWwindow*, int key, int, int act, int) {
    if (act == GLFW_RELEASE) return;
    if (key == GLFW_KEY_T && act == GLFW_PRESS) g_tilt = (g_tilt > 0.f) ? 0.f : 55.f;
    if (key == GLFW_KEY_UP)   g_tilt = std::min(g_tilt + 3.f, 75.f);
    if (key == GLFW_KEY_DOWN) g_tilt = std::max(g_tilt - 3.f, 0.f);
    if (key == GLFW_KEY_O && act == GLFW_PRESS) g_showOverlay = !g_showOverlay;
}

// Envoie une Image du back vers une texture OpenGL.
static void uploadTexture(GLuint tex, const geoback::wmts::Image& img) {
    GLenum fmt = (img.bands == 4) ? GL_RGBA : GL_RGB;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);                  // obligatoire si 3 bandes
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, fmt, img.width, img.height, 0, fmt, GL_UNSIGNED_BYTE, img.pixels.data());
}
static GLuint makeTexture() {
    GLuint t = 0; glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return t;
}
// t=0 = 1re ligne de l'image = HAUT de la carte, donc pas d'inversion à faire.
static void drawQuad(GLuint tex, float hw) {
    glBindTexture(GL_TEXTURE_2D, tex);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex3f(-hw,  1, 0);
    glTexCoord2f(1, 0); glVertex3f( hw,  1, 0);
    glTexCoord2f(1, 1); glVertex3f( hw, -1, 0);
    glTexCoord2f(0, 1); glVertex3f(-hw, -1, 0);
    glEnd();
}

int main(int argc, char** argv) {
    std::string url, layer, overlay;
    bool hasCenter = false; double lon = 0, lat = 0, sizeM = 1000;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--overlay" && i + 1 < argc)        overlay = argv[++i];
        else if (a == "--center" && i + 2 < argc)    { lon = atof(argv[++i]); lat = atof(argv[++i]); hasCenter = true; }
        else if (a == "--size" && i + 1 < argc)      sizeM = atof(argv[++i]);
        else if (url.empty())                        url = a;
        else if (layer.empty())                      layer = a;
    }
    if (url.empty()) url = "http://localhost:8089/WMTSCapabilities.xml";

    // ---- 1. Partie back : ouvrir le(s) flux ----
    if (layer.empty()) {
        std::string err;
        auto layers = WmtsClient::listLayers(url, &err);
        if (layers.empty()) { std::cerr << "listLayers : " << err << "\n"; return 1; }
        for (auto& l : layers) std::cout << " - " << l.id << " : " << l.title << "\n";
        layer = layers[0].id;
    }
    WmtsClient base, over;
    if (!base.open({url, layer})) { std::cerr << "open : " << base.lastError() << "\n"; return 1; }
    auto info = base.info();
    g_full = info.extent;
    std::cout << "Couche '" << layer << "' ouverte\n";
    bool haveOverlay = false;
    if (!overlay.empty()) {
        haveOverlay = over.open({url, overlay});
        if (haveOverlay) std::cout << "Superposition '" << overlay << "' ouverte\n";
        else std::cerr << "Superposition impossible : " << over.lastError() << "\n";
    }

    // ---- 2. Fenêtre OpenGL ----
    if (!glfwInit()) { std::cerr << "glfwInit a échoué (pas d'affichage ?)\n"; return 1; }
    GLFWwindow* win = glfwCreateWindow(g_winW, g_winH, "Test WMTS", nullptr, nullptr);
    if (!win) { std::cerr << "Fenêtre impossible\n"; glfwTerminate(); return 1; }
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);
    glfwSetScrollCallback(win, onScroll);
    glfwSetMouseButtonCallback(win, onButton);
    glfwSetCursorPosCallback(win, onMove);
    glfwSetKeyCallback(win, onKey);

    GLuint texBase = makeTexture(), texOver = makeTexture();
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);                                     // transparence (superposition, hors couche)
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    g_view = g_full;
    glfwGetWindowSize(win, &g_winW, &g_winH);
    if (hasCenter) {
        if (info.crsWkt.find("3857") != std::string::npos || info.crsWkt.find("Pseudo") != std::string::npos) {
            double x, y; lonLatToMercator(lon, lat, x, y);
            double w = sizeM, h = sizeM * g_winH / g_winW;
            g_view = {x - w / 2, y - h / 2, x + w / 2, y + h / 2};
        } else {
            std::cerr << "--center ignoré : la couche n'est pas en EPSG:3857\n";
        }
    }
    fitAspect(g_view, double(g_winW) / g_winH);

    while (!glfwWindowShouldClose(win)) {
        glfwGetWindowSize(win, &g_winW, &g_winH);
        if (g_winW < 1 || g_winH < 1) { glfwPollEvents(); continue; }
        if (glfwGetKey(win, GLFW_KEY_ESCAPE) == GLFW_PRESS) break;
        if (glfwGetKey(win, GLFW_KEY_R) == GLFW_PRESS) { g_view = g_full; fitAspect(g_view, double(g_winW) / g_winH); g_dirty = true; }

        // Recharge seulement quand la vue a changé ET que la souris est relâchée
        // (readRegion bloque le temps du téléchargement des tuiles).
        if (g_dirty && !g_drag) {
            fitAspect(g_view, double(g_winW) / g_winH);
            int tw = std::min(g_winW, 2048), th = std::min(g_winH, 2048);
            glfwSetWindowTitle(win, "Test WMTS - chargement...");
            // ---- C'est ici que le back passe le relais à OpenGL ----
            auto img = base.readRegion(g_view, tw, th);
            if (img.empty()) std::cerr << "readRegion : " << base.lastError() << "\n";
            else uploadTexture(texBase, img);
            if (haveOverlay) {
                auto img2 = over.readRegion(g_view, tw, th);
                if (img2.empty()) std::cerr << "readRegion (superposition) : " << over.lastError() << "\n";
                else uploadTexture(texOver, img2);
            }
            glfwSetWindowTitle(win, "Test WMTS");
            g_dirty = false;
        }

        // ---- Dessin ----
        int fw, fh; glfwGetFramebufferSize(win, &fw, &fh);
        glViewport(0, 0, fw, fh);
        glClearColor(0.15f, 0.15f, 0.15f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);

        const float aspect = float(g_winW) / g_winH;
        glMatrixMode(GL_PROJECTION); glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);  glLoadIdentity();
        float halfW = 1.f;                                   // à plat : l'image remplit la fenêtre
        if (g_tilt > 0.f) {                                  // inclinée : perspective, la carte est un plan
            halfW = aspect;
            const float n = 0.1f, f = 20.f, t = n * std::tan(20.f * float(M_PI) / 180.f);
            glMatrixMode(GL_PROJECTION);
            glFrustum(-t * aspect, t * aspect, -t, t, n, f);
            glMatrixMode(GL_MODELVIEW);
            glTranslatef(0.f, 0.f, -2.6f);
            glRotatef(-g_tilt, 1.f, 0.f, 0.f);
        }
        glColor4f(1, 1, 1, 1);
        drawQuad(texBase, halfW);
        if (haveOverlay && g_showOverlay) drawQuad(texOver, halfW);

        glfwSwapBuffers(win);
        glfwPollEvents();
    }
    glDeleteTextures(1, &texBase); glDeleteTextures(1, &texOver);
    glfwDestroyWindow(win);
    glfwTerminate();
    return 0;
}