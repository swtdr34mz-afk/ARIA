/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ARIA) */
#include "Art.h"
#include <cmath>
#include <map>
#include <vector>

using juce::Colour;
using juce::Image;

namespace {
constexpr float PI = 3.14159265f;
constexpr float LIGHT = -2.36f;          /* the light's direction (radians, 0 = up, clockwise): the top left */

struct Rng {
    juce::uint32 s;
    explicit Rng(juce::uint32 seed) : s(seed | 1u) {}
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) / 16777216.0f; }   /* 0..1 */
    float bi() { return next() * 2.0f - 1.0f; }
};

inline juce::uint8 clamp8(float v) { return (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v)); }
inline float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }

/* a brushed metal field: v(x, y) = base + streaks along the brushing + grain; dir 0 horizontal, 1 vertical */
void brushed(Image &img, std::function<float(float, float)> base, float streak, float grain, int dir, juce::uint32 seed)
{
    const int w = img.getWidth(), h = img.getHeight();
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    Rng rng(seed);
    const int lines = dir == 0 ? h : w, len = dir == 0 ? w : h;
    std::vector<float> n((size_t)len + 64), sm((size_t)len);
    for (int L = 0; L < lines; L++) {
        float row = rng.bi() * 0.8f;
        for (auto &v : n) v = rng.bi();
        float acc = 0; const int box = 48;        /* (long streaks: the noise blurred along the brushing) */
        for (int i = 0; i < box; i++) acc += n[(size_t)i];
        for (int i = 0; i < len; i++) { sm[(size_t)i] = acc / (float)box; acc += n[(size_t)(i + box)] - n[(size_t)i]; }
        for (int i = 0; i < len; i++) {
            int x = dir == 0 ? i : L, y = dir == 0 ? L : i;
            float v = base((float)x / (float)w, (float)y / (float)h) + row * streak + sm[(size_t)i] * streak * 3.0f + rng.bi() * grain;
            bd.setPixelColour(x, y, Colour(clamp8(v), clamp8(v + 0.6f), clamp8(v + 1.6f)));
        }
    }
}
} // namespace

namespace aria_art {

Image panel(int w, int h)
{
    /* a matte black powder coat with a fine grain (as on the instrument: no brushing), the room's lamp only a soft
     * brightening toward the upper left, a little darker toward the edges */
    Image img(Image::RGB, (int)(w * SCALE), (int)(h * SCALE), false);
    {
        Image::BitmapData bd(img, Image::BitmapData::writeOnly);
        juce::uint32 rs = 0xA51Au;
        for (int py = 0; py < img.getHeight(); py++)
            for (int px = 0; px < img.getWidth(); px++) {
                float x = (float)px / (float)img.getWidth(), y = (float)py / (float)img.getHeight();
                float v = 33.0f - 6.0f * y;
                float dx = (x - 0.3f) / 0.6f, dy = (y - 0.1f) / 0.5f;
                v += 6.0f * std::exp(-(dx * dx + dy * dy));
                float ex = std::min(x, 1.0f - x) * 14.0f, ey = std::min(y, 1.0f - y) * 9.0f;
                v *= 0.85f + 0.15f * std::min(1.0f, std::min(ex, ey));
                rs = rs * 1664525u + 1013904223u;
                float grain = ((float)((rs >> 9) & 1023u) / 1023.0f - 0.5f) * 5.0f;   /* the coat's fine grain */
                float g2 = v + grain;
                bd.setPixelColour(px, py, Colour(clamp8(g2), clamp8(g2 + 0.3f), clamp8(g2 + 1.0f)));
            }
    }
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(SCALE));
    g.setColour(Colour(0x40ffffff)); g.drawHorizontalLine(0, 0, (float)w);          /* the face's front edge */
    g.setColour(Colour(0x18ffffff)); g.drawHorizontalLine(1, 0, (float)w);
    g.setColour(Colour(0x80000000)); g.drawHorizontalLine(h - 1, 0, (float)w);
    return img;
}

