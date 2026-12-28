# TREEGONE – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased

## 3.2
- The filter envelope now opens the filter all the way: with CUTOFF closed and the envelope amount at its end it used to stop short of the top. The lower half of the amount knob is as before, the upper half reaches further. Your projects and presets sound as they did. <!-- no-announce -->

## 3.1
- MPE: the slide (CC 74) no longer shuts the filter on controllers that start it at 0 (like the Osmose). New MPE SLIDE menu: UP ONLY (new default), AROUND KNOB (the old way, kept by older projects) or OFF, plus its depth. <!-- no-announce -->

## 3.0
- Turning a knob or automating it is smooth now: levels, effects and modulation amounts no longer move in small steps <!-- no-announce -->

## 2.9
- Windows: dragging the window's corner is smooth again. One picture is stretched, and drawn sharp the moment you stop. <!-- no-announce -->

## 2.8
- The BBD echoes stay as loud in mono as in stereo: left and right now come at the same time, the width cancels out in mono. <!-- no-announce -->

## 2.7
- Windows: less CPU load while knobs move or are automated with the window open <!-- no-announce -->
- Resizing the window is smoother: the panel is stretched while you drag and drawn sharp once it stands still <!-- no-announce -->

## 2.6
- Fix: the echo no longer chirps when its TIME is thrown from one end to the other, and the first echo after a program change is in tune at once. <!-- no-announce -->

## 2.5
- The window opens smaller the first time: at most 70 % of the screen, so it fits inside a DAW's own frame; a size you have set yourself stays as it is <!-- no-announce -->

## 2.4
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: a knob turned with the mouse wheel just before the window closes no longer loses its automation in the DAW <!-- no-announce -->

## 2.3
- SOURCE: with no imported or user programs yet it stays on the current program and says so (it jumped back to 000)
- EFFECTS: the two parameter knobs are named for the chosen effect (TIME / FEEDBACK, RATE / DEPTH, FREQ / TRACK, DECAY / TONE)

## 2.2
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 2.1
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 2.0
- Version numbers are now the same scheme across all plugins. <!-- no-announce -->

## 1.11
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 1.10.21
- Sound: VCM key follow - each voice card now also has its own slight tuning scale, spot on at middle C and a few cents sharp or flat towards the ends of the keyboard, like the expo converters of real voice cards. <!-- no-announce -->

## 1.10.20
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 1.10.19
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 1.10.18
- Filter: the resonance gives out towards the very top, as an analogue filter's does - no piercing whistle with CUTOFF and RESONANCE all the way up. Self-oscillation below 10 kHz plays as before. <!-- no-announce -->

## 1.10.17
- MPC: the pages now use the panel's own knobs, buttons and cyan LEDs, as on the VST3.

## 1.10.16
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->
- Fix: program changes no longer click for a moment; MPE no longer switches itself on after a stuck note; MIDI Learn now writes clean automation; a project keeps its program by name. <!-- no-announce -->
- Fix: switching FX TYPE no longer causes dropouts at small buffers; clearing imported programs no longer shifts the selected user program. <!-- no-announce -->

## 1.10.15
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 1.10.14
- Sound: more analogue - the oscillators drift slowly like real VCOs (a gentle wander every few seconds instead of a fast wobble), the filter input runs hot with a touch of even harmonics, and a new output stage keeps big chords clean: a limiter rides the level instead of clipping, a little low-end weight, shrill highs tamed. Your patches keep their own character. <!-- no-announce -->

## 1.10.13
- MIDI Learn in the plugin itself: right click on a control, "MIDI Learn", move a knob on your controller - works in every DAW (Ableton too) and the Standalone; "Forget MIDI" removes it; saved with the project <!-- no-announce -->

## 1.10.12
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 1.10.11
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 1.10.10
- SysEx import removed: this is an instrument of its own, not an emulator of the hardware. Programs you imported before stay with your own programs <!-- no-announce -->
- The LOAD SYX button is now MPE (on/off, lit while on) <!-- no-announce -->

