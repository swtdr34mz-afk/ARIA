/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ARIA) */
#include "PluginEditor.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>

using namespace aria_ui;
using juce::Colour;

namespace {
const Colour C_PANEL_TOP(0xff232427), C_PANEL(0xff1b1c1e), C_PANEL_BOT(0xff18191b);
const Colour C_LINE(0xff2c2d30), C_HEAD_LINE(0xff3a3b3f), C_TEXT(0xffcfd0d2), C_DIM(0xff8c8e92), C_WHITE(0xffe9e9ea);
const Colour C_TICK(0xff6c6f73), C_OLED(0xffdff3ff);
const Colour C_GLOW(0xff35e6ff);   /* the one colour everything lit glows in */
constexpr float PI = 3.14159265f;
constexpr float MAG = 13.0f;                /* (a section heading's magnifier: its width after the title) */
}

/* ------------------------------------------------------------------------------------ fonts --- */
static Fonts *fonts = nullptr;             /* (a plain pointer: nothing to free when the DLL unloads) */
Fonts &Fonts::get()
{
    if (fonts == nullptr) {
        fonts = new Fonts();
        fonts->semi = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize);
        fonts->bold = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize);
        fonts->mono = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
    }
    return *fonts;
}
void Fonts::release() { delete fonts; fonts = nullptr; }

UiResources::~UiResources()                 /* (the last editor closed: on the message thread, JUCE still up) */
{
    Fonts::release();
    aria_art::releaseCaches();
}
juce::Font Fonts::label(float h) const { return juce::Font(juce::FontOptions(semi).withHeight(print(h))).withExtraKerningFactor(0.06f); }
juce::Font Fonts::heading(float h) const { return juce::Font(juce::FontOptions(semi).withHeight(h < 20.0f ? h * headingScale : h)).withExtraKerningFactor(0.28f); }
juce::Font Fonts::oled(float h) const { return juce::Font(juce::FontOptions(mono).withHeight(h)).withExtraKerningFactor(0.08f); }

/* ---------------------------------------------------------------------------------- control --- */
Control::Control(Panel &p, int param, bool timbre, juce::String l) : label(std::move(l)), panel(p), rel(param), isTimbre(timbre) {}
int Control::index() const { return isTimbre ? TP(panel.proc.editTimbre.load(), rel) : rel; }
float Control::value() const
{
    auto *p = panel.proc.param(index());
    return p->convertFrom0to1(p->getValue());
}
void Control::setValue(float v)
{
    auto *p = panel.proc.param(index());
    p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(0.0f, aria_param_max(index()), v)));
    panel.touched(index());
}
bool Control::hostMenu(const juce::MouseEvent &e)
{
    menuClick = e.mods.isPopupMenu();
    if (!menuClick) return false;
    if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (auto *host = ed->getHostContext())
            if (auto menu = host->getContextMenuForParameter(panel.proc.param(index())))
                menu->showNativeMenu(ed->getMouseXYRelative());
    return true;
}
void Control::begin() { panel.proc.param(index())->beginChangeGesture(); panel.touched(index()); }
void Control::end() { panel.proc.param(index())->endChangeGesture(); }
bool Control::changed()
{
    float v = value();
    if (v == drawn && index() == drawnIndex) return false;
    drawn = v; drawnIndex = index();
    return true;
}

/* ------------------------------------------------------------------------------------- knob --- */
Knob::Knob(Panel &p, int param, bool timbre, juce::String l, bool b) : Control(p, param, timbre, std::move(l)), big(b) {}

/* the knob's body, scale and label are the panel's (Panel::paintKnob); the knob draws its pointer */
void Knob::paint(juce::Graphics &g)
{
    float w = (float)getWidth();
    float d = big ? 50.0f : 36.0f, R = d * 0.5f, ring = d + 14.0f;
    float cx = w * 0.5f, cy = ring * 0.5f + 1.0f;
    float a = -0.75f * PI + 1.5f * PI * (value() / aria_param_max(index()));
    float rc = R * (big ? 0.64f : 0.6f);
    float sx = std::sin(a), sy = -std::cos(a);
    g.setColour(juce::Colours::black.withAlpha(0.7f));
    g.drawLine(cx + sx * (rc + 1.5f) + 0.6f, cy + sy * (rc + 1.5f) + 0.8f, cx + sx * (R - 1.0f) + 0.6f, cy + sy * (R - 1.0f) + 0.8f, 2.4f);
    g.setColour(Colour(0xfff7f7f5));
    g.drawLine(cx + sx * (rc + 1.5f), cy + sy * (rc + 1.5f), cx + sx * (R - 1.0f), cy + sy * (R - 1.0f), 2.0f);
    g.setColour(Colour(0x55000000));                 /* (an engraved dot on the cap's edge) */
    g.fillEllipse(cx + sx * (rc - 3.2f) - 1.2f, cy + sy * (rc - 3.2f) - 1.2f, 2.4f, 2.4f);
}

void Knob::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = value(); begin(); }
void Knob::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || e.mods.isPopupMenu()) return;
    float range = aria_param_max(index());
    float sens = e.mods.isShiftDown() ? 900.0f : 220.0f;
    if (aria_param_info(index())->kind == PK_CHOICE) sens = 40.0f * range;   /* (40 px a step) */
    setValue(startV - (float)e.getDistanceFromDragStartY() / sens * range);
}
void Knob::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void Knob::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    auto *p = panel.proc.param(index());
    begin(); p->setValueNotifyingHost(p->getDefaultValue()); end();
}
void Knob::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    if (aria_param_info(index())->kind == PK_CHOICE) {    /* (a stepped knob: one choice a notch) */
        if (w.deltaY != 0) { begin(); setValue(value() + (w.deltaY > 0 ? 1.0f : -1.0f)); end(); }
        return;
    }
    begin(); setValue(value() + w.deltaY * 0.05f * aria_param_max(index())); end();
}

/* -------------------------------------------------------------------------------- LED list --- */
LedList::LedList(Panel &p, int param, bool timbre) : Control(p, param, timbre, {}) {}
void LedList::paint(juce::Graphics &g)
{
    auto *info = aria_param_info(index());
    int sel = (int)std::lround(value());
    g.setFont(Fonts::get().label(11.5f));
    for (int i = 0; i < info->count; i++) {
        float y = (float)(i * LINE) + 3.0f;
        juce::Rectangle<float> led(6.0f, y + 2.0f, 13.0f, 9.0f);   /* (room left of it: the glow fades out round) */
        g.setColour(juce::Colours::black.withAlpha(0.8f)); g.fillRoundedRectangle(led.expanded(1.2f), 2.5f);
        if (i == sel) {
            for (int r = 4; r >= 1; r--) { g.setColour(role.withAlpha(0.09f)); g.fillRoundedRectangle(led.expanded((float)r), 3.0f); }
            juce::ColourGradient lg(role.brighter(0.6f), led.getCentreX(), led.getY(), role, led.getCentreX(), led.getBottom(), false);
            g.setGradientFill(lg); g.fillRoundedRectangle(led, 2.0f);
            g.setColour(juce::Colours::white.withAlpha(0.45f)); g.fillRoundedRectangle(led.reduced(2.5f, 2.5f).withHeight(2.0f), 1.0f);
        } else {
            g.setColour(Colour(0xff1c1f22)); g.fillRoundedRectangle(led, 2.0f);
        }
        g.setColour(i == sel ? Colour(0xfff2f2f0) : Colour(0xff9a9da1));
        g.drawText(info->choice[i], 26, (int)y - 1, getWidth() - 26, 16, juce::Justification::centredLeft);
    }
}
void LedList::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    int i = juce::jlimit(0, (int)aria_param_info(index())->count - 1, (e.y - 3) / LINE);
    begin(); setValue((float)i); end();
}

/* ------------------------------------------------------------------------------------ fader --- */
Fader::Fader(Panel &p, int param, bool timbre, juce::String l) : Control(p, param, timbre, std::move(l)) {}
/* the slot, scale and label are the panel's (Panel::paintFader); the fader draws its cap */
void Fader::paint(juce::Graphics &g)
{
    float cx = (float)getWidth() * 0.5f, top = 4.0f, len = 110.0f;
    float y = top + 7.0f + (len - 14.0f) * (1.0f - value()) - 7.0f;
    float dn = aria_art::density(g);
    auto seed = (juce::uint32)index() * 17u;
    aria_art::drawCentred(g, aria_art::cached("f" + juce::String(dn, 2) + "_" + juce::String((int)seed),
                                              [&] { return aria_art::faderCapPx(dn, seed); }), cx, y + 10.2f, dn);   /* (the face's centre on the value) */
}

void Fader::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = value(); begin(); }
void Fader::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || e.mods.isPopupMenu()) return;
    float sens = e.mods.isShiftDown() ? 400.0f : 96.0f;
    setValue(startV - (float)e.getDistanceFromDragStartY() / sens);
}
void Fader::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void Fader::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    auto *p = panel.proc.param(index());
    begin(); p->setValueNotifyingHost(p->getDefaultValue()); end();
}

/* ----------------------------------------------------------------------------------- button --- */
Button::Button(Panel &p, Kind k, int param, bool timbre, juce::String l, int rv)
    : Control(p, param, timbre, std::move(l)), kind(k), radioValue(rv) {}

bool Button::isLit() const
{
    switch (kind) {
    case SWITCH: return value() > 0.5f;
    case RADIO: return (int)std::lround(value()) == radioValue;
    case CYCLE: return false;
    default: return lit && lit();
    }
}