Image sidePlate(int w, int h, bool right)
{
    Image img(Image::RGB, (int)(w * SCALE), (int)(h * SCALE), false);
    brushed(img, [right](float x, float) {
        float t = right ? 1.0f - x : x;                                     /* 0 at the outside */
        return 14.0f + 26.0f * std::pow(std::sin(t * PI * 0.92f), 1.6f) - (t > 0.93f ? 10.0f : 0.0f);
    }, 0.7f, 1.0f, 1, right ? 0xBEEFu : 0xF00Du);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(SCALE));
    float in = right ? 0.5f : (float)w - 0.5f, out = right ? (float)w - 0.5f : 0.5f;
    g.setColour(Colour(0x55ffffff)); g.drawVerticalLine((int)(right ? 1 : w - 2), 0, (float)h);   /* the chamfer */
    g.setColour(Colour(0xcc000000)); g.drawLine(in, 0, in, (float)h, 1.0f);
    g.setColour(Colour(0x30ffffff)); g.drawLine(out, 0, out, (float)h, 1.0f);
    g.setColour(Colour(0x50ffffff)); g.drawHorizontalLine(0, 0, (float)w);
    return img;
}

/* a wooden cheek (teak, oiled), as on the instrument this one follows: the grain running down the board (wavy, here and there a
 * darker figure), open pores, an oiled satin finish that takes the lamp only near the top; the inner edge a dark
 * seam against the panel, the outer edge rounded and a shade lighter */
Image woodPlate(int w, int h, bool right)
{
    const int IW = (int)(w * SCALE), IH = (int)(h * SCALE);
    Image img(Image::RGB, IW, IH, false);
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    auto hsh = [right](int x, int y) {
        juce::uint32 n = (juce::uint32)x * 374761393u + (juce::uint32)y * 668265263u + (right ? 0x9E37u : 0x51EDu);
        n = (n ^ (n >> 13)) * 1274126177u;
        return (float)((n ^ (n >> 16)) & 0xffffu) / 65535.0f;
    };
    auto vn = [&](float x, float y) {
        int xi = (int)std::floor(x), yi = (int)std::floor(y);
        float fx = x - (float)xi, fy = y - (float)yi;
        fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
        float a = hsh(xi, yi), b = hsh(xi + 1, yi), c = hsh(xi, yi + 1), d = hsh(xi + 1, yi + 1);
        return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
    };
    for (int py = 0; py < IH; py++)
        for (int px = 0; px < IW; px++) {
            float x = (float)px / SCALE, y = (float)py / SCALE;
            float t = right ? (float)w - x : x;                              /* 0 at the outside */
            /* the grain: bands down the board, bent by a slow wander and a finer one */
            float warp = 3.2f * vn(x * 0.05f, y * 0.006f) + 0.8f * vn(x * 0.3f, y * 0.04f);
            float band = std::sin((x + warp * 6.0f) * 1.15f);
            float fine = vn(x * 2.2f, y * 0.12f);
            float figure = std::pow(clamp01(vn(x * 0.12f, y * 0.01f + 7.0f) * 1.6f - 0.55f), 2.0f);
            float tone = 0.62f + 0.16f * band + 0.14f * (fine - 0.5f) - 0.28f * figure;
            float pore = hsh(px / 2, py / 5) > 0.985f ? 0.55f : 1.0f;
            float r = 196.0f * tone * pore, gg = 104.0f * tone * pore, b = 48.0f * tone * pore;   /* (oiled teak, as on the original) */
            /* oiled satin: a soft lamp sheen near the top of the left cheek */
            float sheen = (right ? 0.35f : 1.0f) * std::exp(-std::pow((y - 150.0f) / 170.0f, 2.0f)) * 22.0f * (0.6f + 0.4f * vn(x * 0.2f, y * 0.02f));
            r += sheen; gg += sheen * 0.85f; b += sheen * 0.7f;
            /* the edges: the outside rounded off (lighter, then dark at the very edge), the inside a seam */
            float out = clamp01(1.0f - t / 4.0f);
            r += 18.0f * out * (1.0f - out) * 4.0f; gg += 12.0f * out * (1.0f - out) * 4.0f; b += 8.0f * out * (1.0f - out) * 4.0f;
            if (t < 0.8f) { r *= 0.45f; gg *= 0.45f; b *= 0.45f; }
            float inner = (float)w - t;
            if (inner < 1.2f) { r *= 0.25f; gg *= 0.25f; b *= 0.25f; }
            else if (inner < 3.0f) { float k = 0.55f + 0.45f * (inner - 1.2f) / 1.8f; r *= k; gg *= k; b *= k; }
            auto *p = (juce::PixelRGB *)bd.getPixelPointer(px, py);
            p->setARGB(255, clamp8(r), clamp8(gg), clamp8(b));
        }
    return img;
}