## 1.10.9
- Smoother filter knobs (two smoothing stages, so DAW automation and the knob's steps glide without stairs) <!-- no-announce -->

## 1.10.8
- MPE now switches itself on as soon as an MPE controller plays (or sends its MPE message) - no setting needed. The MPE switch still forces it on. <!-- no-announce -->

## 1.10.7
- Fix: POLY MOD FILTER ENV now works in both directions - turned to the negative side the filter envelope pulls the destination down instead of up, and the amount follows the knob

## 1.10.6
- UNISON: playing fast with overlapping keys no longer strikes extra notes when a key is let go <!-- no-announce -->

## 1.10.5
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->

## 1.10.4
- Your own presets come back: sounds saved in another place (an older name of the plugin's folder, or Documents/AppData when one of them was blocked on a start) are gathered once into your presets, folders included; nothing is overwritten or deleted <!-- no-announce -->

## 1.10.3
- New: the manual is now inside the plugin. "?" → Manual opens it right on the panel, no internet needed (Esc or X closes it). The online manual with pictures is still one click away. <!-- no-announce -->

## 1.10.2
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 1.10.1
- Your own presets can live in folders now: every subfolder of your preset folder (Bass, Pluck, Pads ...) shows up as its own category in the preset menu <!-- no-announce -->

## 1.10.0
- A fresh start: the factory is now the INIT PATCH plus three SIGNATURE sounds to learn from - TITAN ENSEMBLE (pad), CRIMSON BRASS (poly) and MOLTEN CORE (bass). TREEGONE is an instrument to learn, not a preset dispenser
- Already had TREEGONE? Your own programs stay right where they are, and the old factory programs (plus seven more new SIGNATURE sounds) are kept for you in Programs/Legacy
- New players get a short welcome card on the first start: start from INIT, learn from the SIGNATURE sounds, share your best sound on Discord - the Preset of the Month ships in the next update
- Reverb: ROOM, HALL and PLATE run on a new tank - dense, wide and smooth, no more springy, metallic ring. SPRING stays a spring.

## 1.9.1
- New: VCM (the program menu): every voice gets its own small, fixed character - a few cents off, a filter a little brighter or darker, a touch louder or quieter - like a real instrument built from voice cards. OFF by default, so existing sounds stay as they are
- New: CLAP version in every download (Windows: put the .clap into C:\Program Files\Common Files\CLAP, Linux: ~/.clap; the Mac installer does it for you)
<!-- no-announce -->

## 1.9.0
- New look: back to the original panel layout, made photo-real - matte black powder coat, maple cheeks, tall fluted knobs with a white dot, rubber keys lit from inside, the name on a vinyl sticker
- One light colour for everything: keys, LEDs and displays glow cyan with a soft analogue bloom, the displays behind smoked glass
- FILTER and AMPLIFIER laid out as on the hardware; the filter type is now on the FILTER title (click: next type, right click: types and SVF mode)
- PROGRAMS, ARPEGGIATOR and the bottom row rearranged with more room; the media-player skin stays available under SKIN

## 1.8.0
- New: HW LINK for your real Trigon-6 (GLOBALS > Hardware link: your Trigon-6). Choose its MIDI ports and CONNECT, then GET the sound being played, a program, a bank or all of them into a library (Documents/TREEGONE/Hardware Library, one .syx per sound, exactly as the Trigon sent it). LOAD a sound into TREEGONE, PLAY it on the Trigon, or WRITE it into one of its programs.
- New: FOLLOW - turn a knob in TREEGONE and the Trigon-6 follows (NRPN). Get a sound from the Trigon first: TREEGONE's changes go onto it, everything TREEGONE has no knob for stays as it was. On the Trigon, set GLOBALS > MIDI Param Receive to NRPN (or All) and MIDI SysEx on.

## 1.7.2
- Tests: a third NaN test plays one instance the way a host does (prepared again at another sample rate while notes sound, any block size, parameters at their ends, MPE, bend, sustain, host clock). <!-- no-announce -->

## 1.7.1
- MPE: switch it on in the program menu - each note its own pitch bend (48 semitones), pressure and slide (CC 74); saved with the project

## 1.7.0
- New: SKIN button (in PROGRAMS, right of PHONE) - pick the look from a list: the media player (default) or the four panels from before it (GRAPHITE, CHAMPAGNE, MIDNIGHT, FRONTIER) with their rendered knobs, LIGHT and HQ. It is remembered.
- Fix: a rare NaN (silence or a burst) from the SVF filter when its resonance glided down to zero - found by a new test at the sample rates and block sizes DAWs and pluginval use.
- Fix: on the older panels, LIGHT and GRAPHICS HQ no longer sit on top of TRANSPOSE (they moved next to SKIN).

## 1.6.11
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 1.6.10
- Fix: no more click when FDBK <> DRIVE jumps (a fast turn or automation): it glides over 12 ms now.
- Tests: the click test also moves the distortion and FDBK <> DRIVE, and holds a sharp or driven wave's own edges for no click. <!-- no-announce -->

## 1.6.9
- Fix: switching an effect on (or to another type) no longer clicks softly: it fills before it is heard, then fades in.
- Tests: a click test (wave, effect on/off, its type, a cutoff jump while a chord sounds) and a NaN test with every parameter at random run on every build. <!-- no-announce -->

## 1.6.8
- Type a value: Cmd-click (Ctrl-click on Windows/Linux) a knob or fader, type the number (units as shown: k, Hz, ms, s ...) or a switch's setting, Enter. Esc or a click elsewhere closes the box.

## 1.6.7
- Fix: Phone remote times out on some Windows PCs. The QR code could carry the address of Windows' Mobile Hotspot instead of your Wi-Fi. The plugin now picks the Wi-Fi first, and a new Network button in the PHONE panel switches to the next address if your PC has several. (Thanks Mywpmusic for the report!)
- Fix: Fast swipes on the phone remote no longer make a knob jump back and forth on a busy Wi-Fi.

## 1.6.6
- Fix: a note-on that simply comes twice (with one note-off) no longer leaves the note hanging. <!-- no-announce -->

## 1.6.5
- Fix: chord changes written in the DAW keep every note - a note shared by both chords (its new start arriving before the old end) no longer drops out of the arpeggio or gets cut.

## 1.6.4
- Fix: no more hanging notes when you change the program while holding keys (e.g. to a program with the arpeggiator or unison on, or back). Letting go of the keys now always ends the notes.

## 1.6.3
- Fix: the display of osc 2 and 3 PITCH no longer jumps (-18, -10, then -99): it now shows the tuning in semitones all the way, from -24 to +7, e.g. 0.0 in tune and -7.0 a fifth down. The sound was never affected. (Thanks RossoRacer for the report!)

## 1.6.2
- Tests: the amp envelope's longest release is checked on every build. <!-- no-announce -->

## 1.6.1
- Fix: the window opens at the size you left it at again. The screen check from the last update shrank it too eagerly; now it only steps in when the window really would not fit on your screen. (Thanks Mywpmusic for the report!)

## 1.6.0
- New look, TREEGONE's own: a 90s media-player skin. Bevelled grey windows with striped title bars, square bevelled buttons, phosphor-green displays and LEDs, a TREEGONE lettering in flame colours.
- Machined knobs with spun metal caps and a lamp's light falling across them, each one a little different.
- New layout: programs, effects, clock and arpeggiator along the top; oscillators, filter, LFO and modulation in the middle; low split, play and output along the bottom.
- LIGHT and GRAPHICS HQ are not needed with the new look and are gone from the panel.

## 1.5.1
- Fix: the window no longer opens larger than your screen. A fresh install (or a size kept from a bigger screen) now opens at most about 86 % of the screen wide and 78 % high, so the title bar and the resize corner stay in reach - e.g. in Cubase. (Thanks jptoojptoo for the report!)

## 1.5.0
- New look, TREEGONE's own: knobs and buttons rendered with real light and shadow, each one a little different, on a deep black panel.
- Amber section frames, an own TREEGONE lettering, end cheeks of dark anodised aluminium instead of wood.
- New: LIGHT (next to UNISON) - a lamp over the panel: scenes (studio, daylight, evening, stage, night), its place, warm or cool, soft or hard. Remembered for every instance.
- New: GRAPHICS HQ - lit: the finest picture; off: lighter, for slower computers.
- Gentle signs of use on the panel between the controls, and the lamp's reflection here and there.

## 1.4.3
<!-- no-announce -->
- A preset has a new name (same sound): Baumweg Brass. The voice menu says 6 voices (classic).

## 1.4.2
- Larger small print on the panel (button legends, LED lists, the octave and filter-type marks), easier to read, also on a 1080p screen.

## 1.4.1
<!-- no-announce -->
Fix: the phone remote connects at once - a phone browser's spare connections no longer hold it up, so no more scanning the QR code twice. The PHONE panel now says that Windows and the phone each ask once about network access.

## 1.4.0
New: TOOLTIPS. Hold the mouse over any knob, fader or button: its name and one line on what it does (the same words as in the new manual). New: the ? button: it opens the manual, and switches the tooltips off and on again (for all swtdr34mz plugins at once).

## 1.3.0
New: PHONE REMOTE. Click PHONE in PROGRAMS (beside LOAD SYX), switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets the filter, both envelopes, the effects, Arp / Seq / Unison / Glide, HOLD, PANIC and the programs - nothing to install. Windows may ask once about network access: allow it for private networks.
New: your own phone page: tap EDIT on the phone to choose what is on it - hide controls, add any other control of the plugin, move and rename them, pick knob, fader or list and make your own tabs. Saved on this computer; DEFAULT brings the original page back.

## 1.2.1
<!-- no-announce -->
New: a Mac installer (.pkg). Double-click it and the VST3, the AU and the standalone app go into the right folders - no copying and no Terminal (xattr) step any more. The first time, macOS asks once: System Settings -> Privacy & Security -> Open Anyway. Under Customize you can leave parts out.
Based on the installer Adrian Dantas (github.com/adriandantas) built for HYDRATE - thank you!

## 1.2.0
New: section zoom. Click a section's name (OSCILLATORS or FILTER; a small magnifier shows under the mouse) and that section fills the window, sharp and fully playable - handy on small screens and laptops. The X, ESC, a click beside it or on its name again brings back the whole panel. (The MPC version stays as it is.)

## 1.1.0
Sharing sounds made easy: the WRITE window has two new buttons.
- **Folder** opens the folder with your own programs in Explorer, Finder or the file manager.
- **Import...** takes in programs from someone else: pick one or more `.treegone` files, or a `.zip` of them. They show up in the list right away; a program you already have is not replaced.

## 1.0.12
New: TREEGONE for Linux - VST3, LV2 and a standalone app (64-bit, built on Ubuntu 22.04). Checked with pluginval like the Windows version.

## 1.0.11
The window opens as large as you left it - also after closing and reopening the DAW (before, it came back at the smallest size). A new instance starts at the size you used last.
Saving your own sounds fixed: the save window now opens inside the plugin (before, it could open hidden behind the DAW's plugin window, so nothing got saved). If Windows keeps apps out of the Documents folder, your sounds are saved in AppData instead. A failed save now says so.

## 1.0.10
(see the release page on GitHub)
