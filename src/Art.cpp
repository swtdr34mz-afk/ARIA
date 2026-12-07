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
    /* one picture pixel on one screen pixel: its corner on a whole pixel (no resampling, no blur) */
    float px = std::round(x * d - (float)img.getWidth() * 0.5f), py = std::round(y * d - (float)img.getHeight() * 0.5f);
    g.drawImageTransformed(img, juce::AffineTransform::translation(px, py).scaled(1.0f / d));
    g.setOpacity(1.0f);
}

bool moving = false;
float density(juce::Graphics &g)
{
    /* the screen's own pixels a unit (pictures made for exactly these are drawn 1:1, sharp); in steps of 1/50 */
    float d = juce::jlimit(0.5f, 12.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (moving) return std::pow(2.0f, std::ceil(std::log2(d) * 4.0f - 0.05f) / 4.0f);   /* (zooming: a few sizes only) */
    return std::round(d * 50.0f) / 50.0f;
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
    float ceiling = 0.09f * std::pow(clamp01(rf.z), 3.0f);   /* (the room's ceiling, lit) */
    return 0.03f + 0.06f * clamp01(-rf.y * 0.8f + 0.3f) + win + wall + ceiling;
}
inline float toScreen(float v) { return 255.0f * std::pow(clamp01(v), 1.0f / 2.2f); }
}

/* The knobs: exactly MATRATZE's (its gui-realism version): a tall Moog knob seen a little from the front, glossy black
 * fluted skirt, a narrow top ring, a big spun-aluminium cap, years of use on it (use 0..1). */