/* the drawn images kept: plain pointers, freed by releaseCaches when the last editor closes (never function statics,
 * which would be freed while the host unloads the DLL; see aria_ui::UiResources) */
static std::map<int, Image> *knobCache = nullptr;
static Image *faderImg = nullptr;
static std::map<juce::String, Image> *pxCache = nullptr;
void releaseCaches()
{
    delete knobCache; knobCache = nullptr;
    delete faderImg; faderImg = nullptr;
    delete pxCache; pxCache = nullptr;
}

const Image &cached(const juce::String &key, const std::function<Image()> &make)
{
    if (pxCache == nullptr) pxCache = new std::map<juce::String, Image>();
    auto it = pxCache->find(key);
    if (it != pxCache->end()) return it->second;
    if (pxCache->size() > 1200) pxCache->clear();   /* (too many sizes: start over) */
    return (*pxCache)[key] = make();
}

void drawCentred(juce::Graphics &g, const Image &img, float x, float y, float d, float opacity)
{
    if (!img.isValid()) return;
    g.setOpacity(opacity);
    float w = (float)img.getWidth() / d, h = (float)img.getHeight() / d;
    g.drawImageTransformed(img, juce::AffineTransform::scale(1.0f / d).translated(x - w * 0.5f, y - h * 0.5f));
    g.setOpacity(1.0f);
}

float density(juce::Graphics &g)
{
    float d = juce::jlimit(0.5f, 12.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    return std::pow(2.0f, std::ceil(std::log2(d) * 4.0f - 0.05f) / 4.0f);
}

/* ------------------------------------------------------------------------- the parts, pixel by pixel --- */
namespace {
constexpr float LX = -0.55f, LY = -0.83f;    /* the lamp: up left */
inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
struct Rng2 {
    juce::uint32 s;
    explicit Rng2(juce::uint32 seed) : s(seed * 2654435761u + 0x9e3779b9u) { if (!s) s = 1; next(); }
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) / 16777216.0f; }
};
/* a picture made pixel by pixel: f(dx, dy, r, g, b, a) from the centre (r g b 0..255, not premultiplied) */
template <typename F>
Image pixels(int W, int H, F f)
{
    Image img(Image::ARGB, juce::jmax(1, W), juce::jmax(1, H), true);
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    const float cx = (float)W * 0.5f, cy = (float)H * 0.5f;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            float r, gg, b, a;
            f((float)x - cx + 0.5f, (float)y - cy + 0.5f, r, gg, b, a);
            a = clamp01(a);
            auto *p = (juce::PixelARGB *)bd.getPixelPointer(x, y);
            p->setARGB(clamp8(a * 255.0f), clamp8(clampf(r, 0, 255) * a), clamp8(clampf(gg, 0, 255) * a), clamp8(clampf(b, 0, 255) * a));
        }
    return img;
}
} // namespace

