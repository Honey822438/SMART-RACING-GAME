// Draw.cpp - implementation of the drawing / picking helpers.
#include "gui/Draw.h"
#include <cmath>
#include <algorithm>
#include <string>

namespace gui {
using namespace racing;

// ---------- fonts ----------
namespace {
Font gSans, gBold, gMono;
bool gFontsLoaded = false;
const char* kFontDir = "/usr/share/fonts/truetype/dejavu/";

Font loadOr(const char* file) {
    std::string path = std::string(kFontDir) + file;
    if (!FileExists(path.c_str())) return GetFontDefault();
    Font f = LoadFontEx(path.c_str(), 48, nullptr, 0);         // ASCII glyphs rendered at 48 px
    SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);      // smooth when scaled down
    return f;
}
const Font& sansFor(int size) { return size >= 26 ? gBold : gSans; }
} // namespace

void loadFonts() {
    gSans = loadOr("DejaVuSans.ttf");
    gBold = loadOr("DejaVuSans-Bold.ttf");
    gMono = loadOr("DejaVuSansMono.ttf");
    gFontsLoaded = true;
}

void unloadFonts() {
    if (!gFontsLoaded) return;
    for (Font* f : {&gSans, &gBold, &gMono})
        if (f->texture.id != GetFontDefault().texture.id) UnloadFont(*f);
    gFontsLoaded = false;
}

// DejaVu is larger than raylib's pixel font at the same size, so sizes are scaled by 0.85.
static float scaled(int size) { return size * 0.85f; }

// Dark racing theme: screens were written with dark text for a white page. Instead of editing
// every call, dark/grey text colours are mapped to light ones here (titles become gold).
static Color themed(Color c) {
    if (c.r == DARKBLUE.r && c.g == DARKBLUE.g && c.b == DARKBLUE.b) return Color{255, 196, 40, c.a};
    int lum = (30 * c.r + 59 * c.g + 11 * c.b) / 100;
    int spread = std::max({c.r, c.g, c.b}) - std::min({c.r, c.g, c.b});
    if (lum < 90) return Color{238, 238, 240, c.a};                          // black / dark grey -> white
    if (lum < 170 && spread < 40) return Color{170, 176, 188, c.a};          // grey -> light grey
    return c;
}

void drawText(const char* text, int x, int y, int size, Color color) {
    color = themed(color);
    if (!gFontsLoaded) { DrawText(text, x, y, size, color); return; }
    DrawTextEx(sansFor(size), text, {(float)x, (float)y}, scaled(size), 0.5f, color);
}

void drawMono(const char* text, int x, int y, int size, Color color) {
    color = themed(color);
    if (!gFontsLoaded) { DrawText(text, x, y, size, color); return; }
    DrawTextEx(gMono, text, {(float)x, (float)y}, scaled(size), 0.f, color);
}

int measureText(const char* text, int size) {
    if (!gFontsLoaded) return MeasureText(text, size);
    return (int)MeasureTextEx(sansFor(size), text, scaled(size), 0.5f).x;
}

Vector2 View::toScreen(double x, double y) const {
    return {static_cast<float>(area.x + offX + (x - minX) * scale),
            static_cast<float>(area.y + offY + (y - minY) * scale)};
}
Vector2 View::vertex(const Graph& g, int v) const { return toScreen(g.vertex(v).x, g.vertex(v).y); }

View fitView(const Graph& g, Rectangle area) {
    View v; v.area = area;
    if (g.vertexCount() == 0) return v;
    double maxX = g.vertex(0).x, maxY = g.vertex(0).y;
    v.minX = maxX; v.minY = maxY;
    for (const Vertex& p : g.vertices()) {
        v.minX = std::fmin(v.minX, p.x); v.minY = std::fmin(v.minY, p.y);
        maxX = std::fmax(maxX, p.x);     maxY = std::fmax(maxY, p.y);
    }
    const double pad = 30;
    double w = std::fmax(maxX - v.minX, 1), h = std::fmax(maxY - v.minY, 1);
    v.scale = std::fmin((area.width - 2 * pad) / w, (area.height - 2 * pad) / h);
    v.offX = pad + ((area.width - 2 * pad) - w * v.scale) / 2;
    v.offY = pad + ((area.height - 2 * pad) - h * v.scale) / 2;
    return v;
}