namespace mzk {
using Rng = Rng2;
inline juce::uint8 u8(float v) { return clamp8(v); }
inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
struct V3 { float x, y, z; };
inline V3 nrm(float x, float y, float z) { float n = std::sqrt(x * x + y * y + z * z) + 1e-9f; return { x / n, y / n, z / n }; }
const V3 LMP = nrm(-0.5f, -0.75f, 1.1f);
const V3 HV = nrm(LMP.x, LMP.y, LMP.z + 1.0f);
inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float smoothstep(float e0, float e1, float x) { float t = clamp01((x - e0) / (e1 - e0)); return t * t * (3.0f - 2.0f * t); }
float envRefl(V3 n)
{
    float rx = 2 * n.z * n.x, ry = 2 * n.z * n.y, rz = 2 * n.z * n.z - 1;
    float up = clamp01(-ry * 0.6f + rz * 0.5f + 0.3f);
    float lamp = std::exp(-((rx - LMP.x) * (rx - LMP.x) + (ry - LMP.y) * (ry - LMP.y) + (rz - LMP.z) * (rz - LMP.z)) / 0.05f);
    float win = std::exp(-((rx + 0.1f) * (rx + 0.1f) + (ry + 0.9f) * (ry + 0.9f)) / 0.02f) * 0.4f;
    return 0.08f + 0.35f * up + 1.6f * lamp + win;
}
/* a picture made at twice the size, pixel by pixel (r, g, b 0..1, body coverage 0/1, shadow 0..1), scaled down */
template <typename F>
Image lit(int S, F f)
{
    const int S2 = S * 2;
    Image img(Image::ARGB, juce::jmax(1, S2), juce::jmax(1, S2), true);
    {
        juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
        const float c = (float)S2 * 0.5f;
        for (int y = 0; y < S2; y++)
            for (int x = 0; x < S2; x++) {
                float r = 0, g = 0, b = 0, body = 0, sh = 0;
                f(((float)x - c + 0.5f) * 0.5f, ((float)y - c + 0.5f) * 0.5f, r, g, b, body, sh);
                float a = body + sh * (1.0f - body);
                auto *p = (juce::PixelARGB *)bd.getPixelPointer(x, y);
                p->setARGB(u8(a * 255.0f), u8(clamp01(r) * 255.0f * body), u8(clamp01(g) * 255.0f * body), u8(clamp01(b) * 255.0f * body));
            }
    }
    return img.rescaled(juce::jmax(1, S), juce::jmax(1, S), juce::Graphics::highResamplingQuality);
}

float knobLift(float r) { return r * 0.30f; }
juce::Point<float> knobTop(float r, juce::uint32 seed)
{
    /* where the knob's top sits over its foot (as knob() draws it, in the same units as r): higher or lower, a hair askew */
    Rng R(seed);
    float h = knobLift(r) * (0.9f + 0.2f * R.next());
    float tx = (R.next() - 0.5f) * 0.07f * r, ty = (R.next() - 0.5f) * 0.05f * r;
    return { tx, -h * 0.5f + ty - knobLift(r) * 0.5f };
}

Image knob(float rFull, char kind, juce::uint32 seed, float use)
{
    /* a tall Moog knob seen a little from the front: glossy black fluted skirt whose side shows below its top, a
     * narrow top ring, a big spun-aluminium cap (a pointer knob: a smaller cap).
     * Eight years on stage and in the studio (use: 0 rarely touched .. 1 turned every day): each sits a little
     * differently (pushed further down or not, a hair askew on its shaft), the flutes' crests rubbed glossy where the
     * fingers grip, dust and grime in the grooves, the cap dulled and greasy where it is touched, fine scratches,
     * a fingerprint; the rarely used ones dusty but crisp. */
    Rng R(seed);
    const float rr = rFull;
    const int pad = (int)(rr * 0.8f);
    const int S = (int)(2.0f * rr + 2.0f * (float)pad);
    const float h = knobLift(rr) * (0.9f + 0.2f * R.next());            /* (how far down it was pushed) */
    const float tiltX = (R.next() - 0.5f) * 0.07f * rr;                 /* (a hair askew: the top off its foot) */
    const float tiltY = (R.next() - 0.5f) * 0.05f * rr;
    const float nfl = kind == 'c' ? 18.0f : 14.0f;
    const float ph = R.next() * 6.28f;
    const float capr = rr * (kind == 'c' ? 0.74f : kind == 's' ? 0.42f : 0.8f);
    const float bright = 0.96f + 0.08f * R.next();
    const float wear = juce::jlimit(0.0f, 1.0f, use * (0.75f + 0.5f * R.next()));
    const float dust = (1.0f - use) * (0.6f + 0.4f * R.next());
    std::vector<float> rings((size_t)(capr * 2.0f) + 8);
    {
        Rng rn(seed + 77u);
        float prev = 0;
        for (auto &v : rings) { float n = (rn.next() + rn.next() + rn.next() - 1.5f) * 1.4f; v = (n + prev) * 0.5f; prev = n; }
    }
    /* the cap's history: grease (where the thumb rests), a fingerprint, scratches (short arcs and lines) */
    const float gx = (R.next() - 0.5f) * capr * 0.6f, gy = (R.next() - 0.3f) * capr * 0.6f, gr = capr * (0.45f + 0.3f * R.next());
    const bool print = R.next() < 0.35f + 0.5f * use;
    const float fx = (R.next() - 0.5f) * capr * 0.8f, fy = (R.next() - 0.5f) * capr * 0.8f;
    struct Scratch { float x0, y0, x1, y1; };
    std::vector<Scratch> scr;
    int nscr = (int)(1 + use * 5.0f * R.next() + R.next() * 2.0f);
    for (int k = 0; k < nscr; k++) {
        float a = R.next() * 6.283f, rad = capr * (0.2f + 0.7f * R.next()), l = capr * (0.15f + 0.35f * R.next()), b = a + (R.next() - 0.5f) * 1.2f;
        float x0 = std::cos(a) * rad, y0 = std::sin(a) * rad;
        scr.push_back({ x0, y0, x0 + std::cos(b) * l, y0 + std::sin(b) * l });
    }
    auto noise = [](float x, float y, juce::uint32 sd) {   /* (smooth value noise, for grime and grease) */
        int xi = (int)std::floor(x), yi = (int)std::floor(y);
        float fx_ = x - (float)xi, fy_ = y - (float)yi;
        auto hs = [sd](int a, int b) { juce::uint32 h_ = (juce::uint32)a * 374761393u + (juce::uint32)b * 668265263u + sd * 2246822519u; h_ = (h_ ^ (h_ >> 13)) * 1274126177u; return (float)((h_ ^ (h_ >> 16)) & 0xffff) / 65535.0f; };
        fx_ = fx_ * fx_ * (3 - 2 * fx_); fy_ = fy_ * fy_ * (3 - 2 * fy_);
        float a = hs(xi, yi), b = hs(xi + 1, yi), c = hs(xi, yi + 1), d = hs(xi + 1, yi + 1);
        return a + (b - a) * fx_ + (c - a) * fy_ + (a - b - c + d) * fx_ * fy_;
    };
    const float ns = 6.0f / rr;   /* (grime's grain: a few blotches a knob) */
    return lit(S, [&](float dx, float dy, float &cr, float &cg, float &cb, float &body, float &sh) {
        const float tdx = dx - tiltX;
        const float ty = dy + h * 0.5f - tiltY;
        const float td = std::hypot(tdx, ty), tth = std::atan2(ty, tdx);
        const float rtop = rr * 0.95f * (1.0f + 0.045f * std::abs(std::cos(tth * nfl * 0.5f + ph)) - 0.03f);
        const bool top = td <= rtop;
        const float footy = h * 0.5f + std::sqrt(juce::jmax(0.0f, rr * rr - dx * dx));
        const bool side = !top && std::abs(dx) < rr && dy < footy && dy > -h * 0.5f + tiltY;
        float v = 0, tintR = 1.0f, tintB = 1.03f;
        if (side) {
            float a = std::asin(juce::jlimit(-1.0f, 1.0f, dx / rr));
            float flute = std::sin(a * nfl * 0.5f + ph);
            V3 n = nrm(std::sin(a) - 0.6f * flute, 0.25f, std::cos(a));
            float sd = juce::jmax(0.0f, dot3(n, LMP)), shh = juce::jmax(0.0f, dot3(n, HV));
            /* crests rubbed glossy by the fingers; grime and dust settled in the grooves, more toward the foot */
            float crest = clamp01(std::cos(a * nfl * 0.5f + ph) * 1.5f);
            float low = smoothstep(-h * 0.5f, footy, dy);
            float grime = clamp01(1.0f - crest) * (0.35f * dust + 0.15f * wear) * (0.4f + 0.6f * low) * (0.6f + 0.8f * noise(dx * ns, dy * ns, seed));
            v = 0.03f + 0.05f * sd + (0.7f + 0.5f * wear * crest) * std::pow(shh, 18.0f - 6.0f * wear * crest) + 0.06f * std::pow(shh, 4.0f);
            v *= 0.75f + 0.25f * smoothstep(footy, -h * 0.5f, dy);
            v = v * (1.0f - grime) + grime * 0.16f;
            tintR = 1.0f + grime * 0.08f;
        } else if (top && td > capr) {
            float tt = clamp01((td - capr) / (rr * 0.96f - capr));
            float ux = tdx / (td + 1e-6f), uy = ty / (td + 1e-6f);
            float fl = -std::sin(tth * nfl + ph) * 0.4f * tt;
            V3 n = nrm(ux * (0.25f + 0.9f * tt * tt) - uy * fl, uy * (0.25f + 0.9f * tt * tt) + ux * fl, 1.0f);
            float rd = juce::jmax(0.0f, dot3(n, LMP)), rh = juce::jmax(0.0f, dot3(n, HV));
            /* the top ring: polished smooth by thumbs on the used ones, dust in the flutes' ends on the others */
            float valley = clamp01(-std::cos(tth * nfl + ph)) * tt;
            v = 0.035f + 0.05f * rd + (0.7f + 0.4f * wear) * std::pow(rh, 40.0f - 15.0f * wear) + 0.08f * std::pow(rh, 6.0f) + envRefl(n) * 0.02f;
            float dg = valley * dust * 0.5f * (0.5f + noise(tdx * ns * 2, ty * ns * 2, seed + 3));
            v = v * (1 - dg) + dg * 0.2f;
        } else if (top) {
            float t_ = td / capr, chamf = smoothstep(0.9f, 0.99f, t_);
            float ux = tdx / (td + 1e-6f), uy = ty / (td + 1e-6f);
            V3 n = nrm(ux * 0.85f * chamf, uy * 0.85f * chamf, 1.0f);
            float thh = -uy * HV.x + ux * HV.y;
            float s_ = std::sqrt(clamp01(1.0f - thh * thh));
            float ringv = rings[(size_t)juce::jlimit(0, (int)rings.size() - 1, (int)(td * 2.0f))] * 0.014f;
            float litv = juce::jlimit(-1.0f, 1.0f, -(tdx * HV.x + ty * HV.y) / capr);
            float cd = juce::jmax(0.0f, dot3(n, LMP));
            /* grease where it is touched: the brushed sheen blurred, a dull haze over it */
            float gd = std::hypot(tdx - gx, ty - gy) / gr;
            float grease = wear * clamp01(1.0f - gd) * (0.55f + 0.45f * noise(tdx * ns * 3, ty * ns * 3, seed + 9));
            float aniso = std::pow(s_, 40.0f - 30.0f * grease);
            float al = 0.5f + 0.1f * cd + (0.38f - 0.18f * grease) * aniso + 0.12f * std::pow(s_, 5.0f) + ringv - 0.06f * t_ + 0.12f * litv + 0.05f * grease;
            if (print) {   /* a fingerprint's ridges, faint */
                float pd = std::hypot(tdx - fx, (ty - fy) * 1.25f);
                float pm = clamp01(1.0f - pd / (capr * 0.42f));
                al += pm * pm * 0.05f * std::sin(pd * 2.2f * 25.0f / rr) * (0.4f + wear);
            }
            for (auto &k : scr) {   /* scratches catch the lamp */
                float vx = k.x1 - k.x0, vy = k.y1 - k.y0, l2 = vx * vx + vy * vy;
                float u = juce::jlimit(0.0f, 1.0f, ((tdx - k.x0) * vx + (ty - k.y0) * vy) / (l2 + 1e-6f));
                float dd = std::hypot(tdx - (k.x0 + vx * u), ty - (k.y0 + vy * u));
                if (dd < 0.6f) al += (0.6f - dd) * 0.18f * (0.5f + 0.5f * std::abs(vx * HV.y - vy * HV.x) / std::sqrt(l2 + 1e-6f));
            }
            float chs = std::pow(juce::jmax(0.0f, dot3(n, HV)), 25.0f - 10.0f * wear);   /* (the bevel's edge worn round on used ones) */
            v = (al * (1 - chamf) + chamf * (0.22f + 0.9f * chs)) * bright * (1.0f - 0.08f * dust);
            tintR = 1.0f + 0.03f * grease;
            tintB = 1.03f - 0.03f * grease;
        }
        cr = v * tintR; cg = v * 1.01f; cb = v * tintB;
        body = (top || side) ? 1.0f : 0.0f;
        float sdist = std::hypot(dx - rr * 0.2f, dy - h * 0.5f - rr * 0.25f);
        float s1 = std::pow(clamp01(1.0f - (sdist - rr * 0.8f) / (rr * 0.7f)), 1.5f) * 0.6f;
        float cdist = std::hypot(dx, (dy - h * 0.5f) / 0.95f);
        sh = juce::jmax(s1, clamp01(1.0f - (cdist - rr) / (rr * 0.1f)) * 0.8f);
    });
}
} // namespace mzk

float knobLift(float r) { return mzk::knobLift(r); }
juce::Point<float> knobTop(float r, juce::uint32 seed) { return mzk::knobTop(r, seed); }
Image knobPx(float r, bool big, juce::uint32 seed, float use) { return mzk::knob(r, big ? 'c' : 'k', seed, use); }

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