void Button::paint(juce::Graphics &g)
{
    bool on = isLit();
    if (blink && blink()) on = (panel.blinkPhase / 8) % 2 == 0;
    auto ac = role;
    juce::Rectangle<float> b = small ? juce::Rectangle<float>(((float)getWidth() - 16.0f) * 0.5f, 2.0f, 16.0f, 16.0f)
                                     : juce::Rectangle<float>(((float)getWidth() - 34.0f) * 0.5f, 6.0f, 34.0f, 16.0f);
    float rad = small ? 8.0f : 3.5f;
    /* the well it sits in, then the rubber cap, made for the screen's pixels (lit: a light behind the rubber) */
    g.setColour(Colour(0xff050506)); g.fillRoundedRectangle(b.expanded(1.6f), rad + 1.4f);
    g.setColour(Colour(0x22ffffff)); g.drawLine(b.getX() - 1, b.getBottom() + 1.9f, b.getRight() + 1, b.getBottom() + 1.9f, 0.8f);
    {
        float dn = aria_art::density(g);
        auto seed = (juce::uint32)(getX() * 7 + getY() * 13) % 9u;
        juce::String key = "b" + juce::String(dn, 2) + (small ? "s" : "w") + ac.toString() + (on ? "1" : "0") + juce::String((int)seed);
        aria_art::drawCentred(g, aria_art::cached(key, [&] {
            return aria_art::buttonPx(b.getWidth() * dn, b.getHeight() * dn, rad * dn, ac, on, seed); }), b.getCentreX(), b.getCentreY(), dn);
    }
    juce::String t = label;
    if (kind == CYCLE) t = (label.isEmpty() ? "" : label + " ") + ariaValueText(index(), value());
    if (small) {
        g.setColour(on ? Colour(0xff151515) : C_DIM);
        g.setFont(Fonts::get().oled(10.0f));
        g.drawText(label, b, juce::Justification::centred);
        return;
    }
    g.setColour(Colour(0xfff2f2f2));   /* (printed white, lit or not) */
    g.setFont(Fonts::get().label(10.5f));
    g.drawFittedText(t, 0, (int)b.getBottom() + 3, getWidth(), 16, juce::Justification::centredTop, 1, 0.6f);
}

void Button::mouseDown(const juce::MouseEvent &e)
{
    if (kind != ACTION && hostMenu(e)) return;   /* (an action, INIT or LEARN, is no parameter: a right-click does nothing) */
    if (kind == ACTION && e.mods.isPopupMenu()) return;
    switch (kind) {
    case SWITCH: begin(); setValue(value() > 0.5f ? 0.0f : 1.0f); end(); break;
    case RADIO: begin(); setValue((float)radioValue); end(); break;
    case CYCLE: {
        int n = (int)aria_param_max(index()) + 1, v = (int)std::lround(value());
        v = e.mods.isShiftDown() ? (v + n - 1) % n : (v + 1) % n;   /* (shift-click: back) */
        begin(); setValue((float)v); end();
        break;
    }
    default: if (onPress) onPress(); break;
    }
    repaint();
}

/* ---------------------------------------------------------------------------------- step key --- */
StepKey::StepKey(Panel &p, int st) : Control(p, GP_ARP_STEP1 + st, false, juce::String(st + 1)), step(st) {}

void StepKey::paint(juce::Graphics &g)
{
    auto &P = panel.proc;
    int len = (int)std::lround(P.param(GP_ARP_LEN)->convertFrom0to1(P.param(GP_ARP_LEN)->getValue())) + 1;
    bool on = value() > 0.5f, inLen = step < len, now = panel.arpStep == step;
    auto ac = C_GLOW, now_c = Colour(0xffd8fbff);   /* cyan LEDs; the step playing nearly white */
    /* the LED above */
    juce::Rectangle<float> led((float)getWidth() * 0.5f - 6.0f, 2.0f, 12.0f, 4.0f);
    if (on && inLen) {
        g.setColour(ac.withAlpha(0.25f)); g.fillRoundedRectangle(led.expanded(2.5f, 2.0f), 3.0f);
        g.setColour(ac.brighter(0.3f)); g.fillRoundedRectangle(led, 2.0f);
    } else { g.setColour(Colour(0xff2a1510)); g.fillRoundedRectangle(led, 2.0f); }
    /* the key: a light keycap in its well */
    juce::Rectangle<float> k(3.0f, 11.0f, (float)getWidth() - 6.0f, (float)getHeight() - 14.0f);   /* (taller than wide) */
    g.setColour(Colour(0xff050506)); g.fillRoundedRectangle(k.expanded(2.0f), 3.2f);
    juce::Path cap; cap.addRoundedRectangle(k, 2.2f);
    juce::DropShadow(Colour(0x90000000), 3, { 0, 2 }).drawForPath(g, cap);
    Colour top = inLen ? Colour(0xffeeece6) : Colour(0xff8d8c88), bot = inLen ? Colour(0xffc4c2bb) : Colour(0xff6a6966);
    juce::ColourGradient cg(top, 0, k.getY(), bot, 0, k.getBottom(), false);
    g.setGradientFill(cg); g.fillPath(cap);
    juce::ColourGradient sheen(Colour(0x60ffffff), 0, k.getY(), Colour(0x00ffffff), 0, k.getY() + 10.0f, false);
    g.setGradientFill(sheen); g.fillRoundedRectangle(k.reduced(1.5f, 1.0f).withHeight(12.0f), 2.0f);
    if (now) {                                       /* the arp is on this step */
        g.setColour(now_c.withAlpha(0.55f)); g.fillPath(cap);
        g.setColour(now_c.brighter(0.4f)); g.strokePath(cap, juce::PathStrokeType(1.4f));
    }
    g.setColour(Colour(0xff1a1a1a)); g.strokePath(cap, juce::PathStrokeType(0.8f));
    g.setColour(inLen ? Colour(0xff3a3a3a) : Colour(0xff3c3c3a));
    g.setFont(Fonts::get().label(11.0f));
    g.drawText(label, k.withTrimmedTop(k.getHeight() * 0.45f), juce::Justification::centred);
}

void StepKey::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    begin(); setValue(value() > 0.5f ? 0.0f : 1.0f); end();
    repaint();
}

/* ---------------------------------------------------------------------------------- display --- */
void aria_ui::paintGlass(juce::Graphics &g, juce::Rectangle<float> r)
{
    /* behind glass: the bezel's shadow along the top, the room's lamp as a broad soft band from the upper left (no
       edges - it fades out every way), a faint brightening toward the top; the glass ends inside the screen */
    auto in = r.reduced(2.0f);
    juce::Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(in.toNearestInt());
    juce::ColourGradient top(Colour(0x16ffffff), 0, in.getY(), Colour(0x00ffffff), 0, in.getY() + in.getHeight() * 0.5f, false);
    g.setGradientFill(top); g.fillRect(in);
    const float cx = in.getX() + in.getWidth() * 0.28f, cy = in.getY() + in.getHeight() * 0.1f, rad = juce::jmax(in.getWidth(), in.getHeight()) * 0.55f;
    juce::ColourGradient lamp(Colour(0x14ffffff), cx, cy, Colour(0x00ffffff), cx + rad, cy, true);
    g.setGradientFill(lamp);
    g.fillEllipse(cx - rad, cy - rad, rad * 2.0f, rad * 2.0f);   /* (the whole circle: it fades to nothing at its edge) */
    juce::ColourGradient lip(Colour(0x50000000), 0, in.getY(), Colour(0x00000000), 0, in.getY() + 6.0f, false);
    g.setGradientFill(lip); g.fillRect(in.withHeight(6.0f));
}

void aria_ui::paintOled(juce::Graphics &g, juce::Rectangle<float> r)
{
    aria_art::bezel(g, r.reduced(3.0f));
}

void Display::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    paintOled(g, r);

    auto &P = panel.proc;
    int prog = P.getCurrentProgram();
    const juce::String dot = juce::String::fromUTF8("  \xc2\xb7  ");
    juce::String top = "TIMBRE " + juce::String(P.editTimbre.load() ? "B" : "A") + dot +
                       juce::String(prog + 1).paddedLeft('0', 3) + " " + (prog < ARIA_NPRESETS ? juce::String(ARIA_PRESETS[prog].category) : juce::String("USER")) +
                       dot + "VOICES " + juce::String(P.activeVoices.load());
    juce::String line;
    if (panel.learning == 1) { top = "CHORD LEARN"; line = "PLAY CHORD, PRESS LEARN"; }
    else if (panel.learning == 2) { top = "CHORD LEARN" + dot + "KEY MAP " + juce::String((int)std::lround(P.param(GP_CH_MAP)->convertFrom0to1(P.param(GP_CH_MAP)->getValue())) + 1); line = "PRESS THE KEY FOR IT"; }
    else if (panel.lastTouched >= 0 && juce::Time::getMillisecondCounter() - panel.touchedAt < 2500) {
        auto *p = P.param(panel.lastTouched);
        line = p->getName(40) + "  " + ariaValueText(panel.lastTouched, p->convertFrom0to1(p->getValue()));
    } else line = P.getProgramName(prog);
    g.setFont(Fonts::get().oled(12.0f));   /* (the top line: readable on a 1080p screen too) */
    g.setColour(Colour(0xff8d989e));
    g.drawText(top, r.reduced(12, 5).removeFromTop(14), juce::Justification::left);
    auto lr = r.reduced(12, 6).withTrimmedTop(15);
    g.setFont(Fonts::get().oled(17.0f));
    g.setColour(C_OLED.withAlpha(0.18f));
    g.drawFittedText(line.toUpperCase(), lr.translated(0, 0.6f).toNearestInt(), juce::Justification::left, 1, 0.7f);
    g.setColour(C_OLED);
    g.drawFittedText(line.toUpperCase(), lr.toNearestInt(), juce::Justification::left, 1, 0.7f);
    {                                                /* the menu's arrow: a click shows every sound */
        float ax = r.getRight() - 18.0f, ay = r.getY() + 12.0f;
        juce::Path tri; tri.addTriangle(ax - 5.0f, ay - 2.5f, ax + 5.0f, ay - 2.5f, ax, ay + 3.5f);
        g.setColour(Colour(0xff8d989e)); g.fillPath(tri);
    }
    aria_art::glass(g, r.reduced(3.0f));
}

