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
    Image img(Image::RGB, (int)(w * SCALE), (int)(h * SCALE), false);
    brushed(img, [](float x, float y) {
        float v = 36.0f - 12.0f * y;                                        /* lit from above */
        float dx = (x - 0.38f) / 0.55f, dy = y / 0.42f;
        v += 7.0f * std::exp(-(dx * dx + dy * dy));                         /* the light's pool */
        float ex = std::min(x, 1.0f - x) * 14.0f, ey = std::min(y, 1.0f - y) * 9.0f;
        v *= 0.82f + 0.18f * std::min(1.0f, std::min(ex, ey));              /* darker to the edges */
        return v;
    }, 0.55f, 0.9f, 0, 0xA51Au);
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
inline float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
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

/* A knob as the light sees it: a height field (an aluminium cap, a recess, a fluted black skirt falling to the panel),
 * its normals, then glossy black plastic and concentrically brushed aluminium under the room's lamp (up left), a soft
 * fill from the right and a window's reflection; its shadow soft on the panel. Several samples a pixel. */
namespace {
struct V3 { float x, y, z; };
inline V3 nrm(V3 v) { float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); return { v.x / l, v.y / l, v.z / l }; }
inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float hash1(float n) { float s = std::sin(n * 12.9898f) * 43758.5453f; return s - std::floor(s); }
const V3 KEY = nrm({ -0.52f, -0.68f, 0.62f }), FILL = nrm({ 0.7f, 0.25f, 0.65f }), HALF = nrm({ -0.52f, -0.68f, 1.62f });
}

