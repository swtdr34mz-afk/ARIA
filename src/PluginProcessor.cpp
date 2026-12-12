/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ARIA) */
#include "PluginProcessor.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "SwtdWelcome.h"
#include "WindowSize.h"
#include "PluginEditor.h"
#include <cmath>
#include "SwtdFolder.h"

/* ------------------------------------------------------------------------------- parameters --- */
static juce::String paramName(int i)
{
    const aria_param_t *d = aria_param_info(i);
    juce::String n(d->name);
    if (i < GP_FIRST) n = juce::String(i < TP_COUNT ? "A " : "B ") + n;
    return n;
}

/* a knob's value as the panel and the host show it (dsp/params.c, shared with the MPC plugin) */
juce::String ariaValueText(int i, float v)
{
    char t[32];
    aria_value_text(i, v, t, (int)sizeof t);
    return juce::String(t);
}

juce::AudioProcessorValueTreeState::ParameterLayout AriaProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    float def[ARIA_NPARAM];
    aria_preset_values(0, def);
    for (int i = 0; i < ARIA_NPARAM; i++) {
        const aria_param_t *d = aria_param_info(i);
        juce::ParameterID id{ paramId(i), 1 };
        if (d->kind == PK_CHOICE) {
            juce::StringArray ch;
            for (int k = 0; k < d->count; k++) ch.add(d->choice[k]);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, paramName(i), ch, (int)def[i]));
        } else if (d->kind == PK_SWITCH) {
            /* (a choice OFF/ON, not a bool: it saves and restores exactly) */
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, paramName(i), juce::StringArray{ "OFF", "ON" }, def[i] > 0.5f ? 1 : 0));
        } else {
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                id, paramName(i), juce::NormalisableRange<float>(0.0f, 1.0f), def[i],
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([i](float v, int) { return ariaValueText(i, v); })));
        }
    }
    return layout;
}

AriaProcessor::AriaProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "ARIA", createLayout())
{
    for (int i = 0; i < ARIA_NPARAM; i++) {
        params.push_back(apvts.getParameter(paramId(i)));
        raw.push_back(apvts.getRawParameterValue(paramId(i)));
        sent[i] = -1.0f;
    }
    engine = aria_new(44100.0f);
    aria_factory_keymaps(engine);
    keepLegacyBank();
    loadUserPresets();
    setupRemote();
    setCurrentProgram(0);                    /* a new instance starts from the INIT PATCH (a saved state replaces it) */
}

/* the phone remote: timbre A's filters, envelopes and voice, the delay, ARP / LATCH / CHORD, ALL OFF and the presets
 * (< >) */
void AriaProcessor::setupRemote()
{
    using K = swtd::remote::Kind;
    auto a = [](int tp) { return paramId(TP(0, tp)); };
    for (auto [p, label] : {std::pair{(int)TP_F1_CUT, "Cutoff 1"}, {(int)TP_F1_RES, "Reso 1"}, {(int)TP_F1_ENV, "Env 1"}, {(int)TP_F1_HP, "High-Pass"},
                            {(int)TP_F2_CUT, "Cutoff 2"}, {(int)TP_F2_RES, "Reso 2"}, {(int)TP_MX_OVERLOAD, "Overload"}, {(int)TP_FM_AMT, "FM"}})
        remote.addParam(a(p), label, "FILTER");
    for (auto [p, label] : {std::pair{(int)TP_FE_A, "F Attack"}, {(int)TP_FE_D, "F Decay"}, {(int)TP_FE_S, "F Sustain"}, {(int)TP_FE_R, "F Release"},
                            {(int)TP_AE_A, "A Attack"}, {(int)TP_AE_D, "A Decay"}, {(int)TP_AE_S, "A Sustain"}, {(int)TP_AE_R, "A Release"}})
        remote.addParam(a(p), label, "ENVELOPES");
    for (auto [p, label] : {std::pair{(int)TP_L1_RATE, "LFO 1 Rate"}, {(int)TP_L1_AMT, "LFO 1 Amt"}, {(int)TP_L2_RATE, "LFO 2 Rate"}, {(int)TP_L2_AMT, "LFO 2 Amt"},
                            {(int)TP_DETUNE, "Detune"}, {(int)TP_GLIDE, "Glide"}, {(int)TP_VCA_SPREAD, "Spread"}})
        remote.addParam(a(p), label, "VOICE");
    remote.addParam(paramId(GP_VCM), "VCM", "VOICE");
    for (auto [p, label] : {std::pair{(int)GP_DL_MIX, "Delay Mix"}, {(int)GP_DL_FB, "Feedback"}, {(int)GP_DL_CHAR, "Character"}, {(int)GP_OUT_VOL, "Volume"}})
        remote.addParam(paramId(p), label, "PERFORM");
    remote.addParam(paramId(GP_ARP_ON), "Arp", "PERFORM", K::toggle);
    remote.addParam(paramId(GP_ARP_LATCH), "Latch", "PERFORM", K::toggle);
    remote.addParam(paramId(GP_CH_ON), "Chord", "PERFORM", K::toggle);
    remote.addAction("alloff", "All Off", "PERFORM", [this] { panicRequest = 1; }, K::pad);
    remote.setPresetHooks([this](int d) {
                              const int n = programCount();
                              if (n > 0)
                                  setCurrentProgram((juce::jlimit(0, n - 1, program) + d + n) % n);
                          },
                          [this] { return getProgramName(program); });
    remote.start();
}


