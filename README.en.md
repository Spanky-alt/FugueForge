# FugueForge

[Инструкция на русском](README.md)

A fugue composer for Windows and macOS: a VST3 and Audio Unit plug-in for Ableton Live and other hosts, and a standalone program. Draw a subject, and FugueForge composes a fugue for 2–5 voices, plays it with a built-in synthesizer and exports it as MIDI. It works offline. The interface is in English and Russian: use RU / ENG in the top right corner.

![Main window](docs/img/main-en.png)

## Installation

Download an archive from [Releases](https://github.com/Spanky-alt/FugueForge/releases):

| Archive | For | Contents |
|---|---|---|
| `win64` | 64-bit Windows 10 and 11. Right for almost everyone | VST3, standalone |
| `win32` | 32-bit Windows 10, or a 32-bit host | VST3, standalone |
| `macos` | macOS 10.15 or later, Apple Silicon and Intel | VST3, Audio Unit, standalone |

- **Standalone** needs no other program: run `FugueForge.exe` or `FugueForge.app`. Choose the sound card and the MIDI keyboard under Options.
- **VST3 on Windows:** copy the whole `FugueForge.vst3` folder to `C:\Program Files\Common Files\VST3`. Without administrator rights, choose any folder in Live → Settings → Plug-Ins → “VST3 Plug-In Custom Folder”. Then press “Rescan”.
- **macOS:** copy `FugueForge.vst3` to `/Library/Audio/Plug-Ins/VST3` and `FugueForge.component` to `/Library/Audio/Plug-Ins/Components`. The files are not notarized by Apple, so unblock them with the commands in the archive's `README.txt`.

In Live, find FugueForge in the browser (Plug-Ins) and drag it onto a MIDI track. On macOS, press Cmd instead of Ctrl.

There is no VST2 version, because Steinberg no longer licenses that format, and no 32-bit macOS version, because Apple dropped support for it.

## Quick start

**Subject → fugue → MIDI**
1. Draw a subject in the Sequencer or pick one from “Examples”.
2. Check the key in the “Form” section: the answer and the plan depend on it.
3. Press “Generate”. From then on, every change to the subject or the settings updates the fugue at once (the “Auto update” box).
4. “Regenerate” gives the next variant: Seed goes up by 1, and after 100 starts again from 1. Press Ctrl+Z to go back.
5. Start Live's transport or press “▶ Fugue”.
6. “Export MIDI…” saves a file with each voice on its own track. “Drag MIDI” can be dragged straight onto a Live track.

**Inserting an existing melody**
- Drag a `.mid` file into the window. To use a clip from Live, save it first: right-click the clip → “Export MIDI Clip…”.
- Or copy a `.mid` file in Explorer or Finder and press Ctrl+V in the subject grid.
- Or paste notes as text: `C4 D4/8 F#4/4. r/8 Bb3/16`. The number after “/” is the note value (1, 2, 4, 8, 16, 32) and also applies to the notes that follow; a dot makes it half as long again; `r` is a rest. MIDI numbers work too (`60 62 64`). C4 here is MIDI note 60, which Live calls C3.

**Recording a subject from Live**
1. Put a MIDI clip on the FugueForge track.
2. Press “● Record” above the subject grid. The fugue is silent while recording.
3. Launch the clip or play the melody on a keyboard.
4. Recording ends by itself after a bar of silence. To end it earlier, stop Live or press “● Record” again.

The melody replaces the layer that is open, subject or countersubject. Chords keep only their top note, the limit is 16 bars, and notes are aligned to the grid. The key is detected automatically; if the guess is wrong, correct “Key”.

**Crab canon**
1. “Examples” → “Crab canon: ready-made line”, or a line of your own.
2. Tick “Crab canon”. With offset 0 the voices start together and move towards each other.
3. If the line gives no clean canon, you see the best variant with its violations marked. Most random lines need adjusting.

**Isomorphisms**
1. In “Isomorphisms”, choose a voice or a single entry.
2. Turn on R or I, or set a transposition or augmentation. Read the “Formula” line from right to left.
3. The other voices are composed again around the transformed subject; the list below shows any violations.

## Mouse and keys

| Action | How |
|---|---|
| New note | drag over the grid with the pencil |
| Delete a note | double-click or Del |
| Selection frame | right button, or left with the pencil off |
| Add to the selection | Shift + click |
| Zoom | Ctrl + wheel; over the keyboard, vertical |
| Loop | drag along the ruler; click it to turn the loop on or off |
| Start / stop | Space |
| Undo / redo | Ctrl+Z / Ctrl+Y |
| Copy, paste, duplicate, select all | Ctrl+C, V, D, A |
| Move notes | arrows; Shift + ↑↓ for an octave |
| Pencil | B |
| Save the project | Ctrl+S |

Number boxes: drag up or down, with Shift for fine steps. Double-click or Del restores the default. To type a number, click the box, type and press Enter. The line at the bottom explains whatever is under the mouse.

## Using other instruments

- **The reliable way:** export the MIDI or drag it onto tracks with your own instruments.
- **MIDI Out:** turn the button on, choose the FugueForge track and then the plug-in in “MIDI From” on another track, and set Monitor to “In”. Turn FugueForge's own volume down.

## Troubleshooting

- **The plug-in does not appear:** check the folder and rescan. The plug-in and the host must both be 64-bit or both be 32-bit; current versions of Live need `win64`.
- **No sound:** check the volume at the top right, M/S of the voices and “from bar N”. In the standalone program, also check the sound card under Options.
- **Space starts Live instead of the plug-in:** click the plug-in's grid first.
- **The stretto was skipped or moved:** not every subject combines with itself; the list under the fugue gives the reason.

## Building

**Windows:** install Visual Studio 2022 Build Tools (C++) and run `.\build.ps1`; the result goes to `dist`. Add `-Test` to run the tests.

**macOS:** install Xcode, CMake and Ninja, then:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=10.15
cmake --build build && ctest --test-dir build
```

JUCE 8.0.15 and Catch2 3.8.1 are downloaded automatically. The release archives are built and checked by [GitHub Actions](.github/workflows/build.yml).

## Known limits

- The 64-bit Windows version has been checked in Ableton Live. The other builds have passed automatic tests only.
- The time signature is always 4/4.
- Stretto uses two voices and the original subject, without R and I. The crab canon has two voices.
- The names of the parameters in the host change language only after the plug-in is reloaded.

## License

[GNU AGPL version 3](LICENSE), without any warranty. You may use, change and share FugueForge, also for money, as long as you share the source code under the same license. The license does not cover the music you compose with it.

The build downloads [JUCE 8](https://github.com/juce-framework/JUCE) (AGPLv3; its VST3 SDK by Steinberg is under MIT) and [Catch2](https://github.com/catchorg/Catch2) (Boost Software License 1.0, tests only).

VST is a trademark of Steinberg Media Technologies GmbH. Ableton and Live are trademarks of Ableton AG. Audio Unit, macOS and Logic are trademarks of Apple Inc. The project is not affiliated with these companies.
