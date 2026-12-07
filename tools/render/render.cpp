/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ARIA) */
/* The panel as pictures, without a DAW: aria_render <out dir> [preset] [scale]
 * writes panel.png (the whole window at that scale, 2 pixels a point) and zoom<i>.png (section i zoomed, 1440 x 720). */
#include "PluginEditor.h"
#include <iostream>

static void writePng(const juce::Image &img, const juce::File &f)
{
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(img, os);
}

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "shots");
    dir.createDirectory();
    float scale = argc > 3 ? juce::String(argv[3]).getFloatValue() : 0.8f;
    AriaProcessor p;
    if (argc > 2) p.setCurrentProgram(juce::String(argv[2]).getIntValue());
    p.prepareToPlay(48000, 512);
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    for (int i = 0; i < 8; i++) p.processBlock(buf, midi);
    {
        AriaEditor ed(p);
        ed.setSize((int)std::lround(aria_ui::Panel::W * scale), (int)std::lround(aria_ui::Panel::H * scale));
        writePng(ed.createComponentSnapshot(ed.getLocalBounds(), true, 2.0f), dir.getChildFile("panel.png"));
        for (const char *z : { "4", "17", "19" }) {
            ed.setSize(1440, 720);
            ed.zoomTo(juce::String(z).getIntValue());
            writePng(ed.createComponentSnapshot(ed.getLocalBounds(), true, 2.0f), dir.getChildFile(juce::String("zoom") + z + ".png"));
            ed.zoomTo(-1);
        }
    }
    std::cout << "ok\n";
    return 0;
}