AriaProcessor::~AriaProcessor() { aria_free(engine); }

bool AriaProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() ||
           layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void AriaProcessor::prepareToPlay(double sampleRate, int)
{
    const juce::ScopedLock sl(chordLock);
    aria_set_rate(engine, (float)sampleRate);
    for (int i = 0; i < ARIA_NPARAM; i++) sent[i] = -1.0f;
    sendParams(true);
    keyboardState.reset();
}

void AriaProcessor::sendParams(bool all)
{
    for (int i = 0; i < ARIA_NPARAM; i++) {
        float v = raw[(size_t)i]->load();
        if (all || v != sent[i]) { aria_param(engine, i, v); sent[i] = v; }
    }
}

/* ------------------------------------------------------------------------------------ MIDI --- */
void AriaProcessor::handleMidi(const juce::MidiMessage &m)
{
    const int ch = m.getChannel();
    /* MPE switches itself on: the controller's MPE message (RPN 6 on channel 1), or notes held on two member
       channels (2..16) at once */
    if (ch >= 1 && ch <= 16) {
        if (m.isController()) {
            const int c = m.getControllerNumber(), v = m.getControllerValue();
            if (c == 101) mpeRpn[ch][0] = v;
            else if (c == 100) mpeRpn[ch][1] = v;
            else if (c == 6 && ch == 1 && mpeRpn[1][0] == 0 && mpeRpn[1][1] == 6) mpeOn = v > 0;
        } else if (ch >= 2 && m.isNoteOn()) {
            for (int c = 2; c <= 16; c++) if (c != ch && mpeHeld[c] > 0) mpeOn = true;
            mpeHeld[ch]++;
        } else if (ch >= 2 && m.isNoteOff() && mpeHeld[ch] > 0) mpeHeld[ch]--;
    }
    aria_mpe(engine, mpeOn.load() ? 1 : 0);
    if (m.isNoteOn()) aria_note_on_ch(engine, m.getNoteNumber(), m.getNoteNumber(), m.getFloatVelocity(), ch);
    else if (m.isNoteOff()) aria_note_off(engine, m.getNoteNumber());
    else if (m.isPitchWheel()) aria_bend_ch(engine, (float)(m.getPitchWheelValue() - 8192) / 8192.0f, ch);
    else if (m.isChannelPressure()) aria_pressure_ch(engine, (float)m.getChannelPressureValue() / 127.0f, ch);
    else if (m.isAftertouch()) aria_pressure(engine, (float)m.getAfterTouchValue() / 127.0f);
    else if (m.isController()) {
        int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1) aria_modwheel(engine, (float)v / 127.0f);
        else if (cc == 64) aria_sustain(engine, v >= 64);
        else if (cc == 74) aria_slide(engine, ch, (float)v / 127.0f);   /* (MPE slide; nothing outside MPE) */
        else if (cc == 120) aria_panic(engine);
        else if (cc == 123) aria_all_off(engine);
    } else if (m.isAllNotesOff()) aria_all_off(engine);
}

void AriaProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const juce::ScopedTryLock sl(chordLock);
    int n = buffer.getNumSamples();
    if (!sl.isLocked()) { buffer.clear(); return; }      /* (the state is being loaded) */
    keyboardState.processNextMidiBuffer(midi, 0, n, true);
    sendParams(false);
    aria_offline(engine, isNonRealtime() ? 1 : 0);   /* (QUALITY RENDER 16X: 16x when the host renders) */
    {   /* the host's tempo and position: the arpeggiator's grid */
        float bpm = 60.0f + 140.0f * raw[GP_TEMPO]->load(); double ppq = 0.0; bool playing = false;   /* (TEMPO: without a host) */
        if (auto *ph = getPlayHead())
            if (auto pos = ph->getPosition()) {
                if (auto b = pos->getBpm()) bpm = (float)*b;
                if (auto q = pos->getPpqPosition()) ppq = *q;
                playing = pos->getIsPlaying();
            }
        aria_transport(engine, bpm, ppq, playing ? 1 : 0);
    }
    if (learnRequest.exchange(0)) aria_chord_learn(engine);
    if (cancelRequest.exchange(0)) aria_chord_cancel(engine);
    if (panicRequest.exchange(0)) aria_all_off(engine);

    float *l = buffer.getWritePointer(0);
    float *r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    std::vector<float> tmp;
    if (!r) { tmp.resize((size_t)n); r = tmp.data(); }
    int pos = 0;
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > pos) { aria_render(engine, l + pos, r + pos, at - pos); pos = at; }
        handleMidi(meta.getMessage());
    }
    if (pos < n) aria_render(engine, l + pos, r + pos, n - pos);
    if (buffer.getNumChannels() == 1)
        for (int i = 0; i < n; i++) l[i] = 0.5f * (l[i] + r[i]);
    for (int c = 2; c < buffer.getNumChannels(); c++) buffer.clear(c, 0, n);
    learning.store(aria_chord_learning(engine));
    activeVoices.store(aria_voices_active(engine));
    arpStep.store(aria_arp_step(engine));
    /* the screens */
    auto pack = [](const int8_t *n, int c) {
        uint64_t v = 0;
        for (int i = 0; i < c && i < 8; i++) v |= (uint64_t)(uint8_t)(n[i] + 1) << (8 * i);   /* (+1: 0 is none) */
        return v;
    };
    int8_t notes[16];
    int c = aria_held_notes(engine, notes);          /* every key held; with none, the last held stay shown */
    if (c) { lastNotes.store(pack(notes, c)); lastNotes2.store(c > 8 ? pack(notes + 8, c - 8) : 0); }
    c = aria_chord_learned(engine, notes);
    learnNotes.store(pack(notes, c));
    int map = (int)std::lround(raw[GP_CH_MAP]->load());
    uint64_t m[2] = { 0, 0 };
    for (int k = 0; k < 128; k++) if (aria_chord_get_key(engine, map, k, notes)) m[k >> 6] |= 1ull << (k & 63);
    keyMask[0].store(m[0]); keyMask[1].store(m[1]);
    int w = scopeW.load();
    for (int i = 0; i < n; i++) { scope[w] = 0.5f * (l[i] + (buffer.getNumChannels() > 1 ? r[i] : l[i])); w = (w + 1) & (SCOPE - 1); }
    scopeW.store(w);
}

int AriaProcessor::unpack(uint64_t v, int out[8])
{
    int c = 0;
    for (int i = 0; i < 8; i++) { int b = (int)((v >> (8 * i)) & 0xff); if (b) out[c++] = b - 1; }
    return c;
}

/* -------------------------------------------------------------------------------- programs --- */
static bool keptOnProgramChange(int i) { return i == GP_TEMPO || i == GP_QUALITY; }   /* (settings, not sound) */

void AriaProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= programCount()) return;
    program = index;
    std::vector<float> v((size_t)ARIA_NPARAM);
    if (index < ARIA_NPRESETS) aria_preset_values(index, v.data());
    else v = userPresets[(size_t)(index - ARIA_NPRESETS)].v;
    for (int i = 0; i < ARIA_NPARAM; i++) {
        if (keptOnProgramChange(i)) continue;
        auto *p = params[(size_t)i];
        p->setValueNotifyingHost(p->convertTo0to1(v[(size_t)i]));
    }
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String AriaProcessor::getProgramName(int index)
{
    if (index >= 0 && index < ARIA_NPRESETS) return ARIA_PRESETS[index].name;
    if (index >= ARIA_NPRESETS && index < programCount()) return userPresets[(size_t)(index - ARIA_NPRESETS)].name;
    return {};
}

juce::File AriaProcessor::presetFolder()
{
    return swtd::folder::of("ARIA").getChildFile("Presets");
}

/* the factory is now the INIT PATCH and three SIGNATURE sounds; a player who had CRUISE (ARIA) before keeps the old
 * bank, written once as their own presets into Presets/Legacy (new players start without it). Their own presets are
 * never touched. */