void Display::mouseDown(const juce::MouseEvent &)
{
    auto &P = panel.proc;
    juce::PopupMenu menu;
    std::vector<juce::String> cats;                  /* the factory sounds by their category, then the user's */
    for (int i = 0; i < ARIA_NPRESETS; i++)
        if (std::find(cats.begin(), cats.end(), juce::String(ARIA_PRESETS[i].category)) == cats.end()) cats.push_back(ARIA_PRESETS[i].category);
    int cur = P.getCurrentProgram();
    for (auto &cat : cats) {
        juce::PopupMenu sub;
        bool has = false;
        for (int i = 0; i < ARIA_NPRESETS; i++)
            if (cat == ARIA_PRESETS[i].category) { sub.addItem(i + 1, ARIA_PRESETS[i].name, true, i == cur); has = has || i == cur; }
        menu.addSubMenu(cat, sub, true, nullptr, has);
    }
    if (P.programCount() > ARIA_NPRESETS) {
        juce::PopupMenu sub;
        bool has = false;
        has = cur >= ARIA_NPRESETS;
        swtd::presets::addGrouped(sub, P.userCategories, cur - ARIA_NPRESETS, [&](juce::PopupMenu &t, int u) {
            t.addItem(ARIA_NPRESETS + u + 1, P.getProgramName(ARIA_NPRESETS + u), true, ARIA_NPRESETS + u == cur);
        });
        menu.addSubMenu("USER", sub, true, nullptr, has);
    }
    menu.addSeparator();
    menu.addItem(100000, "MPE (each note its own bend, pressure, slide)", true, P.mpeOn.load());
    menu.addItem(900001, "HW LINK: your Muse ...", true, P.hwLink.following());
    juce::Component::SafePointer<Display> self(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMinimumWidth(getWidth()),
                       [self](int r) {
                           if (r <= 0 || self == nullptr) return;
                           if (r == 100000) { self->panel.proc.mpeOn = !self->panel.proc.mpeOn.load(); return; }
                           if (r == 900001) {
                               juce::CallOutBox::launchAsynchronously(self->panel.proc.hwLink.makePanel(),
                                                                      self->getScreenBounds(), nullptr);
                               return;
                           }
                           self->panel.proc.setCurrentProgram(r - 1);
                           self->panel.lastTouched = -1;
                           self->repaint();
                       });
}

/* ----------------------------------------------------------------------------- chord screen --- */
static juce::String noteName(int n)
{
    static const char *const N[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    return juce::String(N[((n % 12) + 12) % 12]) + juce::String(n / 12 - 1);
}
static const char *const PC[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };

juce::String aria_ui::chordName(const int *notes, int n)
{
    if (n <= 0) return {};
    int lo = 127, set = 0;
    for (int i = 0; i < n; i++) lo = std::min(lo, notes[i]);
    for (int i = 0; i < n; i++) set |= 1 << (notes[i] % 12);
    if (n == 1) return PC[notes[0] % 12];
    static const struct { int mask; const char *name; } T[] = {
        { 0x091, "" }, { 0x089, "m" }, { 0x049, "dim" }, { 0x111, "+" }, { 0x085, "sus2" }, { 0x0A1, "sus4" },
        { 0x291, "6" }, { 0x289, "m6" }, { 0x491, "7" }, { 0x891, "maj7" }, { 0x489, "m7" }, { 0x449, "m7b5" },
        { 0x249, "dim7" }, { 0x889, "mMaj7" }, { 0x095, "add9" }, { 0x08D, "madd9" }, { 0x495, "9" }, { 0x895, "maj9" },
        { 0x48D, "m9" }, { 0x4A1, "7sus4" }, { 0x081, "5" }, { 0x011, "(no5)" }, { 0x411, "7" }, { 0x811, "maj7" },
        { 0x409, "m7" }, { 0x00D, "m(add9)" }, { 0x885, "maj7sus2" }, { 0x485, "7sus2" }, { 0x295, "6/9" },
        { 0x4A9, "m11" }, { 0x8D1, "maj7#11" }, { 0x4B5, "11" }, { 0x695, "13" }, { 0x491 | 0x002, "7b9" }, { 0x4D1, "7#11" } };
    int order[12], no = 0;                            /* the bass as the root first, then the others */
    order[no++] = lo % 12;
    for (int pc = 0; pc < 12; pc++) if (((set >> pc) & 1) && pc != lo % 12) order[no++] = pc;
    for (int o = 0; o < no; o++) {
        int root = order[o], rel = 0;
        for (int pc = 0; pc < 12; pc++) if ((set >> pc) & 1) rel |= 1 << ((pc - root + 12) % 12);
        for (auto &t : T)
            if (t.mask == rel) {
                juce::String s = juce::String(PC[root]) + t.name;
                if (root != lo % 12) s += juce::String("/") + PC[lo % 12];
                return s;
            }
    }
    return juce::String(PC[lo % 12]) + "?";
}

void ChordScreen::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    paintOled(g, r);
    auto &P = panel.proc;
    auto &F = Fonts::get();
    auto par = [&](int i) { return P.param(i)->convertFrom0to1(P.param(i)->getValue()); };
    bool on = par(GP_CH_ON) > 0.5f, keyMode = par(GP_CH_KEY) > 0.5f;
    int map = (int)std::lround(par(GP_CH_MAP));
    int notes[16], n;
    juce::String top, big, small;
    if (panel.learning) {
        n = AriaProcessor::unpack(P.learnNotes.load(), notes);
        top = panel.learning == 1 ? "LEARN: PLAY THE CHORD" : "LEARN: PRESS ITS KEY";
    } else {
        n = AriaProcessor::unpack(P.lastNotes.load(), notes);
        n += AriaProcessor::unpack(P.lastNotes2.load(), notes + n);
        top = !on ? juce::String("PLAYED (MEMORY OFF)") : keyMode ? "KEY MAP " + juce::String(map + 1) : juce::String("CHORD");
        if (on && !keyMode && n <= 1) { n = AriaProcessor::unpack(P.learnNotes.load(), notes); }
    }
    big = n ? chordName(notes, n) : juce::String("-");
    for (int i = 0; i < n; i++) small += (i ? " " : "") + noteName(notes[i]);
    auto in = r.reduced(10, 6);
    g.setFont(F.oled(12.0f));
    g.setColour(Colour(0xff8d989e));
    g.drawText(top, in.removeFromTop(13), juce::Justification::left);
    g.setColour(C_OLED);
    g.setFont(F.oled(22.0f));
    g.drawFittedText(big, in.removeFromTop(26).toNearestInt(), juce::Justification::left, 1, 0.6f);
    g.setFont(F.oled(11.5f));
    g.setColour(C_OLED.withAlpha(0.75f));
    g.drawFittedText(small, in.removeFromTop(14).toNearestInt(), juce::Justification::left, 1, 0.6f);
    /* the keyboard: C2..B5; keys with a chord in this map a dot, the notes sounding lit */
    auto kb = in.withTrimmedTop(4);
    const int first = 36, octaves = 4, whites = octaves * 7;
    float ww = kb.getWidth() / (float)whites;
    uint64_t m0 = P.keyMask[0].load(), m1 = P.keyMask[1].load();
    auto has = [&](int k) { return keyMode && (((k < 64 ? m0 >> k : m1 >> (k - 64)) & 1ull) != 0); };
    auto lit = [&](int k) { for (int i = 0; i < n; i++) if (notes[i] == k) return true; return false; };
    static const int WO[7] = { 0, 2, 4, 5, 7, 9, 11 };
    auto ac = panel.accent;
    for (int w = 0; w < whites; w++) {
        int k = first + (w / 7) * 12 + WO[w % 7];
        juce::Rectangle<float> key(kb.getX() + (float)w * ww + 0.5f, kb.getY(), ww - 1.0f, kb.getHeight());
        g.setColour(lit(k) ? ac : C_OLED.withAlpha(0.16f));
        g.fillRect(key);
        if (has(k)) { g.setColour(lit(k) ? Colour(0xff111111) : C_OLED); g.fillEllipse(key.getCentreX() - 1.5f, key.getBottom() - 5.0f, 3.0f, 3.0f); }
    }
    for (int w = 0; w < whites; w++) {
        int d = w % 7;
        if (d == 2 || d == 6) continue;
        int k = first + (w / 7) * 12 + WO[d] + 1;
        juce::Rectangle<float> key(kb.getX() + (float)(w + 1) * ww - ww * 0.32f, kb.getY(), ww * 0.64f, kb.getHeight() * 0.58f);
        g.setColour(Colour(0xff07090a));
        g.fillRect(key.expanded(0.8f, 0));
        g.setColour(lit(k) ? ac : C_OLED.withAlpha(0.32f));
        g.fillRect(key);
        if (has(k)) { g.setColour(C_OLED); g.fillEllipse(key.getCentreX() - 1.5f, key.getBottom() - 5.0f, 3.0f, 3.0f); }
    }
    aria_art::glass(g, r.reduced(3.0f));
}