Color vertexColor(VertexType t) {
    switch (t) {
        case VertexType::Start:        return GREEN;
        case VertexType::Finish:       return BLACK;
        case VertexType::Checkpoint:   return BLUE;
        case VertexType::Intersection: return GRAY;
        case VertexType::FuelStation:  return ORANGE;
        case VertexType::NitroPickup:  return PURPLE;
        case VertexType::DeadEnd:      return MAROON;
    }
    return GRAY;
}

Color racerColor(int id) {
    static const Color c[] = {RED, DARKBLUE, DARKGREEN, GOLD, MAGENTA, BROWN};
    return c[id % 6];
}

const char* vertexTypeName(VertexType t) {
    switch (t) {
        case VertexType::Start: return "Start";        case VertexType::Finish: return "Finish";
        case VertexType::Checkpoint: return "Checkpoint"; case VertexType::Intersection: return "Intersection";
        case VertexType::FuelStation: return "Fuel station"; case VertexType::NitroPickup: return "Nitro";
        case VertexType::DeadEnd: return "Dead end";
    }
    return "?";
}

// Dashed line: 10 px dash, 6 px gap.
static void dashedLine(Vector2 a, Vector2 b, float thick, Color col) {
    float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
    if (len < 1) return;
    for (float s = 0; s < len; s += 16) {
        float e = std::fmin(s + 10, len);
        DrawLineEx({a.x + dx * s / len, a.y + dy * s / len}, {a.x + dx * e / len, a.y + dy * e / len}, thick, col);
    }
}

void drawEdge(const Graph& g, const View& view, int e, Color color, float thick) {
    const Edge& ed = g.edge(e);
    Vector2 a = view.vertex(g, ed.from), b = view.vertex(g, ed.to);
    if (ed.isShortcut) dashedLine(a, b, thick, color);
    else DrawLineEx(a, b, thick, color);
    if (ed.directed) {   // small arrow head near the target
        float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
        if (len > 20) {
            float ux = dx / len, uy = dy / len;
            Vector2 tip{b.x - ux * 12, b.y - uy * 12};
            DrawTriangle(tip, {tip.x - ux * 10 + uy * 5, tip.y - uy * 10 - ux * 5},
                         {tip.x - ux * 10 - uy * 5, tip.y - uy * 10 + ux * 5}, color);
        }
    }
}

// ---------- "realistic" scenery, all procedural (simple shapes only) ----------
namespace {
constexpr float kRoad = 18.f;                       // asphalt width in pixels
const Color kGrass{86, 150, 72, 255}, kGrassDark{74, 134, 62, 255};
const Color kAsphalt{62, 64, 70, 255}, kDirt{150, 112, 70, 255}, kKerb{235, 235, 235, 255};

float segDist(Vector2 p, Vector2 a, Vector2 b) {
    float dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
    float t = l2 > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2 : 0;
    t = std::fmax(0.f, std::fmin(1.f, t));
    float px = a.x + t * dx - p.x, py = a.y + t * dy - p.y;
    return std::sqrt(px * px + py * py);
}
unsigned hash2(int x, int y) { unsigned h = 2166136261u ^ (unsigned)x * 16777619u; h ^= (unsigned)y * 2654435761u; return h * 2246822519u; }

// Grass with mown stripes and trees placed deterministically away from the roads.
void drawScenery(const Graph& g, const View& view) {
    Rectangle a = view.area;
    DrawRectangleRec(a, kGrass);
    for (float x = a.x; x < a.x + a.width; x += 60)
        DrawRectangle((int)x, (int)a.y, 30, (int)a.height, kGrassDark);
    for (int gx = 0; gx < (int)(a.width / 34); ++gx)
        for (int gy = 0; gy < (int)(a.height / 34); ++gy) {
            unsigned h = hash2(gx, gy);
            if (h % 5 != 0) continue;
            Vector2 p{a.x + gx * 34.f + (h >> 8) % 20, a.y + gy * 34.f + (h >> 16) % 20};
            bool nearRoad = false;
            for (const Edge& e : g.edges())
                if (segDist(p, view.vertex(g, e.from), view.vertex(g, e.to)) < kRoad + 14) { nearRoad = true; break; }
            for (const Vertex& v : g.vertices())
                if (!nearRoad && segDist(p, view.vertex(g, v.id), view.vertex(g, v.id)) < 34) nearRoad = true;
            if (nearRoad || p.x > a.x + a.width - 12 || p.y > a.y + a.height - 12) continue;
            float r = 6 + (h >> 24) % 5;
            DrawCircleV({p.x + 3, p.y + 3}, r, Fade(BLACK, 0.18f));          // shadow
            DrawCircleV(p, r, Color{40, 105, 45, 255});
            DrawCircleV({p.x - r / 3, p.y - r / 3}, r * 0.55f, Color{62, 132, 60, 255});
        }
}

void dashedCenter(Vector2 a, Vector2 b, Color col) {
    float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
    if (len < 1) return;
    for (float s = 12; s < len - 12; s += 18) {
        float e = std::fmin(s + 9, len - 12);
        DrawLineEx({a.x + dx * s / len, a.y + dy * s / len}, {a.x + dx * e / len, a.y + dy * e / len}, 2, col);
    }
}

// Small flag on a pole; checkered = finish.
void drawFlag(Vector2 p, Color c, bool checkered) {
    DrawLineEx({p.x + 10, p.y + 4}, {p.x + 10, p.y - 26}, 2, DARKGRAY);
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 3; ++j) {
        Color cc = checkered ? (((i + j) % 2) ? BLACK : WHITE) : c;
        DrawRectangle((int)p.x + 11 + i * 4, (int)p.y - 26 + j * 4, 4, 4, cc);
    }
    DrawRectangleLines((int)p.x + 11, (int)p.y - 26, 16, 12, DARKGRAY);
}
} // namespace