/* a Moog-style knob: a black skirt with fine ribs (knurled) and a spun aluminium cap; its shadow falls down right */
Image knobPx(float r, bool big, juce::uint32 seed)
{
    Rng2 R(seed);
    const int S = (int)std::ceil(2.0f * r * 1.42f);
    const float capr = r * (big ? 0.64f : 0.6f);
    const float ribs = std::round(r * 2.0f * PI / juce::jmax(2.2f, r * 0.13f));   /* (fine ribs, a few pixels apart) */
    const float ribPhase = R.next() * 6.283f, brushPh = R.next() * 6.0f;
    const float specAmt = 34.0f + R.next() * 26.0f, bright = (R.next() - 0.5f) * 16.0f;
    const float wear = R.next(), tint = (R.next() - 0.5f) * 4.0f;
    const float skirt = 1.0f + (R.next() - 0.5f) * 0.12f;      /* (a skirt a shade lighter or darker) */
    const float rubX = (R.next() - 0.5f) * capr, rubY = (R.next() - 0.5f) * capr;   /* (a rubbed spot on the cap) */
    return pixels(S, S, [&](float dx, float dy, float &cr, float &cg, float &cb, float &a) {
        float d = std::hypot(dx, dy), th = std::atan2(dy, dx);
        float sd = std::hypot(dx - r * 0.14f, dy - r * 0.24f);
        float sh = std::pow(clamp01(1.0f - (sd - r * 0.9f) / (r * 0.42f)), 2.0f) * 0.8f;
        float facing = clampf(-(dx * LX + dy * LY) / r, -1, 1);
        float notch = 0.5f + 0.5f * std::cos(th * ribs + ribPhase);
        float base = (24.0f + 20.0f * facing) * skirt;
        float rib = d > capr * 1.08f ? base * (0.5f + 0.75f * std::pow(notch, 2.0f)) + std::pow(notch, 8.0f) * 34.0f * clamp01(facing + 0.45f) : base * 0.5f;
        float ring = std::exp(-std::pow((d - capr * 1.12f) / (r * 0.05f), 2.0f)) * 22.0f * clamp01(facing + 0.3f);
        float rimL = std::exp(-std::pow((d - r * 0.97f) / (r * 0.035f), 2.0f)) * 30.0f * clamp01(facing);
        float col = rib + ring + rimL;
        cr = col; cg = col; cb = col * 1.04f;
        if (d < capr) {
            float brush = std::sin(th * 170.0f + brushPh) * 2.6f + std::sin(d * 1.7f) * 1.6f;
            float conc = clampf((dx * LX + dy * LY) / capr, -1, 1);
            float sx = dx + LX * capr * 0.35f, sy = dy + LY * capr * 0.35f;
            float spec = std::exp(-(sx * sx + sy * sy) / std::pow(capr * 0.5f, 2.0f)) * specAmt;
            float wedge = std::pow(std::abs(std::cos(th - std::atan2(LY, LX))), 9.0f) * 30.0f;   /* spun metal's bright wedges */
            float rub = wear > 0.6f ? std::exp(-(std::pow(dx - rubX, 2.0f) + std::pow(dy - rubY, 2.0f)) / std::pow(capr * 0.35f, 2.0f)) * -9.0f : 0.0f;
            float cv = 152.0f + 46.0f * conc + brush + spec * 0.7f + wedge * 1.4f + bright + rub;
            float edge = clamp01((d - capr * 0.88f) / (capr * 0.12f));
            cv *= 1.0f - 0.4f * edge;
            cr = cv + tint; cg = cv * 1.005f; cb = cv * 1.02f - tint;
        }
        float cov = clamp01((r + 0.7f - d) / 1.4f);
        cr *= cov; cg *= cov; cb *= cov;
        a = juce::jmax(sh * (1.0f - cov), cov);
        if (a > 0.0f) { cr /= a; cg /= a; cb /= a; }
    });
}