void AriaProcessor::keepLegacyBank()
{
    bool usedBefore = winsize::file("ARIA").existsAsFile() || swtd::folder::of("ARIA").isDirectory();
    if (!welcome::firstRun("CRUISE", usedBefore))
        return;
    auto folder = presetFolder().getChildFile("Legacy");
    if (!folder.createDirectory())
        return;
    float v[ARIA_NPARAM];
    for (int k = 0; k < ARIA_NLEGACY; k++) {
        aria_legacy_values(k, v);
        juce::XmlElement xml("ARIAPRESET");
        xml.setAttribute("name", juce::String(ARIA_LEGACY[k].name));
        xml.setAttribute("version", 1);
        for (int i = 0; i < ARIA_NPARAM; i++)
            xml.setAttribute("p" + juce::String(i), (double)v[i]);
        auto f = folder.getChildFile(juce::String(k + 1).paddedLeft('0', 3) + " " + juce::File::createLegalFileName(ARIA_LEGACY[k].name) + ".aria");
        if (!f.existsAsFile())
            xml.writeTo(f);
    }
}

void AriaProcessor::loadUserPresets()
{
    userPresets.clear();
    userCategories.clear();
    /* every subfolder is a category (Bass, Pads ...); loose files first, the old bank (Legacy) last */
    auto files = swtd::presets::files(presetFolder(), "*.aria");
    float def[ARIA_NPARAM];
    aria_preset_values(0, def);
    for (auto &f : files)
        if (auto xml = juce::XmlDocument::parse(f)) {
            if (!xml->hasTagName("ARIAPRESET")) continue;
            UserPreset u;
            u.name = xml->getStringAttribute("name", f.getFileNameWithoutExtension());
            u.v.resize((size_t)ARIA_NPARAM);
            for (int i = 0; i < ARIA_NPARAM; i++)     /* (a parameter the file lacks: INIT's) */
                u.v[(size_t)i] = juce::jlimit(0.0f, aria_param_max(i), (float)xml->getDoubleAttribute("p" + juce::String(i), def[i]));
            userPresets.push_back(std::move(u));
            userCategories.push_back(swtd::presets::categoryOf(f, presetFolder()));
        }
}

int AriaProcessor::savePreset(const juce::String &name)
{
    auto clean = name.trim().toUpperCase().substring(0, 20);
    if (clean.isEmpty()) return -1;
    juce::XmlElement xml("ARIAPRESET");
    xml.setAttribute("name", clean);
    xml.setAttribute("version", 1);
    for (int i = 0; i < ARIA_NPARAM; i++)
        xml.setAttribute("p" + juce::String(i), (double)params[(size_t)i]->convertFrom0to1(params[(size_t)i]->getValue()));
    auto folder = presetFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".aria"))) return -1;
    loadUserPresets();
    for (size_t i = 0; i < userPresets.size(); i++)
        if (userPresets[i].name == clean) {
            program = ARIA_NPRESETS + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

/* ----------------------------------------------------------------------------------- state --- */
void AriaProcessor::getStateInformation(juce::MemoryBlock &dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    xml->setAttribute("program", program);
    xml->setAttribute("editTimbre", editTimbre.load());
    xml->setAttribute("uiScale", (double)uiScale.load());
    xml->setAttribute("mpe", mpeOn.load() ? 1 : 0);
    {
        const juce::ScopedLock sl(chordLock);
        std::vector<uint8_t> blob((size_t)aria_chord_state_size());
        aria_chord_save(engine, blob.data());
        xml->setAttribute("chords", juce::Base64::toBase64(blob.data(), blob.size()));
    }
    copyXmlToBinary(*xml, dest);
}

void AriaProcessor::setStateInformation(const void *data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    program = juce::jlimit(0, programCount() - 1, xml->getIntAttribute("program", 0));
    editTimbre.store(juce::jlimit(0, 1, xml->getIntAttribute("editTimbre", 0)));
    uiScale.store((float)juce::jlimit(0.5, 1.5, xml->getDoubleAttribute("uiScale", 0.8)));
    mpeOn.store(xml->getIntAttribute("mpe", 0) != 0);
    juce::MemoryOutputStream blob;
    if (juce::Base64::convertFromBase64(blob, xml->getStringAttribute("chords"))) {
        const juce::ScopedLock sl(chordLock);
        aria_chord_load(engine, (const uint8_t *)blob.getData(), (int)blob.getDataSize());
    }
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor *AriaProcessor::createEditor() { return new AriaEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new AriaProcessor(); }
