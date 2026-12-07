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

/* The parts as the light sees them. Each is a height field (pixels up from the panel); its normals are lit by the
 * room's lamp (up left), a soft fill from the right and the reflection of a window (a soft-edged rectangle up left)
 * and the room around it. Light is added up linearly and turned into the screen's values at the end. Several samples
 * a pixel; each part a little different (seed): its gloss, its wear, where fingers have rubbed it. */
namespace {
struct V3 { float x, y, z; };
inline V3 nrm(V3 v) { float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); return { v.x / l, v.y / l, v.z / l }; }
inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float hash2(float x, float y) { float s = std::sin(x * 127.1f + y * 311.7f) * 43758.5453f; return s - std::floor(s); }
inline float hash1(float n) { return hash2(n, n * 0.37f + 1.3f); }
inline float smooth01(float t) { t = clamp01(t); return t * t * (3.0f - 2.0f * t); }
const V3 KEY = nrm({ -0.5f, -0.7f, 0.62f }), FILL = nrm({ 0.75f, 0.2f, 0.6f }), HALFK = nrm({ -0.5f, -0.7f, 1.62f });
/* the room as a shiny surface sees it: a window up left (soft edges, a bar across it), a lighter wall right, the
 * dark room below; rough: how soft the reflection is (0 mirror .. 1 matt) */
float room(V3 rf, float rough)
{
    float s = 0.06f + 0.22f * rough;
    float wx = smooth01((0.33f - std::abs(rf.x + 0.42f)) / s), wy = smooth01((0.24f - std::abs(rf.y + 0.5f)) / s);
    float bar = 1.0f - 0.55f * smooth01((0.025f - std::abs(rf.y + 0.5f)) / (0.02f + 0.1f * rough));
    float win = wx * wy * bar * (1.9f - 1.1f * rough);
    float wall = 0.16f * smooth01((rf.x - 0.15f) / 0.4f) * smooth01((0.5f - std::abs(rf.y)) / 0.3f);
    return 0.02f + 0.05f * clamp01(-rf.y * 0.8f + 0.3f) + win + wall;
}
inline float toScreen(float v) { return 255.0f * std::pow(clamp01(v), 1.0f / 2.2f); }
}