/* a fader cap: black plastic, a white line across it, a little worn at the front edge; its shadow below */
Image faderCapPx(float u, juce::uint32 seed)
{
    /* the original's cap, seen from above and a little from the front: a white plastic cylinder - its round top face
     * with a dark dished hole in the middle, below it the cylinder's side running down to the panel; lit from the
     * upper left, its soft shadow down and right; each cap a shade differently aged, a little grime in the hole */
    Rng2 R(seed);
    const float rf = 8.2f * u;                       /* the top face's radius */
    const float fy = -3.2f * u, side = 6.0f * u;     /* the face's centre; how far the side shows below it */
    const float age = (R.next() - 0.5f) * 10.0f, grime = 0.3f + 0.7f * R.next(), tilt = (R.next() - 0.5f) * 0.6f * u;
    const int W = (int)std::ceil(30.0f * u), H = (int)std::ceil(36.0f * u);
    return pixels(W, H, [&](float dx, float dy, float &cr, float &cg, float &cb, float &a) {
        dx -= tilt;
        /* the outline: the face's circle and the side below it (a column with a round bottom) */
        auto inside = [&](float x, float y) {
            float df = std::hypot(x, y - fy) - rf;
            float colX = std::abs(x) - rf, colY = std::abs(y - (fy + side * 0.5f)) - side * 0.5f;
            float dc = juce::jmax(colX, colY);
            float db = std::hypot(x, (y - (fy + side)) * 1.35f) - rf;
            return juce::jmin(df, juce::jmin(dc, db));
        };
        float s = inside(dx, dy), ss = inside(dx - 1.8f * u, dy - 3.6f * u);
        float sh = std::pow(clamp01(1.0f - ss / (5.0f * u)), 2.0f) * 0.85f;
        float v;
        float r = std::hypot(dx, dy - fy) / rf;      /* 0 at the face's centre, 1 at its rim */
        if (r <= 1.0f) {
            /* the top face: white, lit from the upper left; a fine bright lip at the rim */
            float lx = -(dx / rf) * 0.6f - ((dy - fy) / rf) * 0.8f;
            v = 226.0f + age + 14.0f * lx;
            v += 18.0f * std::exp(-std::pow((r - 0.93f) / 0.05f, 2.0f)) * clamp01(lx + 0.5f);
            v -= 30.0f * std::exp(-std::pow((r - 1.0f) / 0.05f, 2.0f));          /* (the rim's edge, turning away) */
            /* the dished hole: dark, its upper wall in shade, its lower wall catching light, grime in it */
            const float rh = 0.56f;
            if (r < rh) {
                float t = r / rh, wy = (dy - fy) / (rf * rh);
                v = 34.0f + 26.0f * t * t + 30.0f * clamp01(wy) * t * t - 10.0f * grime * (1.0f - t);
                v += 4.0f * std::sin(t * 22.0f) * t;  /* (the moulding's fine rings) */
            } else if (r < rh + 0.08f) {
                v = v * 0.75f;                        /* (the hole's edge) */
            }
        } else {
            /* the side: a cylinder lit from the left, darker toward the panel */
            float nx = clampf(dx / rf, -1.0f, 1.0f);
            float down = clamp01((dy - fy) / (side + rf * 0.6f));
            v = 214.0f + age - 60.0f * nx * nx - 26.0f * clamp01(nx) + 16.0f * std::exp(-std::pow((nx + 0.4f) / 0.22f, 2.0f));
            v *= 1.0f - 0.22f * down;
            v -= 26.0f * std::exp(-std::pow((dy - (fy + std::sqrt(juce::jmax(0.0f, rf * rf - dx * dx)))) / (0.7f * u), 2.0f));   /* (where face meets side) */
        }
        float edge = clamp01(-s / (0.9f * u));
        v = v * (0.72f + 0.28f * edge);
        cr = v; cg = v * 0.996f; cb = v * 0.986f;
        float cov = clamp01(0.5f - s);
        cr *= cov; cg *= cov; cb *= cov;
        a = juce::jmax(sh * (1.0f - cov), cov);
        if (a > 0.0f) { cr /= a; cg /= a; cb /= a; }
    });
}

