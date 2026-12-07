# ARIA – handoff

**Stand (7.12.2026):** PR #32 "Neuer Look wie MATRATZE + WARM STRINGS als Startsound" offen (automerge).
- Knobs, fader caps, buttons: `aria_art::knobPx / faderCapPx / buttonPx` (src/Art.cpp), drawn per pixel at the
  screen's density (`aria_art::density`, cached by `aria_art::cached`), seeded per control.
- Panel life (lamp reflection, dust, lint, smudges, never on a part): `Panel::makeGrime / paintGrime`.
- PRESET display: click → menu of all sounds by category.
- New instance: WARM STRINGS (`setCurrentProgram(1)` in the processor, `setProgram(1)` in mpc/plugin/src/AriaMpc.cpp).
- `tools/render`: the panel and three zooms as PNGs (here built by hand against a local JUCE; needs Xrandr headers for CMake).

**Offen:** the MPC skin still uses the old 2x knob/fader pictures (`aria_art::knob/faderCap`) – could move to the new
ones when the skin is next rendered.

**Nächster Schritt:** Tom's feedback on the look in the DAW.

## Stand 7.12.2026 (Ende der Sitzung)
- PR #32 (gui-matratze): Potis 1:1 aus MATRATZE gui-realism (`mzk::knob`), abgenutzte Faderkappen/Buttons, Lampe/Staub, Preset-Menue, WARM STRINGS als Start.
- Schaerfe: Teile werden in exakt der Bildschirm-Dichte gerendert und auf ganze Pixel gelegt; waehrend des Zooms nur wenige Groessen (`aria_art::moving`), danach neu scharf.
- Hinweis: MATRATZE gui-realism ist dort noch nicht gemerged; aendert sich der Poti dort, hier nachziehen.
- Offen: MPC-Skin nutzt noch die alten Poti-Bilder (naechster Schritt: aus `knobPx` neu rendern).
