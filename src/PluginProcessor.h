/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ARIA) */
/* ARIA as a plugin (VST3, AU on the Mac) and a standalone app: the engine (dsp/aria.h), its parameters for the host
 * (automation, saved with the project), the factory sounds as the host's programs, MIDI in, and the chord memory's
 * key maps saved with the project. */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "aria.h"
#include "presets.h"
#include "SwtdRemote.h"
#include "HwLink.h"
#include "HwLinkTable.h"

class AriaProcessor : public juce::AudioProcessor
{
public:
    AriaProcessor();
    ~AriaProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "CRUISE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    /* A VST3 host (Cubase, FL Studio) sizes its program parameter when the plugin opens: a patch saved later lay
     * past that size, so the host answered the save with another patch. The VST3 host is told a fixed number
     * of slots instead; the slots past the real patches are empty. */
    static constexpr int HOST_PROGRAMS = 1024;
    int getNumPrograms() override { return wrapperType == wrapperType_VST3 ? juce::jmax(HOST_PROGRAMS, programCount()) : programCount(); }
    int programCount() const { return ARIA_NPRESETS + (int)userPresets.size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    /* the user's own sounds (SAVE): files in Documents/ARIA/Presets (the old name kept: the presets saved so far stay), after the factory ones */
    struct UserPreset { juce::String name; std::vector<float> v; };
    std::vector<UserPreset> userPresets;
    std::vector<juce::String> userCategories;   /* the subfolder each one is in ("" = none) */
    static juce::File presetFolder();
    void loadUserPresets();
    void keepLegacyBank();
    /* the folder read again (after an import): the sound playing keeps its number */
    void rescanUser()
    {
        auto cur = getProgramName(program);
        loadUserPresets();
        if (getProgramName(program) != cur)
            for (int i = programCount(); --i >= 0;)
                if (getProgramName(i) == cur) {
                    program = i;
                    break;
                }
        updateHostDisplay(ChangeDetails().withProgramChanged(true));
    }
    int savePreset(const juce::String &name);   /* the sound as it is, under this name: its program number (-1: failed) */

    juce::AudioProcessorValueTreeState apvts;
    static juce::String paramId(int i) { return "p" + juce::String(i); }
    juce::RangedAudioParameter *param(int i) const { return params[(size_t)i]; }
    /* HW LINK: the knobs turn a real Muse (src/HwLink.h) */
    hw::HwLink hwLink{hw::DEVICE, "CRUISE", hw::table(), [this](int p) { auto *q = param(p); return q->convertFrom0to1(q->getValue()); }};

    /* from the editor (the audio thread picks them up) */
    std::atomic<int> learnRequest{0};         /* LEARN pressed */
    std::atomic<int> cancelRequest{0};
    std::atomic<int> panicRequest{0};         /* ALL OFF */
    std::atomic<int> learning{0};             /* the chord memory's state, for the editor */
    std::atomic<int> editTimbre{0};
    std::atomic<bool> mpeOn{false};           /* MPE: each note its own bend, pressure and slide (saved with the project) */           /* the panel shows timbre A (0) or B (1) */
    int mpeHeld[17] = {}, mpeRpn[17][2] = {};   /* (MPE detection) */
    std::atomic<float> uiScale{0.8f};
    std::atomic<int> activeVoices{0};
    std::atomic<int> arpStep{-1};
    juce::MidiKeyboardState keyboardState;    /* (the standalone's keys, from the computer keyboard) */

    /* for the panel's screens (written each block): the chord memory's keys and notes, the scope */
    std::atomic<uint64_t> keyMask[2]{};       /* the keys with a chord in the key map shown */
    std::atomic<uint64_t> lastNotes{0}, lastNotes2{0}, learnNotes{0};   /* 8 notes each, a byte a note (0: none); lastNotes2: 9-16 */
    std::atomic<int> lastKey{-1};
    static constexpr int SCOPE = 4096;
    float scope[SCOPE] = {};
    std::atomic<int> scopeW{0};
    static int unpack(uint64_t v, int out[8]);

private:
    aria_t *engine = nullptr;
    std::vector<juce::RangedAudioParameter *> params;
    std::vector<std::atomic<float> *> raw;
    float sent[ARIA_NPARAM];
    int program = 0;
    juce::CriticalSection chordLock;          /* the key maps: the audio thread and the state */
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleMidi(const juce::MidiMessage &m);
    void sendParams(bool all);

public:
    /* the phone remote (swtd-remote/): the main controls from a phone on the Wi-Fi */
    swtd::remote::Remote remote{"CRUISE", juce::Colour(0xff35e6ff), this};

private:
    void setupRemote();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AriaProcessor)
};
