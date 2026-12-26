<p align="center"><img src=".github/unit/banner.png" alt="Transistor Labs" width="100%"></p>

Two Oberheim synths with every sound setting on screen, and a Roland drum machine with extras, as plugins
for Mac and Windows.

| | What it is | Version | Get it |
|---|---|---|---|
| **[UNIT 1000](#unit-1000)** | The Oberheim Matrix-1000 with a full editor | 1.1.5 | [Mac](https://github.com/Spunkmeyer77/lemus/releases/download/unit1000-v1.1.5/UNIT-1000-1.1.5-macOS.pkg) · [Windows](https://github.com/Spunkmeyer77/lemus/releases/download/unit1000-v1.1.5/UNIT-1000-1.1.5-Windows-Setup.exe) |
| **[UNIT XP](#unit-xp)** | The Oberheim Xpander with a full editor | 0.1.2 beta | [Mac](https://github.com/Spunkmeyer77/lemus/releases/download/unitxp-v0.1.2-beta/UNIT-XP-0.1.2-macOS.pkg) · [Windows](https://github.com/Spunkmeyer77/lemus/releases/download/unitxp-v0.1.2-beta/UNIT-XP-0.1.2-Windows-Setup.exe) |
| **[TR-6oh6](#tr-6oh6)** | The Roland TR-606 with an output, a mute, a solo and a flam for every drum | 0.1.2 beta | [Mac](https://github.com/Spunkmeyer77/lemus/releases/download/tr6oh6-v0.1.2/TR-6oh6-0.1.2-macOS.pkg) · [Windows](https://github.com/Spunkmeyer77/lemus/releases/download/tr6oh6-v0.1.2/TR-6oh6-0.1.2-Windows-Setup.exe) |

All three run the machine's own original software on the [Lemus](https://lemusdev.org) emulation. **You need
your own ROM files** (TR-6oh6 plays from MIDI without one): see [The ROM files](#the-rom-files) before you download.

## UNIT 1000

![The UNIT 1000 editor](.github/unit/unit-1000.png)

The Matrix-1000 is a rack synth with 1000 patches and no way to edit them from its front panel.
UNIT 1000 adds the missing editor.

- Every sound setting as a knob or a menu, and all of them can be automated from your DAW
- The ten-bus modulation matrix
- A preset library with long names, categories, favourites and search
- Loads and saves Matrix-1000 and Matrix-6 SysEx patches
- A randomizer with undo

**Download UNIT 1000 1.1.5**

| | Installer | Plugin only |
|---|---|---|
| **Mac** | [UNIT-1000-1.1.5-macOS.pkg](https://github.com/Spunkmeyer77/lemus/releases/download/unit1000-v1.1.5/UNIT-1000-1.1.5-macOS.pkg) | [Audio Unit](https://github.com/Spunkmeyer77/lemus/releases/download/unit1000-v1.1.5/UNIT-1000-1.1.5-macOS-AU.zip) · [VST3](https://github.com/Spunkmeyer77/lemus/releases/download/unit1000-v1.1.5/UNIT-1000-1.1.5-macOS-VST3.zip) |
| **Windows** | [UNIT-1000-1.1.5-Windows-Setup.exe](https://github.com/Spunkmeyer77/lemus/releases/download/unit1000-v1.1.5/UNIT-1000-1.1.5-Windows-Setup.exe) | [VST3](https://github.com/Spunkmeyer77/lemus/releases/download/unit1000-v1.1.5/UNIT-1000-1.1.5-Windows-VST3.zip) |

[User manual (PDF)](https://github.com/Spunkmeyer77/lemus/releases/download/unit1000-v1.1.5/UNIT.1000.1.1.0.Manual.pdf) ·
[Update history (PDF)](https://github.com/Spunkmeyer77/lemus/releases/download/unit1000-v1.1.5/UNIT.1000.1.1.5.Update.History.pdf) ·
[Source code](https://github.com/Spunkmeyer77/lemus/tree/matrix1000-editor)

## UNIT XP

![UNIT XP: the Xpander above, the editor below](.github/unit/unit-xp.png)

The Xpander is a six-voice analog synth from 1984, known for its 15 filter modes and its deep
modulation. UNIT XP puts all of it on pages you can read at a glance.

- All 187 settings of a patch, plus the pan of each voice, and all of them can be automated from your DAW
- MIDI learn: right-click any knob, then move one on your controller
- The 20-row modulation matrix
- A preset library with favourites, and a randomizer with undo
- Hide the synth or the editor when you want a smaller window

This one is a beta, so save your work often and please report anything odd.

**Download UNIT XP 0.1.2 beta**

| | Installer | Plugin only |
|---|---|---|
| **Mac** | [UNIT-XP-0.1.2-macOS.pkg](https://github.com/Spunkmeyer77/lemus/releases/download/unitxp-v0.1.2-beta/UNIT-XP-0.1.2-macOS.pkg) | [Audio Unit](https://github.com/Spunkmeyer77/lemus/releases/download/unitxp-v0.1.2-beta/UNIT-XP-0.1.2-macOS-AU.zip) · [VST3](https://github.com/Spunkmeyer77/lemus/releases/download/unitxp-v0.1.2-beta/UNIT-XP-0.1.2-macOS-VST3.zip) |
| **Windows** | [UNIT-XP-0.1.2-Windows-Setup.exe](https://github.com/Spunkmeyer77/lemus/releases/download/unitxp-v0.1.2-beta/UNIT-XP-0.1.2-Windows-Setup.exe) | [VST3](https://github.com/Spunkmeyer77/lemus/releases/download/unitxp-v0.1.2-beta/UNIT-XP-0.1.2-Windows-VST3.zip) |

[User manual (PDF)](https://github.com/Spunkmeyer77/lemus/releases/download/unitxp-v0.1.2-beta/UNIT.XP.0.1.2.beta.Manual.pdf) ·
[Update history (PDF)](https://github.com/Spunkmeyer77/lemus/releases/download/unitxp-v0.1.2-beta/UNIT.XP.0.1.2.beta.Update.History.pdf) ·
[Source code](https://github.com/Spunkmeyer77/lemus/tree/xpander-editor)

## TR-6oh6

![TR-6oh6: the drum machine above, the new controls below](.github/unit/tr-6oh6.png)

The TR-606 Drumatix with its original sequencer, and what the real one never had.

- **Outputs:** send any drum to its own track in your DAW, at the same level as in the mix
- **Mute and solo** for every drum, on its keys or by shift- or Cmd-clicking its label (Ctrl on Windows)
- **Flam** for every drum, on accented steps or on every hit, with an adjustable time
- **Draw steps** by dragging the mouse along the step keys
- **MIDI PRINT:** drag the pattern, or a chain of them, into your DAW as a MIDI clip
- **ECO mode:** about 42 % less CPU work than ro-drums-606 on a busy pattern. HD runs at the full rate
- Free, and installs beside ro-drums-606

This one is a beta. Without the ROM it plays from MIDI, with no sequencer.

**Download TR-6oh6 0.1.2 beta**

| | Installer | Plugin only |
|---|---|---|
| **Mac** | [TR-6oh6-0.1.2-macOS.pkg](https://github.com/Spunkmeyer77/lemus/releases/download/tr6oh6-v0.1.2/TR-6oh6-0.1.2-macOS.pkg) | [Audio Unit](https://github.com/Spunkmeyer77/lemus/releases/download/tr6oh6-v0.1.2/TR-6oh6-0.1.2-macOS-AU.zip) · [VST3](https://github.com/Spunkmeyer77/lemus/releases/download/tr6oh6-v0.1.2/TR-6oh6-0.1.2-macOS-VST3.zip) |
| **Windows** | [TR-6oh6-0.1.2-Windows-Setup.exe](https://github.com/Spunkmeyer77/lemus/releases/download/tr6oh6-v0.1.2/TR-6oh6-0.1.2-Windows-Setup.exe) | [VST3](https://github.com/Spunkmeyer77/lemus/releases/download/tr6oh6-v0.1.2/TR-6oh6-0.1.2-Windows-VST3.zip) |

[Update history (PDF)](https://github.com/Spunkmeyer77/lemus/releases/download/tr6oh6-v0.1.2/TR-6oh6.0.1.2.Update.History.pdf) ·
[Source code](https://github.com/Spunkmeyer77/lemus/tree/tr6oh6)

## The ROM files

The plugins run the software stored in the real machines' memory chips (ROMs). Without it the two synths
make no sound, and TR-6oh6 has no sequencer. The files are found by their content, so their names don't matter.

| | Required | Optional |
|---|---|---|
| **UNIT 1000** | Operating system 1.11 (32 KB) and the patch ROM (64 KB) | Factory patches 000-199 (SysEx) |
| **UNIT XP** | Main software 1.2 (four ROMs, 8 KB each) and voice software 1.4 (two ROMs, 8 KB each) | The 100 factory patches (SysEx) |
| **TR-6oh6** | None: the drums play from MIDI | The sequencer's program, `d650c-128.ic4` (2 KB), the same file as for ro-drums-606. Panel logos: `TR-6oh6-maker`, `-name`, `-model`, `-tagline` (.svg or .png) |

Put them in this folder, then reload the plugin:

- **Mac:** `~/Library/Application Support/Lemus/ROMs`
- **Windows:** `%APPDATA%\Lemus\ROMs`

> **We do not support ROM sharing.** The ROMs are copyrighted by their owners. They are not included
> here, and Transistor Labs will not provide them or say where to find them. Use only files you have
> the right to use, such as those read from a synth you own.

## Installing

| | What you need |
|---|---|
| **Mac** | macOS 12 Monterey or later, Apple Silicon or Intel |
| **Windows** | Windows 10 or 11, 64-bit |
| **DAW** | Any that loads AU or VST3 instruments, such as Ableton Live |

**Mac:** Apple hasn't notarised the installers, so macOS warns you the first time. Right-click the
`.pkg` and choose **Open**. If it still refuses, open the Security & Privacy settings (Privacy &
Security from macOS 13) and click **Open Anyway**.

**Windows:** if SmartScreen appears, click **More info**, then **Run anyway**.

Then rescan plugins in your DAW. They are listed under **Transistor Labs**.

## Credits and licence

The sound comes from [Lemus](https://github.com/lemus-dev/lemus), the open source emulator of studio
gear this repository is a fork of. UNIT 1000 is built on its ob-poly-1000, UNIT XP on its
ob-poly-xp and TR-6oh6 on its ro-drums-606. Lemus's own page is kept in [README-LEMUS.md](README-LEMUS.md).

Transistor Labs made the editors and the additions. They are not official Lemus releases, so please send problems with
UNIT 1000, UNIT XP or TR-6oh6 to us, not to Lemus.

Everything here is open source under the [AGPL-3.0](LICENSE). Oberheim, Matrix-1000, Xpander, Roland, TR-606 and
Drumatix are
trademarks of their owners. Transistor Labs is not affiliated with or endorsed by them.

**Transistor Labs** · [Store](https://ticcoross.gumroad.com/) · [ticcoross@gmail.com](mailto:ticcoross@gmail.com)