/* ------------------------------------------------------------------------------------ scope --- */
void Scope::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    paintOled(g, r);
    auto in = r.reduced(8, 8);
    g.setColour(C_OLED.withAlpha(0.07f));
    for (int i = 1; i < 4; i++) g.drawHorizontalLine((int)(in.getY() + in.getHeight() * (float)i / 4.0f), in.getX(), in.getRight());
    for (int i = 1; i < 8; i++) g.drawVerticalLine((int)(in.getX() + in.getWidth() * (float)i / 8.0f), in.getY(), in.getBottom());
    g.setFont(Fonts::get().oled(11.0f));
    g.setColour(Colour(0xff8d989e));
    g.drawText("OUT", in.removeFromTop(12).toNearestInt(), juce::Justification::left);
    auto &P = panel.proc;
    const int S = AriaProcessor::SCOPE, len = 640;
    int w = P.scopeW.load();
    /* a rising zero crossing, so the wave stands still */
    int start = (w - len - 1 + S) & (S - 1);
    for (int back = 0; back < 1200; back++) {
        int i = (w - len - 2 - back + 2 * S) & (S - 1), j = (i + 1) & (S - 1);
        if (P.scope[i] <= 0.0f && P.scope[j] > 0.0f) { start = j; break; }
    }
    float peak = 0.05f;
    for (int k = 0; k < len; k++) peak = std::max(peak, std::abs(P.scope[(start + k) & (S - 1)]));
    float gain = 0.9f / std::max(peak, 0.25f);
    juce::Path p;
    for (int k = 0; k < len; k++) {
        float x = in.getX() + in.getWidth() * (float)k / (float)(len - 1);
        float y = in.getCentreY() - juce::jlimit(-1.0f, 1.0f, P.scope[(start + k) & (S - 1)] * gain) * in.getHeight() * 0.5f;
        if (k == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
    }
    g.setColour(C_OLED.withAlpha(0.15f));
    g.strokePath(p, juce::PathStrokeType(3.5f));
    g.setColour(C_OLED);
    g.strokePath(p, juce::PathStrokeType(1.3f));
    aria_art::glass(g, r.reduced(3.0f));
}

/* ------------------------------------------------------------------------------------ panel --- */
Panel::Panel(AriaProcessor &p) : proc(p)
{
    Fonts::printScale = 1.3f;
    Fonts::headingScale = 1.15f;           /* (the desktop panel's print: larger, readable at the window's usual size) */
    setSize(W, H);
    build();
    /* PHONE: the phone remote's QR code, top right on the header line */
    phone = proc.remote.makeButton(juce::Colour(0xffd9dde0), juce::Colour(0xff202326));
    phone->setBounds(1640, 30, 100, 26);
    addAndMakeVisible(*phone);
    tag = juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize);
    startTimerHz(30);
}

void Panel::touched(int i) { lastTouched = i; touchedAt = juce::Time::getMillisecondCounter(); display.repaint(); }

Knob *Panel::knob(Module &m, int param, bool timbre, const char *label, bool big)
{
    auto *k = new Knob(*this, param, timbre, label, big);
    controls.emplace_back(k); addAndMakeVisible(k); m.knobs.push_back(k);
    return k;
}
Fader *Panel::fader(Module &m, int param, bool timbre, const char *label)
{
    auto *f = new Fader(*this, param, timbre, label);
    controls.emplace_back(f); addAndMakeVisible(f); m.faders.push_back(f);
    return f;
}
Button *Panel::button(Module &m, Button::Kind k, int param, bool timbre, const char *label, int radio)
{
    auto *b = new Button(*this, k, param, timbre, label, radio);
    b->role = m.col;
    controls.emplace_back(b); addAndMakeVisible(b); m.buttons.push_back(b);
    return b;
}

/* the sections' colours, as a hardware panel codes them: red the filters, envelopes and VCA; green the modulation and
 * the arpeggiator; amber the sources, the voices and the keys; ice white the effects and the output */
juce::Colour aria_ui::sectionColour(const juce::String &t)
{
    juce::ignoreUnused(t);
    return C_GLOW;   /* (one colour for everything that lights) */
}

