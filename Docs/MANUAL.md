# wavRely Esco: user manual

For version 1.3.1

![The Esco faceplate](window.png)

1. [What Esco does](#1-what-esco-does)
2. [System requirements](#2-system-requirements)
3. [Installing](#3-installing)
4. [Placing it in a session](#4-placing-it-in-a-session)
5. [The faceplate](#5-the-faceplate)
6. [Controls](#6-controls)
7. [The LCD-5 setting](#7-the-lcd-5-setting)
8. [Working with Esco](#8-working-with-esco)
9. [Automation and saved sessions](#9-automation-and-saved-sessions)
10. [Latency, sample rates and level](#10-latency-sample-rates-and-level)
11. [Troubleshooting](#11-troubleshooting)
12. [Specifications](#12-specifications)
13. [Known limits](#13-known-limits)

## 1. What Esco does

Esco is a stereo mastering plugin that passes your mix through a model of a high-end DAC and headphone amplifier, inspired by the Bricasti M3H: its digital filter, clock, converter, analogue output stage and the load plugged into it. Two features go beyond the hardware: **Body**, which adds low-order harmonics, and the **LCD-5** setting, which adds the sound of a first-generation Audeze LCD-5.

The hardware is very clean, so with Body at 0 % the effect is very small. That is intended.

This is an independent project. It is not made, endorsed or supported by Bricasti Design or Audeze, and it has not been compared with a real M3H.

## 2. System requirements

| System | Format | How you get it |
|---|---|---|
| Windows, 64-bit | VST3 | [Ready-made build](../Builds/wavRely-Esco-1.3.1-Windows.zip) |
| Linux, x86-64 | VST3 | [Ready-made build](../Builds/wavRely-Esco-1.3.1-Linux.zip) |
| macOS 10.13 or later | VST3 and Audio Unit | Build it with one double-click, see below |

You need a DAW that loads 64-bit VST3 or Audio Unit plugins. Mono and stereo channels are supported.

## 3. Installing

**Windows, Pyramix included**

1. Close your DAW and unzip the Windows build.
2. Copy the whole `wavRely Esco.vst3` folder to `C:\Program Files\Common Files\VST3`. Replace any older copy.
3. If you still have `wavRely Tamarack.vst3`, the plugin's first name, delete it. Only one of the two can be installed at a time.
4. Start the DAW and rescan plugins. The plugin is listed as **wavRely Esco**, developer **wavRely**.

The plugin is not code-signed, so Windows may show a warning.

**Linux**

Copy the `wavRely Esco.vst3` folder to `~/.vst3` and rescan.

**macOS**

Install Xcode and [CMake](https://cmake.org/download), download this repository, then double-click `build-mac.command`. It builds and installs both formats for your user account. The code compiles on GitHub's Mac runner, but the result has not been tried in a DAW.

**Removing it**

Delete the `wavRely Esco.vst3` folder, and on macOS also `~/Library/Audio/Plug-Ins/Components/wavRely Esco.component`. Nothing else is installed.

## 4. Placing it in a session

Insert Esco on the stereo mix bus or mastering chain, after equalisation and compression and **before** the final limiter and dither. Body and the LCD-5 setting can raise peaks, so the limiter needs to come afterwards.

Esco never rounds or dithers. Choose the bit depth of the final file in your DAW.

## 5. The faceplate

**The display**

- **Large figure:** the value of the control the knob is set to, Level in dB or Body in per cent.
- **Top right:** the name of that control, the held peak level of the output, and the value of the other control. When a peak passes 0 dBFS, the reading becomes a solid green block.
- **Two lines:** left and right output peak meters, from -60 to 0 dBFS. The small mark holds the latest peak.
- **Bottom left:** the filter, the output and, if switched on, INVERTED. It reads BYPASSED while Compare is on.
- **Bottom right:** the session's sample rate.

**The knob** sets either Level or Body. Drag up or right to increase, down or left to decrease. Double-click to return to the default.

**The six keys** are Level, Body, Filter, Output, Phase and Compare. Each has a lamp beside its name.

**Window size:** drag the lower right corner, from 700 to 2800 pixels wide. The space bar stays with your DAW's transport.

## 6. Controls

**LEVEL.** Assigns the knob to the output trim, from -12 to +12 dB in steps of 0.1 dB. Default 0 dB. The trim comes after everything else, so it does not change the amount of colour.

**BODY.** Assigns the knob to the harmonics, from 0 to 100 %. Default 35 %. The harmonics lean towards the bass and away from the treble, and they fall with the signal's level, so quiet passages stay clean.

| Body | 2nd harmonic, 1 kHz at 0 dBFS | 3rd harmonic | Character |
|---|---|---|---|
| 0 % | -114 dB | -118 dB | The published hardware distortion |
| 35 % | -67 dB | -74 dB | Subtle density |
| 60 % | -55 dB | -64 dB | Clear warmth |
| 100 % | -41 dB | -51 dB | Obvious colour |

**FILTER.** Selects the converter's reconstruction filter. The frequency response is the same in both.

- *Minimum phase* (lamp off, default): almost no ringing before a transient.
- *Linear phase* (lamp on): equal ringing before and after, and no phase shift.

**OUTPUT.** Selects what is plugged in. Each press moves to the next:

- *Headphone* (lamp off, default): the headphone amplifier driving a 300 ohm headphone's load.
- *LCD-5* (lamp on): the headphone amplifier driving a first-generation LCD-5, load and sound together. See the next chapter.
- *Line* (lamp off): the 40 ohm line output driving a 10 kilohm input.

Headphone and Line sound almost the same, because the headphone amplifier's output impedance is below 1 ohm. The display always names the output in use.

**PHASE.** Inverts absolute polarity. Lamp on means inverted.

**COMPARE.** Bypass, with the lamp on. The dry signal has the same delay and is bit-exact, and the switch is free of clicks.

## 7. The LCD-5 setting

Press OUTPUT once from its default. The lamp lights and the display reads LCD-5.

![The LCD-5 response](lcd5-response.png)

**The load.** The LCD-5 is a 14 ohm, almost purely resistive load. The amplifier's output impedance is 0.32 to 0.65 ohms. The load costs 0.2 dB, which Esco makes up, and changes the frequency response by less than 0.02 dB. On its own you would not hear it.

**The sound.** What you hear is the headphone's own response, fitted to two independent measurements and stated relative to flat loudspeakers in a treated room:

- about 2 dB fuller from 80 to 300 Hz
- nearly 3 dB forward at 1.3 kHz, with a dip at 2.2 kHz
- about 5 dB softer around 7.5 kHz

It is matched to Line in loudness for pink noise. Real music can differ a little.

**Before you export.** The setting colours the file. Use it as a colour on purpose, or switch it off before you render. If you listen on an LCD-5 with it on, you hear the headphone's response twice.

## 8. Working with Esco

**A first setting.** Leave everything at its default and play the loudest part of the song. Raise Body until you notice it, then turn it back a little. Use Compare with Level at 0 to judge.

**Closest to the hardware figures.** Body 0 %, Output on Headphone or Line, Level 0 dB.

**Density without extra weight.** Body 20 to 40 %, Output on Line.

**A check of translation.** Listen on loudspeakers and switch OUTPUT to LCD-5 for an impression of how the balance shifts on that headphone. Switch back before rendering.

**Peaks.** Watch the PEAK reading. Esco does not clip at 0 dBFS inside, so lower Level if the next plugin or the file format needs headroom.

These are starting points of this project's own, not settings from the hardware's maker.

## 9. Automation and saved sessions

| Parameter | Range | Default |
|---|---|---|
| Filter | Minimum phase, Linear phase | Minimum phase |
| Output | Headphone, Line | Headphone |
| LCD-5 | Off, On | Off |
| Phase invert | Off, On | Off |
| Body | 0 to 100 % | 35 % |
| Level | -12 to +12 dB | 0 dB |
| Bypass | Off, On | Off |

LCD-5 is a separate parameter, and while it is on it takes the place of Output. Every control glides or crossfades, so all of them can be automated during playback. A change of output takes about 70 ms.

Sessions made with earlier versions, including Tamarack, should open with their settings. From version 1.3.0 the Headphone setting has 0.5 dB less at 100 Hz than before, because the headphone impedance was corrected.

## 10. Latency, sample rates and level

Esco reports its latency to the host, which should compensate for it.

| Session rate | Latency in samples |
|---|---|
| 44.1 kHz | 267 |
| 48 kHz | 234 |
| 88.2 and 96 kHz | 210 |
| 176.4 and 192 kHz | 198 |
| 352.8 and 384 kHz | 255 |

- Gain is unity at 1 kHz with Level at 0, except with the LCD-5, which is matched in loudness instead.
- As in the hardware, the filter rolls off early at high rates: -3 dB at 36 kHz in a 96 kHz session and at 60 kHz in a 192 kHz session. At DXD it stays open much further, because no figure for the hardware is available there.
- Esco processes PCM. In a DSD project it works on the DXD mix.
- After two seconds of exact digital silence the output mutes, so digital black stays black.

## 11. Troubleshooting

**The plugin does not appear.** Check that the whole `wavRely Esco.vst3` folder was copied, not only the file inside it, and that the DAW is 64-bit. Then rescan.

**The DAW shows an old name or version.** Rescan plugins or clear the DAW's plugin cache, and remove any `wavRely Tamarack.vst3`.

**I hear no difference.** Check that Compare is off. At Body 0 % on Headphone or Line the effect is meant to be nearly inaudible.

**The sound is dull or the midrange is forward.** Look for LCD-5 on the display.

**High processor load.** One instance needs about 20 to 30 % of one core on the machine used for testing. Use one instance on the mix bus, not one on each track.

**There is faint noise.** The model includes the hardware's own noise, around -115 dB A-weighted. It stops after two seconds of digital silence.

## 12. Specifications

| | |
|---|---|
| Processing | 64-bit floating point; output circuit solved at 705.6 or 768 kHz |
| THD, 1 kHz, 0 dBFS, Headphone, Body 0 % | -112.4 dB |
| Noise, A-weighted | -114.5 dB on Line, -116.3 dB on Headphone and LCD-5 |
| Response, Line, 20 Hz to 20 kHz, 48 kHz session | +0, -0.14 dB |
| Strongest alias, Body 100 % | below -145 dB |
| Developer name | wavRely |

Where each figure comes from, and which are assumptions, is listed in the [README](../README.md).

## 13. Known limits

- Tested in a small test host at 44.1 to 384 kHz, on Linux and under Wine. **Not yet tested** in Pyramix or any other commercial DAW, on a real Windows computer or in use on a Mac.
- The op-amp type is taken from Bricasti's M1, and most resistor and capacitor values are chosen to match measurements, because no schematic is public.
- LCD-5 measurements are unreliable above about 9 kHz, so the model uses a smooth shelf there.
