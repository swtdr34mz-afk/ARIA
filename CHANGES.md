# ARIA – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased

## 2.1.6
- MPE now switches itself on as soon as an MPE controller plays (or sends its MPE message) - no setting needed. The MPE switch still forces it on. <!-- no-announce -->

## 2.1.5
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->

## 2.1.4
- Your own presets come back: sounds saved in another place (an older name of the plugin's folder, or Documents/AppData when one of them was blocked on a start) are gathered once into your presets, folders included; nothing is overwritten or deleted <!-- no-announce -->

## 2.1.3
- New: the manual is now inside the plugin. "?" → Manual opens it right on the panel, no internet needed (Esc or X closes it). The online manual with pictures is still one click away. <!-- no-announce -->

## 2.1.2
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 2.1.1
- Your own presets can live in folders now: every subfolder of your preset folder (Bass, Pluck, Pads ...) shows up as its own category in the preset menu <!-- no-announce -->

## 2.1.0
- A fresh start: the factory is now the INIT PATCH plus three SIGNATURE sounds to learn from - ORBITAL DAWN (pad), POLY BRASS (poly) and OVERLOAD BASS (bass). CRUISE is an instrument to learn, not a preset dispenser
- Already had CRUISE? Your own presets stay right where they are, and the old factory presets are kept for you in Presets/Legacy
- New players get a short welcome card on the first start: start from INIT, learn from the SIGNATURE sounds, share your best sound on Discord - the Preset of the Month ships in the next update

## 2.0.1
- MPC: the pages in the new look – matte panel, printed frames, white fader caps, everything lit in cyan

## 2.0.0
- New name: CRUISE (formerly ARIA) – your projects and presets keep working; the installer removes the old ARIA files on the Mac (on Windows, delete ARIA.vst3 yourself or let P0RT4L do it)
- New look closer to the original: matte black panel with printed section frames, oiled teak cheeks, white fader caps on ladder scales, everything lit in cyan, screens behind glass

## 1.9.0
- HW LINK: ARIA's knobs turn a real Moog Muse live over MIDI (timbre A: have TIMBRE A selected on the Muse). Program menu (click the display) → HW LINK: pick the MIDI output and channel, CONNECT, then FOLLOW (every knob you turn) or SEND ALL (the whole sound). Mod oscillator, oscillators, FM, mixer, both filters, both envelopes, the LFOs, voice, delay, arp on/octaves, hold.

## 1.8.1
- MPE: switch it on in the program menu (click the display) - each note its own pitch bend (48 semitones), pressure and slide (CC 74 opens or closes that note's filters); saved with the project

## 1.8.0
- New: VCM (VOICES section, also on the phone): every voice gets its own small, fixed character - its oscillators a few cents off, its filters a little brighter or darker, its envelopes a shade quicker or slower - like a real instrument built from voice cards. 0 = off, so existing sounds stay as they are.
- The ? now sits right beside PHONE, and Section zoom (the magnifiers) can be switched on or off there (off by default).

## 1.7.1
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 1.7.0
- A new instance starts with WARM STRINGS instead of INIT (INIT stays the first sound in the list).
- New look: the knobs, fader caps and rubber buttons are drawn for your screen's pixels - sharp at any window size and in the zoom - and no two are exactly alike (ribbed skirts, spun caps, a little wear); the panel shows the room's lamp here and there, fine dust and lint, never on a knob.
- Click the sound's name in the PRESET display: every sound in a menu, by category (your own under USER).
- Fix: knob and fader labels no longer touch each other (WAVE MIX / FM AMT, the mixer's faders).

## 1.6.11
- Tests: a click test (wave, the effects in and out, a cutoff jump while a chord sounds) and a NaN test with every parameter at random run on every build. <!-- no-announce -->

## 1.6.10
- Type a value: Cmd-click (Ctrl-click on Windows/Linux) a knob or fader, type the number (units as shown: k, Hz, ms, s ...) or a switch's setting, Enter. Esc or a click elsewhere closes the box.

## 1.6.9
- Fix: chord changes written in the DAW keep every note - a note shared by both chords (its new start arriving before the old end) no longer drops out of the arpeggio or gets cut.

## 1.6.8
- Fix: no more hanging notes when you change the preset while holding keys (e.g. to a mono or arpeggiator preset, or back). Letting go of the keys now always ends the notes.

## 1.6.7
- Tests: the amp envelope's longest release is checked on every build. <!-- no-announce -->

## 1.6.6
- The display now also shows what you turn on a MIDI controller (MIDI learn) or what host automation moves: name and value, just like turning a knob with the mouse.

## 1.6.5
- Fix: Phone remote times out on some Windows PCs. The QR code could carry the address of Windows' Mobile Hotspot instead of your Wi-Fi. The plugin now picks the Wi-Fi first, and a new Network button in the PHONE panel switches to the next address if your PC has several. (Thanks Mywpmusic for the report!)
- Fix: Fast swipes on the phone remote no longer make a knob jump back and forth on a busy Wi-Fi.

## 1.6.4
- Fix: the window opens at the size you left it at again. The screen check from the last update shrank it too eagerly; now it only steps in when the window really would not fit on your screen. (Thanks Mywpmusic for the report!)

## 1.6.3
- Fix: the window no longer opens larger than your screen. A fresh install (or a size kept from a bigger screen) now opens at most about 86 % of the screen wide and 78 % high, so the title bar and the resize corner stay in reach - e.g. in Cubase. (Thanks jptoojptoo for the report!)

## 1.6.2
<!-- no-announce -->
- A preset has a new name (same sound): SCHMATZ LEAD.

## 1.6.1
- Larger, brighter print in the displays (the patch line, CHORD MEMORY, the scope), easier to read, also on a 1080p screen.

## 1.6.0
New: TOOLTIPS. Hold the mouse over any knob, fader or button: its name and one line on what it does (the same words as in the new manual). New: the ? button: it opens the manual, and switches the tooltips off and on again (for all swtdr34mz plugins at once).

## 1.5.1
<!-- no-announce -->
Fix: the phone remote connects at once - a phone browser's spare connections no longer hold it up, so no more scanning the QR code twice. The PHONE panel now says that Windows and the phone each ask once about network access.

## 1.5.0
New: PHONE REMOTE. Click PHONE at the top right, switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets timbre A's filters, envelopes and voice, the delay, Arp / Latch / Chord Memory, ALL OFF and the presets - nothing to install. Windows may ask once about network access: allow it for private networks.
New: your own phone page: tap EDIT on the phone to choose what is on it - hide controls, add any other control of the plugin, move and rename them, pick knob, fader or list and make your own tabs. Saved on this computer; DEFAULT brings the original page back.

## 1.4.2
<!-- no-announce -->
New: a Mac installer (.pkg). Double-click it and the VST3, the AU and the standalone app go into the right folders - no copying and no Terminal (xattr) step any more. The first time, macOS asks once: System Settings -> Privacy & Security -> Open Anyway. Under Customize you can leave parts out.
Based on the installer Adrian Dantas (github.com/adriandantas) built for HYDRATE - thank you!

## 1.4.1
Easier to read: the panel's print is larger - the knobs' and buttons' names by about a third, the sections' titles and the faders' names a little; long names are fitted to their place.

## 1.4.0
Sharing sounds made easy: the SAVE window has two new buttons.
- **Folder** opens the folder with your own presets in Explorer, Finder or the file manager.
- **Import...** takes in presets from someone else: pick one or more `.aria` files, or a `.zip` of them. They show up in the list right away; a preset you already have is not replaced.

## 1.3.8
After saving a sound of your own, the plugin now stays on it (before, Cubase, FL Studio and other VST3 hosts switched to another patch, so the new one had to be loaded again).

## 1.3.7
New: zoom into any section. Click a section's name (with the small magnifier) and that section fills the window, sharp and fully playable - great on small laptop screens. Click outside it, on the X, or on the name again to see the whole panel.

## 1.3.6
LOW SPLIT: POINT starts at C3 (before C4) - in a new instance, after INIT and in the factory sounds. Your saved projects and sounds keep their own split point.

## 1.3.5
New: ARIA for Linux - VST3, LV2 and a standalone app (64-bit, built on Ubuntu 22.04). Checked with pluginval like the Windows version.

## 1.3.4
The window opens as large as you left it - also after closing and reopening the DAW (before, it came back at the smallest size). A new instance starts at the size you used last.
Saving your own sounds fixed: the save window now opens inside the plugin (before, it could open hidden behind the DAW's plugin window, so nothing got saved). If Windows keeps apps out of the Documents folder, your sounds are saved in AppData instead. A failed save now says so.

## 1.3.3
(see the release page on GitHub)