void Panel::build()
{
    using B = Button;
    const int X0 = 64, ROW1 = 104, H1 = 300, ROW2 = 420, H2 = 232;
    auto add = [&](const char *title, int x, int y, int w, int h) -> Module & {
        modules.push_back(Module{ title, x, y, w, h, {}, {}, {}, false, sectionColour(title) });
        return modules.back();
    };
    modules.reserve(32);                     /* (the references below stay good) */
    int x = X0;
    { auto &m = add("MOD OSC", x, ROW1, 230, H1); x += 230;
      knob(m, TP_MO_FREQ, true, "FREQ"); knob(m, TP_MO_PITCH, true, "PITCH"); knob(m, TP_MO_FILTER, true, "FILTER");
      knob(m, TP_MO_PWM, true, "PWM"); knob(m, TP_MO_VCA, true, "VCA"); knob(m, TP_MO_PAN, true, "PAN");
      button(m, B::SWITCH, TP_MO_AUDIO, true, "AUDIO"); button(m, B::SWITCH, TP_MO_KBTRK, true, "KB");
      button(m, B::SWITCH, TP_MO_KBRESET, true, "RESET"); button(m, B::SWITCH, TP_MO_UNI, true, "UNI");
      button(m, B::CYCLE, TP_MO_WAVE, true, ""); button(m, B::CYCLE, TP_MO_PITCH_DEST, true, "P>");
      button(m, B::CYCLE, TP_MO_FILTER_DEST, true, "F>"); }
    { auto &m = add("OSCILLATOR 1", x, ROW1, 200, H1); x += 200;
      knob(m, TP_O1_FREQ, true, "FREQ"); knob(m, TP_O1_TRISAW, true, "TRI-SAW"); knob(m, TP_O1_PW, true, "WIDTH");
      knob(m, TP_O1_MIX, true, "WAVE MIX"); knob(m, TP_FM_AMT, true, "FM AMT");
      button(m, B::CYCLE, TP_O1_OCT, true, ""); button(m, B::SWITCH, TP_FM_21, true, "FM 2>1"); }
    { auto &m = add("OSCILLATOR 2", x, ROW1, 200, H1); x += 200;
      knob(m, TP_O2_FREQ, true, "FREQ"); knob(m, TP_O2_TRISAW, true, "TRI-SAW"); knob(m, TP_O2_PW, true, "WIDTH");
      knob(m, TP_O2_MIX, true, "WAVE MIX");
      button(m, B::CYCLE, TP_O2_OCT, true, ""); button(m, B::SWITCH, TP_O2_SYNC, true, "SYNC");
      button(m, B::SWITCH, TP_FM_12, true, "FM 1>2"); }
    { auto &m = add("MIXER", x, ROW1, 250, H1); x += 250;
      fader(m, TP_MX_O1, true, "OSC 1"); fader(m, TP_MX_RING, true, "RING"); fader(m, TP_MX_O2, true, "OSC 2");
      fader(m, TP_MX_MOD, true, "MOD"); fader(m, TP_MX_NOISE, true, "NOISE"); fader(m, TP_MX_OVERLOAD, true, "DRIVE"); }
    { auto &m = add("LADDER FILTERS", x, ROW1, 330, H1); x += 330;
      knob(m, TP_F1_CUT, true, "CUTOFF 1", true); knob(m, TP_F1_RES, true, "RES 1"); knob(m, TP_F2_RES, true, "RES 2");
      knob(m, TP_F2_CUT, true, "CUTOFF 2", true); knob(m, TP_F1_ENV, true, "ENV 1")->newRow = true; knob(m, TP_F2_ENV, true, "ENV 2");
      button(m, B::SWITCH, TP_F1_HP, true, "HP 1"); button(m, B::SWITCH, TP_F_LINK, true, "LINK");
      button(m, B::RADIO, TP_F_ORDER, true, "SER", ORD_SERIAL); button(m, B::RADIO, TP_F_ORDER, true, "STR", ORD_STEREO);
      button(m, B::RADIO, TP_F_ORDER, true, "PAR", ORD_PARALLEL);
      button(m, B::CYCLE, TP_F1_KB, true, "KB1"); button(m, B::CYCLE, TP_F2_KB, true, "KB2"); }
    { auto &m = add("FILTER ENV", x, ROW1, 231, H1); x += 231;
      fader(m, TP_FE_A, true, "A"); fader(m, TP_FE_D, true, "D"); fader(m, TP_FE_S, true, "S"); fader(m, TP_FE_R, true, "R");
      knob(m, TP_FE_CURVE, true, "CURVE");
      button(m, B::SWITCH, TP_FE_LOOP, true, "LOOP"); button(m, B::SWITCH, TP_FE_VEL, true, "VEL"); }
    { auto &m = add("AMP ENV", x, ROW1, 231, H1); x += 231;
      fader(m, TP_AE_A, true, "A"); fader(m, TP_AE_D, true, "D"); fader(m, TP_AE_S, true, "S"); fader(m, TP_AE_R, true, "R");
      knob(m, TP_AE_CURVE, true, "CURVE");
      button(m, B::SWITCH, TP_AE_LOOP, true, "LOOP"); button(m, B::SWITCH, TP_AE_VEL, true, "VEL"); }

    x = X0;
    { auto &m = add("LFO 1", x, ROW2, 140, H2); x += 140;
      knob(m, TP_L1_RATE, true, "RATE"); knob(m, TP_L1_AMT, true, "AMT")->newRow = true;
      button(m, B::CYCLE, TP_L1_WAVE, true, ""); button(m, B::CYCLE, TP_L1_DEST, true, ">"); }
    { auto &m = add("LFO 2", x, ROW2, 140, H2); x += 140;
      knob(m, TP_L2_RATE, true, "RATE"); knob(m, TP_L2_AMT, true, "AMT")->newRow = true;
      button(m, B::CYCLE, TP_L2_WAVE, true, ""); button(m, B::CYCLE, TP_L2_DEST, true, ">"); }
    { auto &m = add("PITCH LFO", x, ROW2, 130, H2); x += 130;
      knob(m, TP_PL_RATE, true, "RATE"); knob(m, TP_PL_SHAPE, true, "SHAPE"); knob(m, TP_PL_AMT, true, "AMT"); }
    { auto &m = add("PERFORM", x, ROW2, 116, H2); x += 116;
      knob(m, TP_GLIDE, true, "GLIDE"); knob(m, TP_BEND, true, "BEND"); }
    { auto &m = add("ARPEGGIATOR", x, ROW2, 190, H2); x += 190;
      knob(m, GP_ARP_GATE, false, "GATE"); knob(m, GP_ARP_SWING, false, "SWING"); knob(m, GP_TEMPO, false, "TEMPO");
      button(m, B::SWITCH, GP_ARP_ON, false, "ON"); button(m, B::SWITCH, GP_ARP_LATCH, false, "LATCH");
      button(m, B::CYCLE, GP_ARP_DIV, false, ""); button(m, B::CYCLE, GP_ARP_MODE, false, "");
      button(m, B::CYCLE, GP_ARP_OCT, false, ""); }
    { auto &m = add("CHORD MEMORY", x, ROW2, 200, H2); x += 200; m.accent = true;
      button(m, B::SWITCH, GP_CH_ON, false, "ON"); button(m, B::SWITCH, GP_CH_KEY, false, "KEY");
      auto *l = button(m, B::ACTION, GP_CH_ON, false, "LEARN");
      l->onPress = [this] { proc.learnRequest.store(1); };
      l->lit = [this] { return learning != 0; };
      l->blink = [this] { return learning != 0; };
      for (int i = 0; i < 8; i++) {
          auto *b = button(m, B::RADIO, GP_CH_MAP, false, "", i);
          b->label = juce::String(i + 1);
          b->small = true;
      } }
    { auto &m = add("VOICES", x, ROW2, 218, H2); x += 218;
      knob(m, TP_DETUNE, true, "DETUNE"); knob(m, GP_VC_SPLIT, false, "SPLIT"); knob(m, GP_VCM, false, "VCM");
      button(m, B::ACTION, 0, false, "EDIT A")->onPress = [this] { proc.editTimbre.store(0); repaint(); };
      m.buttons.back()->lit = [this] { return proc.editTimbre.load() == 0; };
      button(m, B::ACTION, 0, false, "EDIT B")->onPress = [this] { proc.editTimbre.store(1); repaint(); };
      m.buttons.back()->lit = [this] { return proc.editTimbre.load() == 1; };
      button(m, B::RADIO, GP_VC_MODE, false, "SINGLE", VC_SINGLE); button(m, B::RADIO, GP_VC_MODE, false, "SPLIT", VC_SPLIT);
      button(m, B::RADIO, GP_VC_MODE, false, "STACK", VC_STACK); button(m, B::CYCLE, GP_VC_VOICES_A, false, "A");
      button(m, B::SWITCH, TP_UNISON, true, "UNI"); button(m, B::SWITCH, TP_MONO, true, "MONO"); }
    { auto &m = add("VCA", x, ROW2, 130, H2); x += 130;
      knob(m, TP_VCA_LEVEL, true, "LEVEL"); knob(m, TP_VCA_PAN, true, "PAN"); knob(m, TP_VCA_SPREAD, true, "SPREAD"); }
    { auto &m = add("DIFFUSION DELAY", x, ROW2, 288, H2); x += 288;
      knob(m, GP_DL_TIME_L, false, "TIME L"); knob(m, GP_DL_TIME_R, false, "TIME R"); knob(m, GP_DL_FB, false, "FDBK");
      knob(m, GP_DL_CHAR, false, "CHAR"); knob(m, GP_DL_DIFF, false, "DIFF"); knob(m, GP_DL_MOD, false, "CHORUS");
      knob(m, GP_DL_MIX, false, "MIX");
      button(m, B::SWITCH, GP_DL_LINK, false, "LINK"); button(m, B::SWITCH, GP_DL_A, false, "A");
      button(m, B::SWITCH, GP_DL_B, false, "B"); }
    { auto &m = add("OUTPUT", x, ROW2, 120, H2);
      knob(m, GP_OUT_VOL, false, "VOLUME", true); knob(m, GP_OUT_LOWCUT, false, "LOW CUT"); }
    for (auto &m : modules) layoutModule(m);
    for (auto &m : modules)
        if (m.title == "PITCH LFO" && m.knobs.size() == 3) {   /* RATE and SHAPE apart at the top, AMOUNT large below */
            m.knobs[0]->setBounds(m.x + 12, m.y + 32, 50, 68);
            m.knobs[1]->setBounds(m.x + m.w - 62, m.y + 32, 50, 68);
            m.knobs[2]->big = true;
            m.knobs[2]->setBounds(m.x + (m.w - 70) / 2, m.y + 122, 70, 84);
        }
    /* the bottom band: LOW SPLIT, PLAY (HOLD), the ARP PATTERN's 16 steps, PRESET (the display and its keys) */
    {
        const int Y = BAND_Y, HB = BAND_H;
        int bx = X0;
        { auto &m = add("LOW SPLIT", bx, Y, 352, HB); bx += 352;
          /* as on the Prophet 67: the SPLIT knob steps OFF / -1 / -2 / -3 OCT, its LEDs beside it; POINT, BALANCE,
             LOW HOLD (the scales, key and follow stay in the engine at their defaults) */
          auto *sp = knob(m, GP_LS_SPLIT, false, "SPLIT"); auto *pt = knob(m, GP_LS_POINT, false, "POINT");
          auto *bl = knob(m, GP_LS_BALANCE, false, "BALANCE");
          auto *hd = button(m, B::SWITCH, GP_LS_HOLD, false, "LOW HOLD");
          auto *leds = new LedList(*this, GP_LS_SPLIT, false);
          leds->role = m.col;
          controls.emplace_back(leds); addAndMakeVisible(leds);
          /* SPLIT and its LEDs on the left; POINT and BALANCE large on the right, LOW HOLD under them */
          pt->big = bl->big = true;
          int ky = Y + 56, x = m.x + 24;
          sp->setBounds(x, ky, 50, 68); x += 58;
          leds->setBounds(x - 4, ky + 2, 78, 4 * LedList::LINE + 4);
          const int rc = m.x + m.w - 96;               /* (the right pair's centre) */
          pt->setBounds(rc - 76, Y + 26, 70, 84);
          bl->setBounds(rc + 6, Y + 26, 70, 84);
          hd->setBounds(rc - 29, Y + 120, 58, 38); }
        { auto &m = add("PLAY", bx, Y, 140, HB); bx += 140;
          button(m, B::SWITCH, GP_HOLD, false, "HOLD");
          auto *off = button(m, B::ACTION, 0, false, "ALL OFF");
          off->onPress = [this] { proc.panicRequest.store(1); };
          off->role = C_GLOW;
          m.buttons[0]->setBounds(m.x + (m.w - 58) / 2, Y + 44, 58, 38);   /* (one over the other, centred) */
          off->setBounds(m.x + (m.w - 58) / 2, Y + 104, 58, 38); }
        int px = bx;
        { auto &m = add("ARP PATTERN", bx, Y, 820, HB); bx += 820; (void)m; }
        {   /* the steps in four groups, LENGTH before them and ALL ON after */
            /* LENGTH and ALL ON side by side in the top left corner; the 16 steps large, filling the field below */
            const int gap = 4, group = 14, kw = (820 - 48 - 15 * gap - 3 * group) / 16, total = 16 * kw + 15 * gap + 3 * group;
            const int side = 70, kh = 92;
            int x0 = px + (820 - total) / 2, y0 = Y + 60 + (HB - 60 - 8 - kh) / 2;
            for (int i = 0; i < 16; i++) {
                auto *k = new StepKey(*this, i);
                controls.emplace_back(k); addAndMakeVisible(k); steps.push_back(k);
                k->setBounds(x0 + i * (kw + gap) + (i / 4) * group, y0, kw, kh);
            }
            auto *len = new Button(*this, Button::CYCLE, GP_ARP_LEN, false, "LENGTH");
            len->role = C_GLOW;
            controls.emplace_back(len); addAndMakeVisible(len);
            len->setBounds(px + 22, Y + 12, side, 38);
            auto *all = new Button(*this, Button::ACTION, 0, false, "ALL ON");
            all->role = C_GLOW;
            all->onPress = [this] {
                for (int i = 0; i < 16; i++) { auto *p = proc.param(GP_ARP_STEP1 + i); p->beginChangeGesture(); p->setValueNotifyingHost(1.0f); p->endChangeGesture(); }
            };
            controls.emplace_back(all); addAndMakeVisible(all);
            all->setBounds(px + 22 + side + 8, Y + 12, side, 38);
        }
        { auto &m = add("PRESET", bx, Y, 360, HB);
          addAndMakeVisible(display);
          display.setBounds(m.x + 12, Y + 26, m.w - 24, 58);
          auto *sv = button(m, B::ACTION, 0, false, "SAVE");
          sv->role = C_GLOW;
          sv->onPress = [this] {
              auto *w = new juce::AlertWindow("SAVE PRESET", "A name for this sound:", juce::MessageBoxIconType::NoIcon, this);
              w->addTextEditor("name", proc.getProgramName(proc.getCurrentProgram()));
              w->addButton("SAVE", 1, juce::KeyPress(juce::KeyPress::returnKey));
              w->addButton("CANCEL", 0, juce::KeyPress(juce::KeyPress::escapeKey));
              pfio::addButtons(*w);   /* Folder, Import... */
              pdlg::showInside(*this, w);
              w->enterModalState(true, juce::ModalCallbackFunction::create([this, w](int r) {
                  if (pfio::handle(r, *this, AriaProcessor::presetFolder(), ".aria", "preset", [this] { proc.rescanUser(); lastTouched = -1; repaint(); }))
                      return;
                  if (r == 1 && proc.savePreset(w->getTextEditorContents("name")) < 0)
                      pdlg::message(*this, "SAVE PRESET", "Could not save it.");
                  lastTouched = -1;
              }), true);
          };
          button(m, B::CYCLE, GP_QUALITY, false, "");
          for (int i = 0; i < 2; i++) {          /* the sound: back, on */
              auto *b = button(m, B::ACTION, 0, false, i ? "NEXT" : "PREV");
              b->role = C_GLOW;
              b->onPress = [this, i] {
                  int n = proc.programCount();
                  proc.setCurrentProgram((proc.getCurrentProgram() + (i ? 1 : n - 1)) % n);
                  lastTouched = -1;
              };
          }
          /* the keys under the display, evenly: SAVE's cap starts where the screen starts, NEXT's ends where it ends */
          const float l = (float)(m.x + 12) + 17.0f, r = (float)(m.x + m.w - 12) - 17.0f;
          for (size_t i = 0; i < m.buttons.size(); i++) {
              float c = l + (r - l) * (float)i / (float)(m.buttons.size() - 1);
              m.buttons[i]->setBounds((int)std::lround(c) - 40, Y + 104, 80, 38);
          } }
    }
    for (auto &m : modules) {
        if (m.title == "MIXER") { addAndMakeVisible(scope); scope.setBounds(m.x + 10, m.y + 182, m.w - 20, m.h - 188); }
        if (m.title == "CHORD MEMORY") { addAndMakeVisible(chordScreen); chordScreen.setBounds(m.x + 10, m.y + 26, m.w - 20, 116); }
    }
}