Image knobPx(float r, bool big, juce::uint32 seed)
{
    Rng2 R(seed);
    const int S = (int)std::ceil(2.0f * r * 1.5f);
    const float N = big ? 14.0f : 12.0f;                     /* the flutes */
    const float phase = R.next() * 6.283f / N;
    const float capc = big ? 0.6f : 0.56f, groove = 0.03f;   /* (radii as parts of the skirt's) */
    const float Hc = 0.62f * r, Hs = 0.56f * r;              /* the cap's and the skirt's top, in pixels */
    const float capTone = 0.58f + (R.next() - 0.5f) * 0.08f, gloss = 0.9f + R.next() * 0.2f;
    const float grainSeed = R.next() * 100.0f, rub = R.next();
    const float rubA = R.next() * 6.283f;
    auto outline = [&](float ph) {                           /* the skirt's edge: round, scalloped by the flutes */
        float f = 0.5f - 0.5f * std::cos(N * (ph - phase));
        return 1.0f - 0.05f * std::pow(f, 2.4f);
    };
    auto height = [&](float x, float y) {
        float d = std::hypot(x, y) / r, ph = std::atan2(y, x);
        if (d < capc - 0.035f) return Hc;
        if (d < capc) return Hc - (d - (capc - 0.035f)) / 0.035f * 0.05f * r;   /* the cap's chamfer */
        if (d < capc + groove) return Hs - 0.05f * r;                           /* the recess round the cap */
        float g = outline(ph), dn = d / g;
        if (dn >= 1.0f) return 0.0f;
        float t = juce::jmax(0.0f, (dn - capc - groove) / (1.0f - capc - groove));
        return Hs * std::sqrt(juce::jmax(0.0f, 1.0f - std::pow(t, 2.6f)));   /* a rounded shoulder down to the panel */
    };
    auto env = [](V3 rf) {                                   /* what the gloss reflects: a window up left, the room */
        float w = std::exp(-(std::pow(rf.x + 0.42f, 2.0f) + std::pow(rf.y + 0.52f, 2.0f)) / 0.035f) * 1.6f;
        float w2 = std::exp(-(std::pow(rf.x - 0.55f, 2.0f) + std::pow(rf.y + 0.05f, 2.0f)) / 0.09f) * 0.28f;
        return 0.035f + 0.05f * juce::jmax(0.0f, -rf.y) + w + w2;
    };
    const float e = 0.5f;
    const int SS = r > 40.0f ? 2 : 3;                       /* samples a pixel, each way (big pictures need fewer) */
    return pixels(S, S, [&](float dx0, float dy0, float &cr, float &cg, float &cb, float &a) {
        float sr = 0, sg = 0, sb = 0, sa = 0;
        for (int sy = 0; sy < SS; sy++)
            for (int sx = 0; sx < SS; sx++) {
                float dx = dx0 + ((float)sx + 0.5f) / (float)SS - 0.5f, dy = dy0 + ((float)sy + 0.5f) / (float)SS - 0.5f;
                float d = std::hypot(dx, dy) / r, ph = std::atan2(dy, dx);
                float g = outline(ph), dn = d / g;
                if (dn >= 1.0f) {                            /* the panel: the knob's shadow and its contact */
                    float ox = dx - 0.16f * r, oy = dy - 0.26f * r;
                    float sd = std::hypot(ox, oy) / (r * outline(std::atan2(oy, ox)));
                    float sh = 0.62f * std::exp(-std::pow(juce::jmax(0.0f, sd - 0.86f) / 0.3f, 2.0f));
                    float ao = 0.55f * std::exp(-(dn - 1.0f) / 0.05f);
                    sa += juce::jmin(0.9f, sh + ao * (1.0f - sh));
                    continue;
                }
                float hx = (height(dx + e, dy) - height(dx - e, dy)) / (2.0f * e);
                float hy = (height(dx, dy + e) - height(dx, dy - e)) / (2.0f * e);
                V3 n = nrm({ -hx, -hy, 1.0f });
                float ndl = juce::jmax(0.0f, dot3(n, KEY)), ndf = juce::jmax(0.0f, dot3(n, FILL));
                V3 rf = { 2.0f * n.z * n.x, 2.0f * n.z * n.y, 2.0f * n.z * n.z - 1.0f };
                float fres = 0.045f + 0.955f * std::pow(1.0f - juce::jmax(0.0f, n.z), 5.0f);
                float vr, vg, vb;
                if (d < capc) {                              /* spun aluminium: brushed in rings */
                    float rr = d * r;
                    float grain = (hash1(std::floor(rr * 1.6f) + grainSeed) - 0.5f) * 0.07f + (hash1(std::floor(rr * 5.0f) + grainSeed * 3.0f) - 0.5f) * 0.035f;
                    V3 t = { -std::sin(ph), std::cos(ph), 0.0f };
                    float th = dot3(t, HALF);
                    float aniso = std::pow(juce::jmax(0.0f, 1.0f - th * th), 60.0f);   /* the bright wedges of spun metal */
                    float rubbed = rub > 0.55f ? 0.06f * std::exp(-std::pow(std::cos(ph - rubA) - 1.0f, 2.0f) / 0.3f) : 0.0f;
                    float base = capTone * (0.32f + 0.6f * ndl + 0.12f * ndf) + grain - rubbed;
                    float v = base + 0.55f * aniso + 0.3f * env(rf) * fres * 4.0f;
                    float edge = d > capc - 0.035f ? 0.55f : 1.0f;
                    vr = v * edge; vg = v * edge * 1.005f; vb = v * edge * 1.03f;
                } else {                                     /* black glossy plastic */
                    float diff = 0.018f * (0.3f + ndl) + 0.008f * ndf;
                    float spec = std::pow(juce::jmax(0.0f, dot3(n, HALF)), 90.0f) * 0.55f * gloss;
                    float refl = env(rf) * (0.05f + 0.95f * fres) * 0.55f * gloss;
                    float v = diff + spec + refl;
                    if (d < capc + groove) v *= 0.35f;        /* (in the recess: little light) */
                    vr = v; vg = v; vb = v * 1.06f;
                }
                float cov = juce::jlimit(0.0f, 1.0f, (1.0f - dn) * r * 1.5f + 0.5f);
                sr += vr * cov; sg += vg * cov; sb += vb * cov; sa += cov;
            }
        const float ns = (float)(SS * SS);
        sr /= ns; sg /= ns; sb /= ns; sa /= ns;
        a = sa;
        if (a > 0.0f) {
            auto tone = [](float v) { return 255.0f * std::pow(juce::jlimit(0.0f, 1.0f, v), 1.0f / 2.2f); };   /* (light is linear; the screen isn't) */
            cr = tone(sr / a); cg = tone(sg / a); cb = tone(sb / a);
        } else cr = cg = cb = 0.0f;
    });
}

