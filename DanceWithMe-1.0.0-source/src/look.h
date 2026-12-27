#pragma once
// The row DANCE (Y), painted as one picture in the look of the game's own rows (GREET, LOCALS): heavy narrow letters with a
// soft dark edge, the button white with a dark letter. Kerosene's own letters come out thin on some setups, so not those.
// Sizes are in units (1080 to the window's height), measured in pictures of the game.
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace look {
constexpr float WIDTH = 260, HEIGHT = 44, BUTTON_X = 230, GAP = 26;  // the middle of the button; from there to the word's end
enum Button { ROUND, TRIANGLE, KEY, CROSS, SPACE, RING };
struct Picture { int w = 0, h = 0; std::vector<uint32_t> rgba; };
struct Sheet {  // how much of each point is covered, 0 to 255
    int w, h; std::vector<uint8_t> v;
    Sheet(int a, int b) : w(a), h(b), v(static_cast<size_t>(a) * b) {}
};
// Text in white; X is its left, middle or right (align -1, 0, 1), Y the middle of its capitals. Returns its width
inline float text(Sheet* to, const wchar_t* t, const wchar_t* face, float em, float x, float y, int align, float stretch = 1) {
    const HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return 0;
    HFONT font = CreateFontW(-static_cast<int>(em + 0.5f), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0, face);
    const HGDIOBJ before = SelectObject(dc, font);
    TEXTMETRICW m; GetTextMetricsW(dc, &m);
    if (stretch != 1) {
        const int wide = static_cast<int>(m.tmAveCharWidth * stretch + 0.5f);
        SelectObject(dc, before); DeleteObject(font);
        font = CreateFontW(-static_cast<int>(em + 0.5f), wide, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0, face);
        SelectObject(dc, font); GetTextMetricsW(dc, &m);
    }
    SIZE s = {}; GetTextExtentPoint32W(dc, t, static_cast<int>(wcslen(t)), &s);
    GLYPHMETRICS g = {}; const MAT2 same = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    const DWORD got = GetGlyphOutlineW(dc, L'E', GGO_METRICS, &g, 0, nullptr, &same);
    const int caps = got == GDI_ERROR ? static_cast<int>(em * 0.7f) : g.gmptGlyphOrigin.y;
    if (to) {
        BITMAPINFO b = {}; b.bmiHeader = {sizeof b.bmiHeader, to->w, -to->h, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        uint32_t* bits = nullptr;
        if (const HBITMAP map = CreateDIBSection(dc, &b, DIB_RGB_COLORS, reinterpret_cast<void**>(&bits), nullptr, 0)) {
            const HGDIOBJ old = SelectObject(dc, map);
            SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
            const float left = align < 0 ? x : align ? x - s.cx : x - s.cx / 2.f;
            TextOutW(dc, static_cast<int>(left + 0.5f), static_cast<int>(y + caps / 2.f - m.tmAscent + 0.5f), t, static_cast<int>(wcslen(t)));
            GdiFlush();
            for (size_t i = 0; i < to->v.size(); i++) to->v[i] = std::max(to->v[i], static_cast<uint8_t>(bits[i] >> 8));
            SelectObject(dc, old); DeleteObject(map);
        }
    }
    SelectObject(dc, before); DeleteObject(font); DeleteDC(dc);
    return static_cast<float>(s.cx);
}
template <class F> void shape(Sheet& to, const F& inside) { for (int y = 0; y < to.h; y++) for (int x = 0; x < to.w; x++) if (inside(x + 0.5f, y + 0.5f)) to.v[static_cast<size_t>(y) * to.w + x] = 255; }
inline const wchar_t *const FACE = L"Bahnschrift Condensed", *const BROAD = L"Bahnschrift SemiCondensed";
inline Picture row(const wchar_t* word, Button button, const wchar_t* key, float scale) {
    constexpr int FINE = 3;  // painted three times as large, then brought down
    Picture p; p.w = static_cast<int>(WIDTH * scale + 0.5f); p.h = static_cast<int>(HEIGHT * scale + 0.5f);
    const float u = scale * FINE, cx = BUTTON_X * u, cy = HEIGHT / 2 * u;
    Sheet white(p.w * FINE, p.h * FINE), ink(p.w * FINE, p.h * FINE);
    float half = 14 * u;
    const auto lines = [&](const float (*at)[4], int n, float thick) {  // dark strokes, x and y in units from the button's middle
        shape(ink, [&](float x, float y) {
            for (int i = 0; i < n; i++) {
                const float ax = cx + at[i][0] * u, ay = cy + at[i][1] * u, ex = (at[i][2] - at[i][0]) * u, ey = (at[i][3] - at[i][1]) * u;
                const float t = std::clamp(((x - ax) * ex + (y - ay) * ey) / (ex * ex + ey * ey), 0.f, 1.f);
                if (std::hypot(x - ax - t * ex, y - ay - t * ey) < thick * u) return true;
            }
            return false;
        });
    };
    if (button == SPACE) {
        shape(white, [&](float x, float y) { const float dx = std::max(std::fabs(x - cx) - 10 * u, 0.f), dy = std::max(std::fabs(y - cy) - 6 * u, 0.f); return dx * dx + dy * dy <= 16 * u * u; });
        static const float bar[3][4] = {{-8, -1, -8, 3.5f}, {-8, 3.5f, 8, 3.5f}, {8, 3.5f, 8, -1}};
        lines(bar, 3, 1.2f);
    } else if (button == KEY) {
        const float need = text(nullptr, key, BROAD, 16 * u, 0, 0, 0);
        half = std::max(14 * u, need / 2 + 6 * u);
        // A long name grows to the left: the right side stays with the game's rows
        const float mid = cx + 14 * u - half, high = 11 * u, round = 4 * u;
        shape(white, [&](float x, float y) { const float dx = std::max(std::fabs(x - mid) - (half - round), 0.f), dy = std::max(std::fabs(y - cy) - (high - round), 0.f); return dx * dx + dy * dy <= round * round; });
        text(&ink, key, BROAD, 16 * u, mid, cy, 0);
        half = half * 2 - 14 * u;
    } else {
        shape(white, [&](float x, float y) { return std::hypot(x - cx, y - cy) <= 14 * u; });
        if (button == ROUND) text(&ink, key, BROAD, 17 * u, cx, cy, 0);
        else if (button == TRIANGLE) { static const float t[3][4] = {{0, -8, 7.4f, 4.8f}, {7.4f, 4.8f, -7.4f, 4.8f}, {-7.4f, 4.8f, 0, -8}}; lines(t, 3, 1.3f); }
        else if (button == RING) shape(ink, [&](float x, float y) { return std::fabs(std::hypot(x - cx, y - cy) - 6.6f * u) < 1.3f * u; });
        else { static const float x[2][4] = {{-5.5f, -5.5f, 5.5f, 5.5f}, {-5.5f, 5.5f, 5.5f, -5.5f}}; lines(x, 2, 1.3f); }
    }
    text(&white, word, FACE, 25.4f * u, cx - half - (GAP - 14) * u, cy, 1, 1.14f);
    const auto down = [&](const Sheet& s) {
        std::vector<float> v(static_cast<size_t>(p.w) * p.h);
        for (int y = 0; y < p.h; y++) for (int x = 0; x < p.w; x++) { int sum = 0; for (int j = 0; j < FINE; j++) for (int i = 0; i < FINE; i++) sum += s.v[static_cast<size_t>(y * FINE + j) * s.w + x * FINE + i]; v[static_cast<size_t>(y) * p.w + x] = sum / (255.f * FINE * FINE); }
        return v;
    };
    const std::vector<float> w = down(white), k = down(ink);
    p.rgba.resize(w.size());
    const float reach = 2.6f * scale, solid = 1.1f * scale; const int r = static_cast<int>(reach + 1);
    for (int y = 0; y < p.h; y++) for (int x = 0; x < p.w; x++) {
        const size_t i = static_cast<size_t>(y) * p.w + x;
        float edge = 0;
        for (int j = std::max(-r, -y); j <= r && y + j < p.h; j++) for (int q = std::max(-r, -x); q <= r && x + q < p.w; q++) {
            const float far_ = std::hypot(static_cast<float>(q), static_cast<float>(j));
            if (far_ < reach) edge = std::max(edge, w[static_cast<size_t>(y + j) * p.w + x + q] * std::clamp((reach - far_) / (reach - solid), 0.f, 1.f));
        }
        const float a = std::max(w[i], edge * 0.8f), light = a > 0 ? w[i] * (1 - k[i] * 0.94f) / a : 0;
        const uint32_t c = static_cast<uint32_t>(std::clamp(light, 0.f, 1.f) * 255 + 0.5f), al = static_cast<uint32_t>(std::clamp(a, 0.f, 1.f) * 255 + 0.5f);
        p.rgba[i] = c << 24 | c << 16 | c << 8 | al;
    }
    return p;
}
}  // namespace look