Image knobPx(float r, bool big, juce::uint32 seed)
{
    Rng2 R(seed);
    const int S = (int)std::ceil(2.0f * r * 1.55f);
    const float N = big ? 36.0f : 30.0f;                     /* the flutes round the side */
    const float phase = R.next() * 6.283f;
    const float capc = big ? 0.6f : 0.57f, groove = 0.028f, top = 0.8f;   /* (radii as parts of the skirt's) */
    const float Hc = 0.66f * r, Hs = 0.6f * r;
    const float capTone = 0.56f + (R.next() - 0.5f) * 0.07f, gloss = 0.85f + R.next() * 0.25f;
    const float grainSeed = R.next() * 100.0f;
    const float rubA = R.next() * 6.283f, rubW = 0.6f + R.next() * 0.9f, rubK = 0.35f + R.next() * 0.65f;   /* fingers' wear */
    const float haze = 0.0015f + R.next() * 0.003f;            /* a film of dust on the black */
    const float smX = (R.next() - 0.5f) * capc * r, smY = (R.next() - 0.5f) * capc * r, smR = capc * r * (0.25f + 0.2f * R.next());
    float scr[6][3];                                         /* a few hairline scratches on the cap: radius, angle, length */
    for (auto &sc : scr) { sc[0] = (0.15f + 0.8f * R.next()) * capc; sc[1] = R.next() * 6.283f; sc[2] = 0.2f + 0.7f * R.next(); }
    auto outline = [&](float ph) { return 1.0f - 0.018f * (0.5f + 0.5f * std::cos(N * (ph - phase))); };
    auto height = [&](float x, float y) {
        float d = std::hypot(x, y) / r;
        if (d < capc - 0.03f) return Hc - 0.025f * r * (d / capc) * (d / capc);            /* the cap, a little domed */
        if (d < capc) return Hc - 0.025f * r - (d - (capc - 0.03f)) / 0.03f * 0.045f * r;   /* its chamfer */
        if (d < capc + groove) return Hs - 0.05f * r;                                     /* the recess */
        float dn = d / outline(std::atan2(y, x));
        if (dn >= 1.0f) return 0.0f;
        if (dn < top) { float q = (dn - capc) / (top - capc); return Hs - q * q * 0.14f * r; }   /* the top: domed a little */
        float t = (dn - top) / (1.0f - top);                                               /* the side, rounded at its top */
        return (Hs - 0.14f * r) * (1.0f - std::pow(t, 1.35f)) * (1.0f - 0.25f * t * t);
    };
    const float e = 0.45f;
    const int SS = r > 45.0f ? 2 : 3;
    return pixels(S, S, [&](float dx0, float dy0, float &cr, float &cg, float &cb, float &a) {
        float sr = 0, sg = 0, sb = 0, sa = 0;
        for (int sy = 0; sy < SS; sy++)
            for (int sx = 0; sx < SS; sx++) {
                float dx = dx0 + ((float)sx + 0.5f) / (float)SS - 0.5f, dy = dy0 + ((float)sy + 0.5f) / (float)SS - 0.5f;
                float d = std::hypot(dx, dy) / r, ph = std::atan2(dy, dx);
                float dn = d / outline(ph);
                if (dn >= 1.0f) {                            /* the panel: a soft long shadow and a dark contact */
                    float ox = dx - 0.2f * r, oy = dy - 0.32f * r;
                    float sd = std::hypot(ox, oy) / r;
                    float sh = 0.55f * std::exp(-std::pow(juce::jmax(0.0f, sd - 0.8f) / 0.42f, 2.0f));
                    float ao = 0.7f * std::exp(-(dn - 1.0f) / 0.035f);
                    sa += juce::jmin(0.92f, sh + ao * (1.0f - sh));
                    continue;
                }
                float hx = (height(dx + e, dy) - height(dx - e, dy)) / (2.0f * e);
                float hy = (height(dx, dy + e) - height(dx, dy - e)) / (2.0f * e);
                V3 n = nrm({ -hx, -hy, 1.0f });
                float vr, vg, vb;
                if (d < capc) {                              /* spun aluminium, brushed in rings, a few scratches */
                    float rr = d * r;
                    float grain = (hash1(std::floor(rr * 2.0f) + grainSeed) - 0.5f) * 0.05f + (hash1(std::floor(rr * 7.0f) + grainSeed * 3.0f) - 0.5f) * 0.03f;
                    V3 t = { -std::sin(ph), std::cos(ph), 0.0f };
                    float th = dot3(t, HALFK);
                    float aniso = std::pow(juce::jmax(0.0f, 1.0f - th * th), 40.0f) * 0.55f + std::pow(juce::jmax(0.0f, 1.0f - th * th), 400.0f) * 0.5f;
                    float ndl = juce::jmax(0.0f, dot3(n, KEY)), ndf = juce::jmax(0.0f, dot3(n, FILL));
                    V3 rf = { 2.0f * n.z * n.x, 2.0f * n.z * n.y, 2.0f * n.z * n.z - 1.0f };
                    float v = capTone * (0.3f + 0.55f * ndl + 0.1f * ndf) + grain + aniso + 0.12f * room(rf, 0.6f);
                    for (auto &sc : scr) {                   /* (hairlines across the brushing catch the light) */
                        float dr = std::abs(d - sc[0]) * r, da = std::remainder(ph - sc[1], 6.2831853f);
                        if (dr < 0.6f && std::abs(da) < sc[2]) v += 0.18f * (1.0f - dr / 0.6f) * std::abs(std::sin(ph - std::atan2(-0.7f, -0.5f)));
                    }
                    float fp = std::exp(-(std::pow(dx - smX, 2.0f) + std::pow(dy - smY, 2.0f)) / (smR * smR));   /* a fingertip's dull spot */
                    v = v * (1.0f - 0.12f * fp) + 0.02f * fp;
                    if (d > capc - 0.03f) v = v * (0.5f + 0.45f * clamp01(dot3(n, KEY))) + 0.55f * room(rf, 0.15f);   /* the chamfer: a bright edge where it faces the window */
                    vr = v; vg = v * 1.004f; vb = v * 1.025f;
                } else {                                     /* black plastic, satin gloss, fluted round its side */
                    float side = smooth01((dn - top) / 0.06f);
                    if (side > 0.0f) {                       /* the flutes: the side's normal turns a little left and right */
                        float w = std::sin(N * (ph - phase));
                        V3 t = { -std::sin(ph), std::cos(ph), 0.0f };
                        n = nrm({ n.x + t.x * w * 0.55f * side, n.y + t.y * w * 0.55f * side, n.z });
                    }
                    float wear = rubK * std::exp(-std::pow(std::remainder(ph - rubA, 6.2831853f) / rubW, 2.0f)) * (1.0f - side) * smooth01((dn - capc - groove) / 0.08f);
                    float rough = 0.28f + 0.45f * wear + (hash2(dx * 1.7f, dy * 1.7f) - 0.5f) * 0.12f;
                    V3 rf = { 2.0f * n.z * n.x, 2.0f * n.z * n.y, 2.0f * n.z * n.z - 1.0f };
                    float fres = 0.04f + 0.96f * std::pow(1.0f - juce::jmax(0.0f, n.z), 5.0f);
                    float ndl = juce::jmax(0.0f, dot3(n, KEY)), ndf = juce::jmax(0.0f, dot3(n, FILL));
                    float spec = std::pow(juce::jmax(0.0f, dot3(n, HALFK)), 30.0f + 90.0f * (1.0f - rough)) * (0.35f - 0.2f * wear) * gloss;
                    float refl = room(rf, rough) * (0.05f + 0.6f * fres) * gloss * (1.0f - 0.35f * wear);
                    float v = 0.008f * (0.2f + ndl) + 0.003f * ndf + spec + refl + haze + 0.012f * wear;
                    if (d < capc + groove) v *= 0.3f;
                    vr = v; vg = v; vb = v * 1.05f;
                }
                float cov = clamp01((1.0f - dn) * r * 1.5f + 0.5f);
                sr += vr * cov; sg += vg * cov; sb += vb * cov; sa += cov;
            }
        const float ns = (float)(SS * SS);
        sr /= ns; sg /= ns; sb /= ns; sa /= ns;
        a = sa;
        if (a > 0.0f) { cr = toScreen(sr / a); cg = toScreen(sg / a); cb = toScreen(sb / a); } else cr = cg = cb = 0.0f;
    });
}