/* knobs flow from the top, faders under them, buttons from the bottom; each row centred */
void Panel::layoutModule(Module &m)
{
    const int pad = 10, inner = m.w - 2 * pad;
    int y = m.y + 28;
    auto breaks = [](juce::Component *c) { auto *k = dynamic_cast<Knob *>(c); return k != nullptr && k->newRow; };
    auto flow = [&](auto &items, auto wOf, auto hOf, int gapX, int gapY, int yTop) {
        size_t i = 0;
        int yy = yTop;
        while (i < items.size()) {
            size_t j = i; int rowW = 0, rowH = 0;
            while (j < items.size() && rowW + wOf(items[j]) + (j > i ? gapX : 0) <= inner && !(j > i && breaks(items[j]))) { rowW += wOf(items[j]) + (j > i ? gapX : 0); rowH = std::max(rowH, hOf(items[j])); j++; }
            if (j == i) j = i + 1;
            int xx = m.x + pad + (inner - rowW) / 2;
            for (size_t k = i; k < j; k++) { items[k]->setBounds(xx, yy, wOf(items[k]), hOf(items[k])); xx += wOf(items[k]) + gapX; }
            yy += rowH + gapY;
            i = j;
        }
        return yy;
    };
    auto kw = [](Knob *k) { return k->big ? 70 : 50; };
    auto kh = [](Knob *k) { return k->big ? 84 : 68; };
    auto fw = [](Fader *) { return 32; };
    auto fh = [](Fader *) { return 134; };
    if (!m.faders.empty()) y = flow(m.faders, fw, fh, 2, 8, y) + 2;
    if (!m.knobs.empty()) {
        /* (without faders: the knob rows spread evenly over the room above the buttons - no empty band between) */
        int top = y, end = flow(m.knobs, kw, kh, 4, 6, y);
        if (m.faders.empty()) {
            int rows = 0; { int rowW = 0; bool first = true; for (auto *k : m.knobs) { if (first || rowW + kw(k) + 4 > inner || k->newRow) { rows++; rowW = 0; } rowW += kw(k) + 4; first = false; } }
            int bRows = 0; { int rowW = 0; bool any = false; for (auto *b : m.buttons) if (!b->small) { if (!any || rowW + (b->kind == Button::CYCLE ? 58 : 42) > inner) { bRows++; rowW = 0; } rowW += (b->kind == Button::CYCLE ? 58 : 42) + 4; any = true; } }
            int dots = 0; for (auto *b : m.buttons) dots += b->small ? 1 : 0;
            int bottom = m.y + m.h - 6 - bRows * 42 - (dots ? 36 : 0) - (m.buttons.empty() ? 0 : 8);
            int slack = bottom - end;
            if (slack > 8 && rows > 0) {
                int add = slack / (rows + 1);
                end = flow(m.knobs, kw, kh, 4, 6 + add, top + add);
            }
        }
        y = end;
    }
    /* buttons: count the rows first, then lay them from the bottom */
    auto bw = [](Button *b) { return b->small ? 20 : (b->kind == Button::CYCLE ? 58 : 42); };
    auto bh = [](Button *b) { return b->small ? 20 : 38; };
    if (!m.buttons.empty()) {
        std::vector<Button *> big, dots;
        for (auto *b : m.buttons) (b->small ? dots : big).push_back(b);
        int hb = 0;
        { int rowW = 0, rows = big.empty() ? 0 : 1; for (auto *b : big) { if (rowW + bw(b) > inner) { rows++; rowW = 0; } rowW += bw(b) + 4; } hb = rows * 42; }
        if (!dots.empty()) hb += 36;
        int yb = m.y + m.h - hb - 6;
        int after = flow(big, bw, bh, 4, 4, yb);
        if (!dots.empty()) flow(dots, bw, bh, 2, 4, after + 2);
    }
}

/* a knob's fixed parts: its scale, its body (the shadow, the skirt, the cap) and its label */
void Panel::paintKnob(juce::Graphics &g, Knob &k)
{
    auto b = k.getBounds().toFloat();
    float d = k.big ? 50.0f : 36.0f, ring = d + 14.0f;
    float cx = b.getCentreX(), cy = b.getY() + ring * 0.5f + 1.0f;
    bool bip = aria_param_info(k.index())->kind == PK_BIPOLAR;
    bool step = aria_param_info(k.index())->kind == PK_CHOICE;
    int n = step ? (int)aria_param_max(k.index()) : 10;
    for (int i = 0; i <= n; i++) {
        float a = -0.75f * PI + 1.5f * PI * (float)i / (float)n;
        bool major = step || i == 0 || i == 10 || (bip && i == 5);
        float r0 = ring * 0.5f - (major ? 5.0f : 3.5f), r1 = ring * 0.5f;
        g.setColour(major ? Colour(0xfff0f0f0) : Colour(0xffb8babd));   /* (printed white, as on the original) */
        g.drawLine(cx + std::sin(a) * r0, cy - std::cos(a) * r0, cx + std::sin(a) * r1, cy - std::cos(a) * r1, major ? 1.4f : 1.0f);
    }
    {                                                /* the knob, made for the screen's pixels; each a little different */
        float dn = aria_art::density(g);
        auto seed = (juce::uint32)(k.index() * 31 + (k.big ? 7 : 0));
        float rp = d * 0.5f * dn;
        aria_art::drawCentred(g, aria_art::cached("k" + juce::String(rp, 1) + (k.big ? "b" : "s") + juce::String((int)seed),
                                                  [&] { return aria_art::knobPx(rp, k.big, seed); }), cx, cy, dn);
    }
    g.setColour(Colour(0xfff2f2f2));
    g.setFont(Fonts::get().label(11.5f));
    g.drawFittedText(k.label, (int)b.getX() + 3, (int)(b.getY() + ring + 3), (int)b.getWidth() - 6, 17, juce::Justification::centredTop, 1, 0.55f);   /* (a gap to the next label) */
}

/* a fader's fixed parts: the slot cut in the panel, the scale, the label */
void Panel::paintFader(juce::Graphics &g, Fader &f)
{
    auto b = f.getBounds().toFloat();
    float cx = b.getCentreX(), top = b.getY() + 4.0f, len = 110.0f;
    juce::Rectangle<float> slot(cx - 3.2f, top, 6.4f, len);   /* (a wide black slot, as on the original) */
    g.setColour(Colour(0x40ffffff)); g.fillRoundedRectangle(slot.translated(0, 1.0f), 2.5f);
    juce::ColourGradient sg(Colour(0xff000000), slot.getX(), 0, Colour(0xff141517), slot.getRight(), 0, false);
    g.setGradientFill(sg); g.fillRoundedRectangle(slot, 2.5f);
    /* the scale as on the original: white lines across, behind the slot (five, the middle one a little longer) */
    for (int i = 0; i <= 4; i++) {                   /* (each fader's lines meet its neighbour's: one ladder across) */
        float y = top + 7.0f + (len - 14.0f) * (float)i / 4.0f;
        g.setColour(Colour(0xffc9c9c9));         /* (solid: where two meet, no brighter spot) */
        g.drawLine(cx - 18.0f, y, cx + 18.0f, y, 1.1f);
    }
    g.setGradientFill(sg); g.fillRoundedRectangle(slot, 2.5f);
    g.setColour(Colour(0xfff2f2f2));
    g.setFont(Fonts::get().label(12.5f / Fonts::printScale));   /* (the faders stand close: their names only a little larger) */
    g.drawFittedText(f.label, (int)b.getX() + 1, (int)(top + len + 13), (int)b.getWidth() - 2, 17, juce::Justification::centredTop, 1, 0.55f);
}

