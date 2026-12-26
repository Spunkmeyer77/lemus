# TR-6oh6: what this fork adds to ro-drums-606

TR-6oh6 is Transistor Labs' fork of Lemus's ro-drums-606 0.1.4, free and under the same AGPLv3. It has its
own name, company and codes (`machine.cmake`), so it installs beside Lemus's. It uses the same ROM from the
same folder. Its panel artwork can be its own: `TR-6oh6-maker`, `-name`, `-model` and `-tagline` (`.svg` or
`.png`, anywhere in the ROM folder). A place without one takes ro-drums-606's file.

## The strip under the panel (`plugin/MixStrip.*`)

- **MUTE, SOLO**: act on the hits (the instrument lines, while the trigger is up), so what rings rings
  out, the sequencer plays on, and a muted drum costs no CPU. A muted drum stays silent when soloed.
- **FLAM**: off, on accented hits (AC), on every hit (ALL). The drum is triggered again FLAM TIME
  (8-50 ms) after its hit, with the same accent; the first hit stays on the step, as on the TR-909. MIDI
  notes two octaves over a drum's (60, 62, 67, 74, 73, 70, 66) play it with a flam whatever FLAM says.
- **OUT**: the drum leaves the mix for an output of its own, once the host has that output on; until
  then it stays in the mix, and the key is outlined. Each output has a mixer and output stage of its
  own (`core/netlists/mix.cir` again), so a drum is as loud there as in the mix, VOLUME included.
  - The toms share a circuit: HT is its resonator through a second output network, LT the rest; their
    common noise goes with whichever was hit. HT into LT's output: -31 dB, the most of any pair.
  - The hats share one jack: it goes to the hat hit last (a closed hat cuts the open one anyway).
  - The outputs and the mix add up to the plain mix within -96 dBFS.
- **QUALITY**: ECO (the default) or HD, below. Saved with the session, not automated.

`tr606plugintest` checks all of it (without the ROM: from MIDI).

## The selectors

TRACK/INSTRUMENT and MODE take a click on a printed label, its number or its dot, and nothing else: no
wheel, no dragging, no stepping from the knob (SERVICE, which has no labels, keeps its clicks and drags). On an instrument's label
shift-click mutes the drum and command-click (ctrl on Windows) solos it; a frame round the label shows it.

## Drawing steps

In PATTERN WRITE with the pattern running, press a step key and drag along the row: each step crossed
takes what the first one did (on, or off when it was lit) for the selected drum. The firmware reads its
keys about once a step, too seldom for a drag, so the drawn steps go straight into the pattern RAM
(`Machine::setStep`), where the firmware finds them for the LEDs and the drums. Every other key goes
through the firmware as before.

## MIDI PRINT

Drag the button onto a MIDI track: the selected pattern, or chain, as a .mid file (`midiPrint`), one
pass, 480 PPQ, at its scale. It prints what sounds: muted drums (or those outside a solo) are left out, and a flammed
hit is the flam note, two octaves up. Accented steps have velocity 112, the others 80. The selection is read from the step LEDs
(`selectedPattern`): over the last second a steady one is lit all the time, a flashing one half of it, the running light a
sixteenth.

## HELP

The little windows under the mouse, off until HELP is clicked; the choice is kept for every instance
(`Transistor Labs/TR-6oh6.settings`). A knob being turned shows its value either way.

## Memory

A new instance's 32 patterns and 8 tracks are empty, each pattern at scale 1 with 16 steps
(`Machine::writeEmptyPatterns`). Sessions keep the patterns they were saved with.

## CPU

`busy`, instructions for a second of audio at 48 kHz (callgrind, x86-64): Lemus 0.1.4 9026 M, HD
8384 M, ECO 5252 M (42 % fewer).

- **The solver** (`core/circuit.cpp`), both qualities. A step from a fresh factorisation leaves an error
  of second order in it, so once that is inside the tolerance the currents follow from the devices'
  slopes without evaluating every device again (`kTangent`); an op-amp's input stage has a wider
  linear window, its feedback dividing the error (`kSlewTolerance`). Against Lemus's renders: about
  -100 dB of the sound; single samples at a chord's edge up to -53 dBFS.
- **ECO** (`VoiceBoard::setEco`): the metal source, cymbal, hats, snare and mixer at the board's own
  rate rather than twice it. That took 1.3-1.8 dB off the metal voices above 14 kHz; a shelf
  on the cymbal's and the hats' mixer inputs (11 kHz, +1.9 dB) puts it back: against HD every band from
  1 to 20 kHz within 0.65 dB, each drum's level within 0.25 dB. Hosts at 176.4 kHz and up: the same as HD.

## Building

`.github/workflows/tr6oh6.yml`, started by hand; with a tag (`tr6oh6-vX.Y.Z`) it publishes the release.