/* a fader cap: black plastic, a white line across it, a little worn at the front edge; its shadow below */
Image faderCapPx(float u, juce::uint32 seed)
{
    Rng2 R(seed);
    const float hw = 12.0f * u, hh = 7.0f * u, rr = 2.0f * u;
    const float bright = (R.next() - 0.5f) * 8.0f, wear = R.next() * 0.6f;
    const int W = (int)std::ceil(32.0f * u), H = (int)std::ceil(30.0f * u);
    return pixels(W, H, [&](float dx, float dy, float &cr, float &cg, float &cb, float &a) {
        auto sdf = [&](float x, float y) {
            float qx = std::abs(x) - (hw - rr), qy = std::abs(y) - (hh - rr);
            return std::hypot(juce::jmax(qx, 0.0f), juce::jmax(qy, 0.0f)) + juce::jmin(juce::jmax(qx, qy), 0.0f) - rr;
        };
        float s = sdf(dx, dy), ss = sdf(dx - 0.8f * u, dy - 3.0f * u);
        float sh = std::pow(clamp01(1.0f - ss / (4.0f * u)), 2.0f) * 0.85f;
        float t = (dy + hh) / (2.0f * hh);                          /* 0 top .. 1 bottom */
        float v = 58.0f - 44.0f * t + bright;                       /* lit from above */
        v += std::exp(-std::pow((dy + hh * 0.75f) / (hh * 0.22f), 2.0f)) * 26.0f;   /* the top's sheen */
        v += std::exp(-std::pow(dx / (hw * 0.9f), 2.0f)) * 6.0f;
        float edge = clamp01(-s / (0.9f * u));
        v = v * (0.55f + 0.45f * edge) + (1.0f - edge) * 30.0f * clamp01(-(dy + hh * 0.6f) / hh + 0.5f);
        float line = std::exp(-std::pow(dy / (0.55f * u), 2.0f)) * (std::abs(dx) < hw - 1.6f * u ? 1.0f : 0.0f);
        float lw = 205.0f - wear * 40.0f * clamp01(std::abs(dx) / hw);
        v = v * (1.0f - line) + lw * line;
        cr = v; cg = v; cb = v * 1.03f;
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
    const int W = (int)std::ceil(w * 1.5f), H = (int)std::ceil(h + w * 0.5f);
    const float cR = col.getFloatRed() * 255.0f, cG = col.getFloatGreen() * 255.0f, cB = col.getFloatBlue() * 255.0f;
    return pixels(W, H, [&](float dx, float dy, float &cr, float &cg, float &cb, float &a) {
        auto sdf = [&](float x, float y) {
            float qx = std::abs(x) - (hw - rr), qy = std::abs(y) - (hh - rr);
            return std::hypot(juce::jmax(qx, 0.0f), juce::jmax(qy, 0.0f)) + juce::jmin(juce::jmax(qx, qy), 0.0f) - rr;
        };
        float s = sdf(dx, dy), ss = sdf(dx - h * 0.08f, dy - h * 0.16f);
        float sh = std::pow(clamp01(1.0f - ss / (h * 0.2f)), 2.0f) * 0.75f;
        float glow = lit ? std::exp(-std::pow(juce::jmax(0.0f, s) / (h * 0.32f), 2.0f)) * 0.55f : 0.0f;
        float shade = 1.0f + 0.2f * clampf(-(dx * LX * 0.5f + dy * LY) / hh, -1, 1);
        float edge = clamp01(-s / (h * 0.16f));
        float k = lit ? 1.0f : 0.3f * age;
        float m = shade * (0.68f + 0.32f * edge) * k;
        cr = cR * m; cg = cG * m; cb = cB * m;
        if (lit) {
            float hot = std::exp(-(dx * dx / (hw * hw * 0.5f) + dy * dy / (hh * hh * 0.6f))) * 95.0f;   /* the light's hot middle */
            cr += hot; cg += hot; cb += hot;
        } else {
            float gr = 34.0f * shade * (0.7f + 0.3f * edge) * age;   /* (rubber: some grey in the dark colour) */
            cr = cr * 0.75f + gr; cg = cg * 0.75f + gr; cb = cb * 0.75f + gr;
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
