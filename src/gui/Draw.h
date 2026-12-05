// Draw.h - small raylib helpers: track-to-screen mapping, track drawing, buttons, picking.
// Procedural scenery from simple shapes (no image assets): grass, trees, asphalt roads with
// kerbs and lane markings, dirt shortcuts, barriers on blocked roads, flags/gates/stations.
#pragma once
#include "core/Graph.h"
#include "raylib.h"
#include <vector>

namespace gui {

constexpr int kWidth = 1280, kHeight = 800;

// Maps track coordinates into a screen rectangle, keeping the aspect ratio.
struct View {
    Rectangle area{0, 0, 0, 0};
    double minX = 0, minY = 0, scale = 1, offX = 0, offY = 0;
    Vector2 toScreen(double x, double y) const;
    Vector2 vertex(const racing::Graph& g, int v) const;
};
View fitView(const racing::Graph& g, Rectangle area);

Color vertexColor(racing::VertexType t);
Color racerColor(int racerId);
const char* vertexTypeName(racing::VertexType t);

// Draws all edges and vertices. vertexTint (optional, per vertex, alpha 0 = none) overlays state colours.
// showIds = draw small vertex-id numbers (Explorer / Lab only; hidden on the race map).
void drawTrack(const racing::Graph& g, const View& view, const std::vector<Color>* vertexTint = nullptr,
               bool showIds = false);
void drawEdge(const racing::Graph& g, const View& view, int e, Color color, float thick);
void drawPath(const racing::Graph& g, const View& view, const std::vector<int>& edges, Color color, float thick);
void drawLegend(int x, int y);
// Top-down car rotated to angleDeg (0 = pointing right); nitro adds a flame, player gets a ring.
void drawCar(Vector2 pos, float angleDeg, Color color, bool nitro, bool player);

// Text with the GUI fonts (DejaVu Sans; bold for titles >= 26 px; DejaVu Sans Mono for tables).
// Falls back to raylib's built-in font if the TTF files are missing.
void loadFonts();
void unloadFonts();
void drawText(const char* text, int x, int y, int size, Color color);
void drawMono(const char* text, int x, int y, int size, Color color);   // fixed width -> aligned columns
int measureText(const char* text, int size);

// Immediate-mode button: draws it and returns true on the frame it is clicked.
bool button(Rectangle r, const char* label, bool selected = false);
void label(int x, int y, const char* text, int size = 18, Color color = DARKGRAY);
void panel(Rectangle r);
void drawBackdrop();   // dark racing background for every screen

int pickVertex(const racing::Graph& g, const View& view, Vector2 mouse);   // -1 if none within 12 px
int pickEdge(const racing::Graph& g, const View& view, Vector2 mouse);     // -1 if none within 6 px

} // namespace gui