void drawTrack(const Graph& g, const View& view, const std::vector<Color>* tint, bool showIds) {
    drawScenery(g, view);
    // Pass 1: kerbs (white border), pass 2: road surface, pass 3: markings / hazards.
    for (const Edge& e : g.edges()) DrawLineEx(view.vertex(g, e.from), view.vertex(g, e.to), kRoad + 6, kKerb);
    for (const Vertex& v : g.vertices()) DrawCircleV(view.vertex(g, v.id), (kRoad + 6) / 2, kKerb);
    for (const Edge& e : g.edges())
        DrawLineEx(view.vertex(g, e.from), view.vertex(g, e.to), kRoad, e.isShortcut ? kDirt : kAsphalt);
    for (const Vertex& v : g.vertices()) DrawCircleV(view.vertex(g, v.id), kRoad / 2, kAsphalt);
    for (const Edge& e : g.edges()) {
        Vector2 a = view.vertex(g, e.from), b = view.vertex(g, e.to);
        Vector2 mid{(a.x + b.x) / 2, (a.y + b.y) / 2};
        if (!e.isShortcut) dashedCenter(a, b, Fade(WHITE, 0.8f));   // shortcuts = plain dirt (see legend)
        if (g.obstaclePenalty(e.id) > 0 && e.status != EdgeStatus::Blocked) {       // oil spill / speed limit
            DrawCircleV(mid, 9, Fade(BLACK, 0.75f));
            DrawCircleV({mid.x + 6, mid.y + 3}, 6, Fade(BLACK, 0.75f));
            DrawCircleLinesV(mid, 12, ORANGE);
            drawText("!", (int)mid.x - 2, (int)mid.y - 7, 16, ORANGE);
        }
        if (e.status == EdgeStatus::Blocked) {                                       // red/white barrier
            DrawLineEx(a, b, kRoad, Fade(RED, 0.35f));
            float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
            if (len > 0) {
                float nx = -dy / len * 14, ny = dx / len * 14;
                DrawLineEx({mid.x - nx, mid.y - ny}, {mid.x + nx, mid.y + ny}, 7, RED);
                DrawLineEx({mid.x - nx * 0.5f, mid.y - ny * 0.5f}, {mid.x + nx * 0.5f, mid.y + ny * 0.5f}, 7, WHITE);
            }
        }
    }
    // Directed roads: white arrows painted on the asphalt.
    for (const Edge& e : g.edges()) if (e.directed) {
        Vector2 a = view.vertex(g, e.from), b = view.vertex(g, e.to);
        float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy);
        if (len < 30) continue;
        float ux = dx / len, uy = dy / len;
        Vector2 tip{(a.x + b.x) / 2 + ux * 8, (a.y + b.y) / 2 + uy * 8};
        DrawTriangle(tip, {tip.x - ux * 12 + uy * 6, tip.y - uy * 12 - ux * 6}, {tip.x - ux * 12 - uy * 6, tip.y - uy * 12 + ux * 6}, WHITE);
    }
    // Points of interest.
    for (const Vertex& v : g.vertices()) {
        Vector2 p = view.vertex(g, v.id);
        if (tint && (*tint)[v.id].a > 0) DrawCircleV(p, 14, (*tint)[v.id]);
        float alpha = v.active ? 1.f : 0.35f;
        switch (v.type) {
            case VertexType::Start:  drawFlag({p.x - 38, p.y}, GREEN, false); DrawCircleV(p, 5, GREEN); break;   // flag on the left
            case VertexType::Finish: drawFlag(p, BLACK, true);
                for (int i = -2; i < 2; ++i) for (int j = -1; j < 1; ++j)
                    DrawRectangle((int)p.x + i * 5, (int)p.y + j * 5, 5, 5, ((i + j) & 1) ? BLACK : WHITE);
                break;
            case VertexType::Checkpoint:
                DrawRing(p, 7, 10, 0, 360, 24, Fade(SKYBLUE, alpha));
                DrawCircleV({p.x + 15, p.y - 15}, 8, BLUE);
                DrawCircleLinesV({p.x + 15, p.y - 15}, 8, WHITE);
                drawText(TextFormat("%d", v.checkpointOrder), (int)p.x + 15 - measureText(TextFormat("%d", v.checkpointOrder), 12) / 2,
                         (int)p.y - 21, 12, WHITE);
                break;
            case VertexType::FuelStation: {                    // little station building with a pump
                Rectangle r{p.x + 10, p.y - 24, 28, 16};
                DrawRectangleRec(r, Fade(ORANGE, alpha));
                DrawRectangleLinesEx(r, 1, DARKBROWN);
                drawText("FUEL", (int)r.x + 2, (int)r.y + 2, 11, Fade(BLACK, alpha));
                DrawCircleV(p, 6, Fade(ORANGE, alpha));
                if (!v.active) drawText("CLOSED", (int)r.x - 4, (int)r.y - 12, 10, RED);
                break;
            }
            case VertexType::NitroPickup:
                DrawPoly(p, 4, 9, 45, Fade(PURPLE, alpha));
                drawText("N", (int)p.x - 4, (int)p.y - 7, 13, WHITE);
                break;
            case VertexType::DeadEnd:
                DrawRectangle((int)p.x - 10, (int)p.y - 4, 20, 8, RED);
                DrawRectangle((int)p.x - 4, (int)p.y - 4, 8, 8, WHITE);
                break;
            case VertexType::Intersection: break;
        }
        if (showIds && v.type != VertexType::Checkpoint)
            drawText(TextFormat("%d", v.id), (int)p.x - 20, (int)p.y + 8, 11, Fade(WHITE, 0.85f));
    }
}