/* a rubber button cap in its colour, dark when off, lit (a light behind the rubber) when on; slightly domed */
Image buttonPx(float w, float h, float rad, Colour col, bool lit, juce::uint32 seed)
{
    Rng2 R(seed);
    const float age = 0.88f + 0.14f * R.next();
    const float hw = w * 0.5f, hh = h * 0.5f, rr = juce::jmin(rad, hh);
    const int W = (int)std::ceil(w + h * 2.2f), H = (int)std::ceil(h * 3.2f);   /* (room for the glow to fade out round) */
    const float cR = col.getFloatRed() * 255.0f, cG = col.getFloatGreen() * 255.0f, cB = col.getFloatBlue() * 255.0f;
    return pixels(W, H, [&](float dx, float dy, float &cr, float &cg, float &cb, float &a) {
        auto sdf = [&](float x, float y) {
            float qx = std::abs(x) - (hw - rr), qy = std::abs(y) - (hh - rr);
            return std::hypot(juce::jmax(qx, 0.0f), juce::jmax(qy, 0.0f)) + juce::jmin(juce::jmax(qx, qy), 0.0f) - rr;
        };
        float s = sdf(dx, dy), ss = sdf(dx - h * 0.08f, dy - h * 0.16f);
        float sh = std::pow(clamp01(1.0f - ss / (h * 0.2f)), 2.0f) * 0.75f;
        float glow = lit ? std::exp(-std::pow(juce::jmax(0.0f, s) / (h * 0.14f), 2.0f)) * 0.6f : 0.0f;   /* (fades out inside the key's own room: no box) */
        float shade = 1.0f + 0.2f * clampf(-(dx * LX * 0.5f + dy * LY) / hh, -1, 1);
        float edge = clamp01(-s / (h * 0.16f));
        float k = lit ? 1.0f : 0.0f;                 /* (unlit: plain dark rubber - the light lives under it) */
        float m = shade * (0.68f + 0.32f * edge) * k;
        cr = cR * m; cg = cG * m; cb = cB * m;
        if (lit) {
            /* lit from inside: the middle nearly white, deeper toward the rim */
            float c = std::exp(-(dx * dx / (hw * hw * 0.55f) + dy * dy / (hh * hh * 0.7f)));
            cr *= 0.55f + 0.45f * c; cg *= 0.55f + 0.45f * c; cb *= 0.55f + 0.45f * c;
            float hot = c * c * 120.0f;
            cr += hot; cg += hot; cb += hot;
        } else {
            float gr = 40.0f * shade * (0.7f + 0.3f * edge) * age;   /* (rubber: a dark grey, each a little worn) */
            cr = gr; cg = gr * 1.01f; cb = gr * 1.04f;
        }
        float top = std::exp(-std::pow((dy + hh * 0.72f) / (hh * 0.2f), 2.0f)) * (lit ? 40.0f : 22.0f) * edge;   /* the dome's sheen */
        cr += top; cg += top; cb += top;
        float cov = clamp01(0.5f - s);
        float under = lit ? glow : sh;                             /* round a lit cap its light, else its shadow */
        float ua = under * (1.0f - cov);
        a = cov + ua;
        if (a > 0.0f) {
            float ur = lit ? cR : 0.0f, ug = lit ? cG : 0.0f, ub = lit ? cB : 0.0f;
            cr = (cr * cov + ur * ua) / a; cg = (cg * cov + ug * ua) / a; cb = (cb * cov + ub * ua) / a;
        }
    });
}

/* knobs and the fader cap: drawn finer than the panel (a section zoomed shows them up to ~8 times their size) */
constexpr float FINE = 6.0f;