/* a fader cap: black plastic, a rounded block with a dished top across which a white line is printed; it sits a
 * little crooked on its stem (tilt), the line worn at the ends where thumbs push it; its shadow falls longer the
 * farther it is from the lamp (fromLamp 0..1) */
Image faderCapPx(float u, juce::uint32 seed, float fromLamp)
{
    Rng2 R(seed);
    const float hw = 12.0f * u, hh = 7.0f * u, fil = 2.2f * u, H = 9.0f * u;
    const float tilt = (R.next() - 0.5f) * 0.045f, wear = 0.3f + R.next() * 0.6f, gloss = 0.8f + R.next() * 0.3f;
    const float lineOff = (R.next() - 0.5f) * 0.5f * u;
    const int W = (int)std::ceil(36.0f * u), Hh = (int)std::ceil(36.0f * u);
    const float ca = std::cos(tilt), sa_ = std::sin(tilt);
    auto box = [&](float x, float y) {                       /* (the cap's outline: a rounded rectangle) */
        float qx = std::abs(x) - (hw - fil), qy = std::abs(y) - (hh - fil);
        return std::hypot(juce::jmax(qx, 0.0f), juce::jmax(qy, 0.0f)) + juce::jmin(juce::jmax(qx, qy), 0.0f) - fil;
    };
    auto height = [&](float x, float y) {
        float s = box(x, y);
        if (s >= 0.0f) return 0.0f;
        float edge = juce::jmin(1.0f, -s / fil);
        float round = std::sqrt(juce::jmax(0.0f, 1.0f - (1.0f - edge) * (1.0f - edge)));   /* the edges rounded */
        float dish = 0.9f * u * (1.0f - std::pow(y / hh, 2.0f));                           /* the top dished across */
        return H * round - dish * edge;
    };
    const float e = 0.4f;
    const float shX = (1.2f + 1.6f * fromLamp) * u, shY = (2.2f + 2.8f * fromLamp) * u;
    return pixels(W, Hh, [&](float dx0, float dy0, float &cr, float &cg, float &cb, float &a) {
        float sr = 0, sg = 0, sb = 0, sa = 0;
        for (int sy = 0; sy < 2; sy++)
            for (int sx = 0; sx < 2; sx++) {
                float px = dx0 + ((float)sx + 0.5f) * 0.5f - 0.5f, py = dy0 + ((float)sy + 0.5f) * 0.5f - 0.5f;
                float x = px * ca + py * sa_, y = -px * sa_ + py * ca;   /* (the cap's own axes: tilted) */
                float s = box(x, y);
                if (s >= 0.0f) {
                    float ss = box(x - shX, y - shY);
                    float sh = 0.7f * std::exp(-std::pow(juce::jmax(0.0f, ss) / (2.4f * u + 1.5f * fromLamp * u), 2.0f));
                    float ao = 0.6f * std::exp(-s / (0.6f * u));
                    sa += juce::jmin(0.92f, sh + ao * (1.0f - sh));
                    continue;
                }
                float hx = (height(x + e, y) - height(x - e, y)) / (2.0f * e);
                float hy = (height(x, y + e) - height(x, y - e)) / (2.0f * e);
                V3 nl = nrm({ -hx, -hy, 1.0f });
                V3 n = { nl.x * ca - nl.y * sa_, nl.x * sa_ + nl.y * ca, nl.z };   /* (back to the screen's axes) */
                float rubbed = wear * std::exp(-std::pow(y / (hh * 0.5f), 2.0f)) * clamp01(-s / (2.0f * u));
                float rough = 0.3f + 0.4f * rubbed + (hash2(x * 2.1f, y * 2.1f) - 0.5f) * 0.1f;
                V3 rf = { 2.0f * n.z * n.x, 2.0f * n.z * n.y, 2.0f * n.z * n.z - 1.0f };
                float fres = 0.04f + 0.96f * std::pow(1.0f - juce::jmax(0.0f, n.z), 5.0f);
                float ndl = juce::jmax(0.0f, dot3(n, KEY)), ndf = juce::jmax(0.0f, dot3(n, FILL));
                float spec = std::pow(juce::jmax(0.0f, dot3(n, HALFK)), 30.0f + 80.0f * (1.0f - rough)) * 0.3f * gloss;
                float v = 0.01f * (0.2f + ndl) + 0.004f * ndf + spec + room(rf, rough) * (0.05f + 0.6f * fres) * gloss + 0.012f * rubbed + 0.002f;
                float ly = std::abs(y - lineOff) / (0.5f * u);   /* the printed line, worn thin at its ends */
                float lineEnd = 1.0f - clamp01((std::abs(x) - (hw - 4.0f * u)) / (2.0f * u)) * (0.4f + 0.6f * wear);
                if (ly < 1.0f && std::abs(x) < hw - 1.8f * u) {
                    float k = (1.0f - smooth01(ly * 1.4f - 0.4f)) * lineEnd * (0.75f + 0.25f * hash2(x * 3.0f, 1.0f));
                    v = v * (1.0f - k) + k * (0.55f + 0.35f * ndl + spec);
                }
                float cov = clamp01(-s + 0.5f);
                sr += v * cov; sg += v * cov; sb += v * 1.04f * cov; sa += cov;
            }
        sr *= 0.25f; sg *= 0.25f; sb *= 0.25f; sa *= 0.25f;
        a = sa;
        if (a > 0.0f) { cr = toScreen(sr / a); cg = toScreen(sg / a); cb = toScreen(sb / a); } else cr = cg = cb = 0.0f;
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