// Top-down car: body, windows, wheels, rotated to `angleDeg`; optional nitro flame.
void drawCar(Vector2 pos, float angleDeg, Color color, bool nitro, bool player) {
    float rad = angleDeg * DEG2RAD, cs = std::cos(rad), sn = std::sin(rad);
    auto at = [&](float fx, float fy) { return Vector2{pos.x + fx * cs - fy * sn, pos.y + fx * sn + fy * cs}; };
    auto part = [&](float fx, float fy, float w, float h, Color c) {
        Vector2 q = at(fx, fy);
        DrawRectanglePro({q.x, q.y, w, h}, {w / 2, h / 2}, angleDeg, c);
    };
    if (nitro) {
        Vector2 tail = at(-15, 0);
        DrawCircleV(at(-20, 0), 5, Fade(ORANGE, 0.8f));
        DrawCircleV(tail, 4, Fade(YELLOW, 0.9f));
    }
    part(2, 2, 26, 14, Fade(BLACK, 0.3f));                      // shadow
    for (float fx : {-7.f, 7.f}) for (float fy : {-7.f, 7.f}) part(fx, fy, 7, 3, BLACK);   // wheels
    part(0, 0, 24, 12, color);                                    // body
    part(4, 0, 6, 10, Color{170, 210, 240, 255});                 // windscreen
    part(-6, 0, 4, 9, Color{120, 160, 190, 255});                 // rear window
    part(11, 0, 2, 10, Fade(WHITE, 0.6f));                        // front bumper / lights
    if (player) DrawCircleLinesV(pos, 17, YELLOW);
}