Image knob(float d)
{
    if (knobCache == nullptr) knobCache = new std::map<int, Image>();
    auto &cache = *knobCache;
    int key = (int)std::lround(d * 10.0f);
    if (auto it = cache.find(key); it != cache.end()) return it->second;
    float size = d + 26.0f;
    Image img(Image::ARGB, (int)(size * FINE), (int)(size * FINE), true);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(FINE));
    float cx = size * 0.5f, cy = size * 0.5f - 2.0f, R = d * 0.5f;
    juce::Path disc; disc.addEllipse(cx - R, cy - R, d, d);
    /* the shadow on the panel */
    juce::DropShadow(Colour(0xb0000000), 9, { 0, 5 }).drawForPath(g, disc);
    juce::DropShadow(Colour(0x90000000), 3, { 0, 2 }).drawForPath(g, disc);
    /* the skirt: black anodised, knurled; each ridge catches the light by its angle */
    juce::ColourGradient sk(Colour(0xff222326), cx, cy, Colour(0xff0a0a0b), cx + R, cy, true);
    g.setGradientFill(sk); g.fillPath(disc);
    const int N = (int)(d * 1.5f);
    for (int i = 0; i < N; i++) {
        float a = 2.0f * PI * ((float)i + 0.5f) / (float)N;
        float L = 0.5f + 0.5f * std::cos(a - LIGHT);
        float b = 14.0f + 70.0f * L * L * L;
        g.setColour(Colour(clamp8(b), clamp8(b + 1), clamp8(b + 3)));
        float r0 = R * 0.74f, r1 = R - 0.7f;
        g.drawLine(cx + std::sin(a) * r0, cy - std::cos(a) * r0, cx + std::sin(a) * r1, cy - std::cos(a) * r1, 1.0f);
        g.setColour(Colour(0xff060607));
        float a2 = a + PI / (float)N;
        g.drawLine(cx + std::sin(a2) * r0, cy - std::cos(a2) * r0, cx + std::sin(a2) * r1, cy - std::cos(a2) * r1, 0.8f);
    }
    /* the skirt's rim: lit top left */
    juce::ColourGradient rim(Colour(0x90ffffff), cx - R * 0.7f, cy - R * 0.7f, Colour(0x00ffffff), cx + R * 0.3f, cy + R * 0.3f, false);
    g.setGradientFill(rim); g.drawEllipse(cx - R + 0.6f, cy - R + 0.6f, d - 1.2f, d - 1.2f, 1.0f);
    /* the shoulder under the cap */
    float rc = R * (d > 44.0f ? 0.64f : 0.6f);
    g.setColour(Colour(0xff050506)); g.fillEllipse(cx - rc - 1.8f, cy - rc - 1.2f, 2 * rc + 3.6f, 2 * rc + 3.6f);
    /* the cap: spun aluminium, concentric grain and the two bright wedges spun metal throws back */
    juce::Rectangle<float> cap(cx - rc, cy - rc, 2 * rc, 2 * rc);
    juce::ColourGradient cb(Colour(0xffc9ccce), cap.getX(), cap.getY(), Colour(0xff8e9295), cap.getRight(), cap.getBottom(), false);
    g.setGradientFill(cb); g.fillEllipse(cap);
    Rng rng((juce::uint32)key * 7919u);
    for (float r = rc; r > 0.5f; r -= 0.3f) {
        float v = rng.bi();
        g.setColour(v > 0 ? Colour(0xffffffff).withAlpha(0.06f * v) : Colour(0xff000000).withAlpha(-0.07f * v));
        g.drawEllipse(cx - r, cy - r, 2 * r, 2 * r, 0.3f);
    }
    for (int i = 0; i < 180; i++) {
        float a0 = 2.0f * PI * (float)i / 180.0f, a1 = a0 + 2.0f * PI / 180.0f + 0.004f;
        float c = std::cos(a0 + PI / 180.0f - LIGHT), s = std::sin(a0 + PI / 180.0f - LIGHT);
        float hi = std::pow(std::abs(c), 7.0f), lo = std::pow(std::abs(s), 5.0f);
        juce::Path w; w.addPieSegment(cap, a0, a1, 0.0f);
        if (hi > 0.01f) { g.setColour(Colour(0xffffffff).withAlpha(0.62f * hi)); g.fillPath(w); }
        if (lo > 0.01f) { g.setColour(Colour(0xff000000).withAlpha(0.22f * lo)); g.fillPath(w); }
    }
    /* the cap's chamfer and a soft dimple */
    juce::ColourGradient ch(Colour(0xe0ffffff), cap.getX(), cap.getY(), Colour(0x90000000), cap.getRight(), cap.getBottom(), false);
    g.setGradientFill(ch); g.drawEllipse(cap.reduced(0.4f), 0.9f);
    juce::ColourGradient dm(Colour(0x22000000), cx, cy, Colour(0x00000000), cx + rc * 0.45f, cy, true);
    g.setGradientFill(dm); g.fillEllipse(cap.reduced(rc * 0.55f));
    cache[key] = img;
    return img;
}

Image faderCap()
{
    if (faderImg != nullptr) return *faderImg;
    faderImg = new Image([] {
        Image im(Image::ARGB, (int)(32 * FINE), (int)(26 * FINE), true);
        juce::Graphics g(im);
        g.addTransform(juce::AffineTransform::scale(FINE));
        juce::Rectangle<float> c(4, 4, 24, 14);
        juce::Path p; p.addRoundedRectangle(c, 2.0f);
        juce::DropShadow(Colour(0xc0000000), 5, { 0, 4 }).drawForPath(g, p);
        juce::ColourGradient body(Colour(0xff3c3d41), 0, c.getY(), Colour(0xff111214), 0, c.getBottom(), false);
        body.addColour(0.45, Colour(0xff222326));
        g.setGradientFill(body); g.fillPath(p);
        g.setColour(Colour(0x70ffffff)); g.drawLine(c.getX() + 1.5f, c.getY() + 0.6f, c.getRight() - 1.5f, c.getY() + 0.6f, 0.8f);
        juce::ColourGradient gl(Colour(0x30ffffff), 0, c.getY(), Colour(0x00ffffff), 0, c.getCentreY(), false);
        g.setGradientFill(gl); g.fillRoundedRectangle(c.withHeight(7).reduced(1, 0.5f), 1.5f);
        g.setColour(Colour(0xff050505)); g.drawRoundedRectangle(c, 2.0f, 0.8f);
        g.setColour(Colour(0xff000000)); g.fillRect(c.getX() + 1.5f, c.getCentreY() - 0.2f, c.getWidth() - 3.0f, 2.2f);
        g.setColour(Colour(0xfff4f4f4)); g.fillRect(c.getX() + 1.5f, c.getCentreY() - 1.2f, c.getWidth() - 3.0f, 1.6f);
        return im;
    }());
    return *faderImg;
}