/* ----------------------------------------------------------------------------- section zoom --- */

int Panel::tabAt(juce::Point<float> p) const
{
    auto hf = Fonts::get().heading(11.5f);
    for (int i = 0; i < (int)modules.size(); i++) {
        auto &m = modules[(size_t)i];
        float tw = juce::GlyphArrangement::getStringWidth(hf, m.title) + MAG;
        float cx = (float)m.x + (float)m.w * 0.5f, hy = (float)m.y + 9.0f;
        if (juce::Rectangle<float>(cx - tw * 0.5f - 8, hy - 10, tw + 16, 20).contains(p)) return i;
    }
    return -1;
}
juce::Rectangle<float> Panel::sectionRect(int i) const
{
    auto &m = modules[(size_t)i];
    return { (float)m.x, (float)m.y - 2.0f, (float)m.w, (float)m.h + 6.0f };
}
void Panel::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    int i = tabAt(e.position);
    if (i >= 0 && onSection) onSection(i);
}
void Panel::mouseMove(const juce::MouseEvent &e)
{
    setMouseCursor(tabAt(e.position) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

/* ------------------------------------------------------------------- the panel's life (no part under it) --- */
void Panel::makeGrime()
{
    grimeMade = true;
    std::vector<juce::Rectangle<float>> parts;      /* where nothing may lie: the parts (and their labels), the screens */
    for (auto *ch : getChildren()) parts.push_back(ch->getBounds().toFloat().expanded(3.0f, 3.0f).withTrimmedBottom(-14.0f));
    auto free = [&](juce::Rectangle<float> r) {
        if (r.getX() < 40.0f || r.getRight() > (float)W - 40.0f || r.getY() < 6.0f || r.getBottom() > (float)H - 6.0f) return false;
        for (auto &q : parts) if (q.intersects(r)) return false;
        return true;
    };
    juce::Random rnd(0xA41Au);
    for (int i = 0; i < 1400; i++) {                 /* dust: fine specks, a few bigger */
        float s = 0.25f + std::pow(rnd.nextFloat(), 3.0f) * 1.1f;
        juce::Rectangle<float> r(rnd.nextFloat() * (float)W, rnd.nextFloat() * (float)H, s, s * (0.7f + 0.5f * rnd.nextFloat()));
        if (free(r.expanded(1.0f))) specks.push_back({ r, 0.07f + 0.2f * rnd.nextFloat() * rnd.nextFloat() + (s > 0.9f ? 0.06f : 0.0f) });
    }
    for (int i = 0; i < 60 && lint.size() < 22; i++) {   /* lint: a few short curly fibres */
        juce::Point<float> p0(rnd.nextFloat() * (float)W, rnd.nextFloat() * (float)H);
        float len = 4.0f + rnd.nextFloat() * 9.0f, ang = rnd.nextFloat() * 6.283f, bend = (rnd.nextFloat() - 0.5f) * 2.4f;
        juce::Path f; f.startNewSubPath(p0);
        juce::Point<float> pt = p0;
        for (int k = 0; k < 6; k++) { ang += bend * 0.35f + (rnd.nextFloat() - 0.5f) * 0.6f; pt += { std::cos(ang) * len / 6.0f, std::sin(ang) * len / 6.0f }; f.lineTo(pt); }
        if (free(f.getBounds().expanded(1.5f))) lint.push_back({ f, 0.1f + 0.1f * rnd.nextFloat() });
    }
    for (int i = 0; i < 400 && smudges.size() < 9; i++) {   /* smudges: a fingertip's grease, soft, never over a part */
        float w = 18.0f + rnd.nextFloat() * 34.0f;
        juce::Rectangle<float> r(rnd.nextFloat() * (float)W, rnd.nextFloat() * (float)H, w, w * (0.55f + 0.3f * rnd.nextFloat()));
        if (free(r.expanded(2.0f))) smudges.push_back(r);
    }
}

void Panel::paintGrime(juce::Graphics &g)
{
    if (!grimeMade) makeGrime();
    /* the room's lamp: its reflection on the panel, a soft band from the top left, only seen here and there */
    juce::Random rnd(0x1A3Au);
    for (int i = 0; i < 7; i++) {
        float t = (float)i / 6.0f, x = 140.0f + t * 760.0f + (rnd.nextFloat() - 0.5f) * 80.0f, y = 40.0f + t * 330.0f;
        float w = 160.0f + rnd.nextFloat() * 220.0f, h = w * (0.3f + 0.2f * rnd.nextFloat());
        if (rnd.nextFloat() < 0.3f) continue;        /* (broken: here and there) */
        juce::ColourGradient lg(Colour(0xffffffff).withAlpha(0.022f + 0.016f * (1.0f - t)), x, y, Colour(0x00ffffff), x + w * 0.5f, y, true);
        g.setGradientFill(lg);
        g.fillEllipse(x - w * 0.5f, y - h * 0.5f, w, h);
    }
    for (auto &s : smudges) {                        /* grease: a dull sheen with a few ridges */
        juce::ColourGradient sg(Colour(0xffffffff).withAlpha(0.03f), s.getCentreX(), s.getCentreY(), Colour(0x00ffffff), s.getRight(), s.getCentreY(), true);
        g.setGradientFill(sg);
        g.fillEllipse(s);
        g.setColour(Colour(0xffffffff).withAlpha(0.018f));
        for (int k = 1; k < 4; k++) g.drawEllipse(s.reduced(s.getWidth() * 0.12f * (float)k, s.getHeight() * 0.12f * (float)k), 0.6f);
    }
    for (auto &s : specks) { g.setColour(Colour(0xffd8d6cf).withAlpha(s.a)); g.fillEllipse(s.r); }
    for (auto &l : lint) {
        g.setColour(Colour(0xffcfccc4).withAlpha(l.second));
        g.strokePath(l.first, juce::PathStrokeType(0.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

void Panel::paint(juce::Graphics &g)
{
    using namespace aria_art;
    if (!face.isValid()) {
        face = aria_art::panel(W - 68, H);
        sideL = woodPlate(34, H, false);
        sideR = woodPlate(34, H, true);
    }
    g.drawImage(sideL, juce::Rectangle<float>(0, 0, 34, (float)H), juce::RectanglePlacement::stretchToFit);
    g.drawImage(sideR, juce::Rectangle<float>((float)W - 34, 0, 34, (float)H), juce::RectanglePlacement::stretchToFit);
    g.drawImage(face, juce::Rectangle<float>(34, 0, (float)W - 68, (float)H), juce::RectanglePlacement::stretchToFit);
    for (float y : { 26.0f, (float)H - 26.0f }) {
        screw(g, { 46.0f, y }, 5.0f, 0.4f + y * 0.01f);   /* (the panel's screws, inside the wood) */
        screw(g, { (float)W - 46.0f, y }, 5.0f, 1.1f - y * 0.013f);
    }
    paintGrime(g);
    /* the header */
    auto &F = Fonts::get();
    auto brand = F.heading(36.0f).withExtraKerningFactor(0.42f);
    g.setColour(Colour(0x66000000));
    g.setFont(brand);
    g.drawText("CRUISE", 64, 23, 320, 44, juce::Justification::left);
    g.setColour(Colour(0xfff2f2f0));
    g.drawText("CRUISE", 64, 22, 320, 44, juce::Justification::left);
    float aw = juce::GlyphArrangement::getStringWidth(brand, "CRUISE");
    juce::ColourGradient dot(accent.brighter(0.4f), 64.0f + aw - 3.0f, 56.0f, accent.darker(0.3f), 64.0f + aw + 4.0f, 63.0f, false);
    g.setGradientFill(dot);
    g.fillEllipse(64.0f + aw - 4.0f, 56.0f, 7.0f, 7.0f);
    g.setColour(Colour(0xff9a9ca0));
    g.setFont(F.heading(11.0f));
    g.drawText(juce::String::fromUTF8("8-VOICE  \xc2\xb7  BI-TIMBRAL  \xc2\xb7  DUAL LADDER  \xc2\xb7  ANALOG MODELLING"), 64 + (int)aw + 26, 40, 760, 20, juce::Justification::left);
    auto groove = [&](float y) {                     /* a line cut in the panel: dark, lit below */
        g.setColour(Colour(0xcc000000)); g.drawLine(64.0f, y, (float)W - 64.0f, y, 1.0f);
        g.setColour(Colour(0x1effffff)); g.drawLine(64.0f, y + 1.0f, (float)W - 64.0f, y + 1.0f, 1.0f);
    };
    groove(86.0f);
    /* the modules: headings and separators */
    int lastRowY = -1;
    for (auto &m : modules) {
        lastRowY = m.y;
        /* the section's box, printed as on the original: a thin white line with rounded corners */
        juce::Rectangle<float> box((float)m.x + 3.0f, (float)m.y - 4.0f, (float)m.w - 6.0f, (float)m.h + 2.0f);
        g.setColour(Colour(0xffe6e6e6).withAlpha(0.82f)); g.drawRoundedRectangle(box, 5.0f, 1.1f);
        auto hf = F.heading(11.5f);
        float tw = juce::GlyphArrangement::getStringWidth(hf, m.title) + MAG;   /* (the title and its magnifier) */
        float cx = (float)m.x + (float)m.w * 0.5f, hy = (float)m.y + 9.0f;
        g.setColour(m.accent ? accent : Colour(0xfff4f4f4));
        g.setFont(hf);
        g.drawText(m.title, juce::Rectangle<float>(cx - tw * 0.5f - 4, hy - 8, tw - MAG + 8, 16), juce::Justification::centred);
        if (swtd::HelpSettings::zoom()) {             /* a small magnifier after the title: a click shows the section large (Section zoom on, in the ?) */
            const juce::Point<float> c(cx + tw * 0.5f - 4.5f, hy - 0.6f);
            g.setColour(Colour(0xffa9abaf));
            g.drawEllipse(juce::Rectangle<float>(6.4f, 6.4f).withCentre(c), 1.2f);
            g.drawLine(c.x + 2.3f, c.y + 2.3f, c.x + 4.6f, c.y + 4.6f, 1.6f);
        }
        if (m.accent) {
            g.setColour(Colour(0xff9a9ca0));
            g.setFont(F.heading(10.0f));
            g.drawText("KEY MAP", m.x, m.y + m.h - 15, m.w, 12, juce::Justification::centred);
        }
        for (auto *f : m.faders) paintFader(g, *f);
        for (auto *k : m.knobs) paintKnob(g, *k);
    }
    groove((float)H - 46.0f);
    g.setColour(Colour(0xff7c7e82));
    g.setFont(F.heading(11.0f));
    g.drawText(juce::String::fromUTF8("VST3  \xc2\xb7  STANDALONE  \xc2\xb7  MPC"), 64, H - 38, 400, 20, juce::Justification::left);
    if (tag.isValid()) {
        float th = 14.0f, tw = th * (float)tag.getWidth() / (float)tag.getHeight();
        g.setOpacity(0.92f);
        g.drawImage(tag, juce::Rectangle<float>((float)W - 64.0f - tw, (float)H - 35.0f, tw, th), juce::RectanglePlacement::centred);
        g.setOpacity(1.0f);
    }
}

void Panel::timerCallback()
{
    if (int p = watch.poll(proc); p >= 0 && p < ARIA_NPARAM) touched(p);
    blinkPhase++;
    int l = proc.learning.load();
    bool all = l != learning || proc.editTimbre.load() != shownEdit;
    learning = l;
    shownEdit = proc.editTimbre.load();
    arpStep = proc.arpStep.load();
    if (arpStep != shownStep) { shownStep = arpStep; for (auto *k : steps) k->repaint(); }
    if (proc.param(GP_ARP_LEN)->getValue() != shownLen) { shownLen = proc.param(GP_ARP_LEN)->getValue(); for (auto *k : steps) k->repaint(); }
    for (auto &c : controls)
        if (c->changed() || all || (learning && dynamic_cast<Button *>(c.get()))) c->repaint();
    display.repaint();
    chordScreen.repaint();
    scope.repaint();
}

/* ----------------------------------------------------------------------------------- editor --- */
/* the zoom's veil: the panel round the section shown darkened; a click there, or on the X, shows the whole panel
 * again; the section itself plays as ever */
struct AriaEditor::Shade : juce::Component {
    AriaEditor &ed;
    juce::Rectangle<float> hole;             /* (the section, in the editor's coordinates) */
    explicit Shade(AriaEditor &e) : ed(e) { setInterceptsMouseClicks(true, false); }
    juce::Rectangle<float> closeBox() const
    {
        float d = juce::jlimit(26.0f, 40.0f, hole.getWidth() * 0.05f);
        auto r = juce::Rectangle<float>(d, d).withCentre({ hole.getRight() - d * 0.05f, hole.getY() + d * 0.05f });
        return r.constrainedWithin(getLocalBounds().toFloat().reduced(4.0f));
    }
    bool hitTest(int x, int y) override
    {
        juce::Point<float> p((float)x, (float)y);
        return closeBox().contains(p) || !hole.contains(p);
    }
    void paint(juce::Graphics &g) override
    {
        juce::Path veil;
        veil.addRectangle(getLocalBounds().toFloat());
        veil.addRoundedRectangle(hole.expanded(3.0f), 6.0f);
        veil.setUsingNonZeroWinding(false);
        g.setColour(juce::Colours::black.withAlpha(0.74f));
        g.fillPath(veil);
        auto c = closeBox();                 /* the X: a round button in the panel's light grey */
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.fillEllipse(c.translated(0.0f, 2.0f));
        g.setColour(Colour(0xffd9dadc));
        g.fillEllipse(c);
        g.setColour(Colour(0xff151517));
        auto x = c.reduced(c.getWidth() * 0.32f);
        g.drawLine({ x.getTopLeft(), x.getBottomRight() }, 2.4f);
        g.drawLine({ x.getTopRight(), x.getBottomLeft() }, 2.4f);
    }
    void mouseDown(const juce::MouseEvent &) override { ed.zoomTo(-1); }
    void mouseMove(const juce::MouseEvent &e) override
    {
        setMouseCursor(closeBox().contains(e.position) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
};

AriaEditor::AriaEditor(AriaProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    shade = std::make_unique<Shade>(*this);
    addChildComponent(*shade);
    panel.onSection = [this](int i) { zoomTo(i); };
    /* the size it was left at, read before the limits below resize the empty window; a new instance (still at the
     * default size): the size last used anywhere */
    const float kept = proc.uiScale.load();
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio((double)Panel::W / Panel::H);
    setResizeLimits(Panel::W / 2, Panel::H / 2, Panel::W * 3 / 2, Panel::H * 3 / 2);
    float s = std::abs(kept - 0.8f) < 1e-4f ? (float)winsize::last("ARIA", 0.8) : kept;
    s = juce::jlimit(0.5f, 1.5f, s);
    sized = true;
    setSize((int)std::lround(Panel::W * s), (int)std::lround(Panel::H * s));
    help.withManual(kManual, juce::String::fromUTF8("CRUISE"));
    addAndMakeVisible(help);
    help.withZoom();
    help.onChange = [this] { if (!swtd::HelpSettings::zoom() && zoomed >= 0) zoomTo(-1); panel.repaint(); };
    placeHelp();
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        if (auto *k = dynamic_cast<aria_ui::Control *>(&c)) { f.param = proc.param(k->index()); f.label = k->label; }
        return f;
    });
    if (welcome::pending("CRUISE")) {
        welcome::Card::Info wi;
        wi.plugin = "CRUISE";
        wi.title = "CRUISE";
        wi.glow = C_GLOW;
        for (int i = 1; i < ARIA_NPRESETS && i <= 3; i++)
            { juce::String n(ARIA_PRESETS[i].name); wi.signature.add(n.startsWith("SIG ") ? n.substring(4) : n); }
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<AriaEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

AriaEditor::~AriaEditor() { anim.stopTimer(); }

juce::AffineTransform AriaEditor::panelTransform(int section) const
{
    const float s = (float)getWidth() / (float)Panel::W;
    if (section < 0) return juce::AffineTransform::scale(s);
    /* the section (and a margin) as large as the window allows, in its middle; at most 4 times the panel's size */
    auto r = panel.sectionRect(section).expanded(14.0f);
    float z = juce::jmin((float)getWidth() / r.getWidth(), (float)getHeight() / r.getHeight(), s * 4.0f);
    float tx = ((float)getWidth() - r.getWidth() * z) * 0.5f - r.getX() * z;
    float ty = ((float)getHeight() - r.getHeight() * z) * 0.5f - r.getY() * z;
    return juce::AffineTransform::scale(z).translated(tx, ty);
}

void AriaEditor::zoomTo(int section)
{
    if (section >= 0 && !swtd::HelpSettings::zoom()) return;   /* (Section zoom off, in the ?) */
    if (section == zoomed) section = -1;     /* (its heading again: back) */
    zoomed = section;
    animFrom = panel.getTransform();
    animTo = panelTransform(section);
    animStart = juce::Time::getMillisecondCounterHiRes() - (isShowing() ? 0.0 : 1000.0);   /* (not on screen: at once) */
    if (section >= 0) { shade->setVisible(true); shade->toFront(false); }
    anim.startTimerHz(60);
    animate();
}

void AriaEditor::animate()
{
    double t = juce::jlimit(0.0, 1.0, (juce::Time::getMillisecondCounterHiRes() - animStart) / 220.0);
    float e = (float)(1.0 - std::pow(1.0 - t, 3.0));   /* (eases out) */
    auto lerp = [e](float a, float b) { return a + (b - a) * e; };
    juce::AffineTransform m(lerp(animFrom.mat00, animTo.mat00), 0.0f, lerp(animFrom.mat02, animTo.mat02),
                            0.0f, lerp(animFrom.mat11, animTo.mat11), lerp(animFrom.mat12, animTo.mat12));
    panel.setTransform(m);
    auto *sh = static_cast<Shade *>(shade.get());
    if (zoomed >= 0) { sh->hole = panel.sectionRect(zoomed).transformedBy(m); sh->repaint(); }
    if (t >= 1.0) {
        anim.stopTimer();
        if (zoomed < 0) sh->setVisible(false);
    }
}

/* the "?": at the bottom, beside the maker's tag */
void AriaEditor::placeHelp() { help.place(1598.0f / (float)Panel::W, 872.0f / (float)Panel::H, 20.0f / (float)Panel::W); }   /* (bottom right, beside the maker's tag) */

void AriaEditor::resized()
{
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    placeHelp();
    float s = (float)getWidth() / (float)Panel::W;
    panel.setTransform(panelTransform(zoomed));
    if (shade) {
        shade->setBounds(getLocalBounds());
        if (zoomed >= 0) static_cast<Shade *>(shade.get())->hole = panel.sectionRect(zoomed).transformedBy(panel.getTransform());
    }
    if (!sized)
        return;
    proc.uiScale.store(s);
    winsize::remember("ARIA", (double)s);
}