void drawPath(const Graph& g, const View& view, const std::vector<int>& edges, Color color, float thick) {
    for (int e : edges) drawEdge(g, view, e, color, thick);
}

void drawLegend(int x, int y) {
    const VertexType types[] = {VertexType::Start, VertexType::Finish, VertexType::Checkpoint, VertexType::FuelStation,
                                VertexType::NitroPickup, VertexType::DeadEnd, VertexType::Intersection};
    for (VertexType t : types) {
        DrawCircle(x + 6, y + 8, 6, vertexColor(t));
        drawText(vertexTypeName(t), x + 18, y, 14, DARKGRAY);
        x += measureText(vertexTypeName(t), 14) + 34;
    }
    drawText("barrier = blocked, black spot = hazard, brown road = shortcut", x, y, 14, GRAY);
}

// Racing-style button: dark carbon body, red stripe on the left, orange when selected.
bool button(Rectangle r, const char* text, bool selected) {
    bool hover = CheckCollisionPointRec(GetMousePosition(), r);
    Color body = selected ? Color{200, 40, 40, 255} : hover ? Color{58, 62, 74, 255} : Color{38, 41, 50, 255};
    DrawRectangleRec({r.x + 3, r.y + 3, r.width, r.height}, Fade(BLACK, 0.4f));   // drop shadow
    DrawRectangleRec(r, body);
    DrawRectangle((int)r.x, (int)r.y, 5, (int)r.height, selected ? Color{255, 196, 40, 255} : Color{220, 40, 40, 255});
    DrawRectangleLinesEx(r, 1, hover || selected ? Color{255, 196, 40, 255} : Color{80, 85, 100, 255});
    int fs = 18;
    drawText(text, (int)(r.x + (r.width - measureText(text, fs)) / 2), (int)(r.y + (r.height - fs) / 2), fs, WHITE);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void label(int x, int y, const char* text, int size, Color color) { drawText(text, x, y, size, color); }

void panel(Rectangle r) {
    DrawRectangleRec(r, Color{24, 26, 32, 235});
    DrawRectangleLinesEx(r, 2, Color{70, 75, 90, 255});
}

// Full-window race backdrop: dark tarmac, faint speed streaks, checkered band on top,
// red/white kerb band at the bottom. Drawn first every frame (replaces the white page).
void drawBackdrop() {
    ClearBackground(Color{18, 20, 26, 255});
    for (int i = 0; i < 40; ++i) {                                   // deterministic diagonal streaks
        unsigned h = hash2(i, 7);
        float x = (float)(h % kWidth), y = (float)((h >> 11) % kHeight), len = 60.f + (h >> 22) % 140;
        DrawLineEx({x, y}, {x + len, y - len * 0.25f}, 2, Color{40, 44, 54, 255});
    }
    for (int i = 0; i * 10 < kWidth; ++i)                           // checkered flag band
        for (int j = 0; j < 2; ++j)
            DrawRectangle(i * 10, j * 5, 10, 5, ((i + j) & 1) ? Color{230, 230, 230, 255} : Color{20, 20, 20, 255});
    for (int i = 0; i * 24 < kWidth; ++i)                           // kerb band
        DrawRectangle(i * 24, kHeight - 6, 24, 6, (i & 1) ? Color{230, 230, 230, 255} : Color{210, 30, 30, 255});
}

int pickVertex(const Graph& g, const View& view, Vector2 m) {
    int best = -1; float bestD = 12 * 12;
    for (const Vertex& v : g.vertices()) {
        Vector2 p = view.vertex(g, v.id);
        float d = (p.x - m.x) * (p.x - m.x) + (p.y - m.y) * (p.y - m.y);
        if (d <= bestD) { bestD = d; best = v.id; }
    }
    return best;
}

int pickEdge(const Graph& g, const View& view, Vector2 m) {
    int best = -1; float bestD = 6;
    for (const Edge& e : g.edges()) {
        Vector2 a = view.vertex(g, e.from), b = view.vertex(g, e.to);
        float dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy;
        float t = len2 > 0 ? ((m.x - a.x) * dx + (m.y - a.y) * dy) / len2 : 0;
        t = std::fmax(0.f, std::fmin(1.f, t));
        float px = a.x + t * dx - m.x, py = a.y + t * dy - m.y, d = std::sqrt(px * px + py * py);
        if (d < bestD) { bestD = d; best = e.id; }
    }
    return best;
}

} // namespace gui