void screw(juce::Graphics &g, juce::Point<float> c, float r, float angle)
{
    juce::Rectangle<float> e(c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour(Colour(0xa0000000)); g.fillEllipse(e.expanded(1.2f).translated(0, 0.8f));
    juce::ColourGradient m(Colour(0xffb9bcbf), e.getX() + r * 0.5f, e.getY() + r * 0.4f, Colour(0xff2a2b2e), e.getRight(), e.getBottom(), true);
    g.setGradientFill(m); g.fillEllipse(e);
    g.setColour(Colour(0xff0b0b0c)); g.drawEllipse(e, 0.7f);
    for (float a : { angle, angle + PI * 0.5f }) {
        float dx = std::cos(a) * r * 0.62f, dy = std::sin(a) * r * 0.62f;
        g.setColour(Colour(0xff111112)); g.drawLine(c.x - dx, c.y - dy, c.x + dx, c.y + dy, r * 0.32f);
        g.setColour(Colour(0x40ffffff)); g.drawLine(c.x - dx, c.y - dy + 0.5f, c.x + dx, c.y + dy + 0.5f, 0.4f);
    }
}

void bezel(juce::Graphics &g, juce::Rectangle<float> r)
{
    auto o = r.expanded(3.0f);
    g.setColour(Colour(0x50ffffff)); g.fillRoundedRectangle(o.translated(0, 1.0f), 6.0f);   /* the lip catching the light */
    juce::ColourGradient rec(Colour(0xff000000), 0, o.getY(), Colour(0xff1a1b1e), 0, o.getBottom(), false);
    g.setGradientFill(rec); g.fillRoundedRectangle(o, 6.0f);
    juce::ColourGradient gl(Colour(0xff040506), r.getX(), r.getY(), Colour(0xff0d1013), r.getRight(), r.getBottom(), false);
    g.setGradientFill(gl); g.fillRoundedRectangle(r, 4.0f);
    g.setColour(Colour(0xff000000)); g.drawRoundedRectangle(r, 4.0f, 1.2f);
}

void glass(juce::Graphics &g, juce::Rectangle<float> r)
{
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip; clip.addRoundedRectangle(r, 4.0f);
    g.reduceClipRegion(clip);
    juce::Path refl;
    refl.startNewSubPath(r.getX(), r.getY());
    refl.lineTo(r.getX() + r.getWidth() * 0.62f, r.getY());
    refl.lineTo(r.getX() + r.getWidth() * 0.38f, r.getBottom());
    refl.lineTo(r.getX(), r.getBottom());
    refl.closeSubPath();
    juce::ColourGradient rg(Colour(0x14ffffff), r.getX(), r.getY(), Colour(0x02ffffff), r.getX() + r.getWidth() * 0.5f, r.getBottom(), false);
    g.setGradientFill(rg); g.fillPath(refl);
    g.setColour(Colour(0x0affffff));
    for (float y = r.getY() + 1.0f; y < r.getBottom(); y += 2.0f) g.drawHorizontalLine((int)y, r.getX(), r.getRight());   /* (the pixel rows) */
    g.setColour(Colour(0x22ffffff)); g.drawHorizontalLine((int)r.getY() + 1, r.getX() + 4, r.getRight() - 4);
}

void glowText(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, Colour c, juce::Justification j, float glow)
{
    if (glow > 0.0f) {
        g.setColour(c.withAlpha(0.10f * glow));
        for (auto o : { juce::Point<float>(-1.2f, 0), { 1.2f, 0 }, { 0, -1.2f }, { 0, 1.2f }, { -0.8f, -0.8f }, { 0.8f, 0.8f } })
            g.drawText(t, r.translated(o.x, o.y), j, false);
    }
    g.setColour(c);
    g.drawText(t, r, j, false);
}

} // namespace aria_art
