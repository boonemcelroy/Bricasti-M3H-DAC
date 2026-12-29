# wavRely Esco

![The plugin's window](Docs/window.png)

**Esco 1.3.1** is a mastering plugin inspired by the Bricasti M3H DAC and headphone amplifier. It is a 64-bit VST3 for Windows and Linux, and an Audio Unit and VST3 for macOS that you build yourself.

This is an independent project. It is not made, endorsed or supported by Bricasti Design or Audeze, and it has not been compared with a real M3H.

**[Read the full manual](Docs/MANUAL.md)**

| Download | |
|---|---|
| Windows VST3, 64-bit | [wavRely-Esco-1.3.1-Windows.zip](Builds/wavRely-Esco-1.3.1-Windows.zip) |
| Linux VST3, x86-64 | [wavRely-Esco-1.3.1-Linux.zip](Builds/wavRely-Esco-1.3.1-Linux.zip) |

## Install

**Windows, Pyramix included.** Copy the whole `wavRely Esco.vst3` folder to `C:\Program Files\Common Files\VST3`, then start or rescan your DAW. The plugin is not code-signed, so Windows may warn about it. Insert it on the stereo mix bus, before any final limiter and dither.

**Linux.** Copy the `wavRely Esco.vst3` folder to `~/.vst3`.

**macOS.** Install Xcode and [CMake](https://cmake.org/download), then double-click `build-mac.command` in the source folder. It builds and installs the Audio Unit and VST3.

## Controls

The large knob sets whichever of Level or Body is selected. The lamp beside the key shows which one, and the display shows its value.

| Key | What it does | Default |
|---|---|---|
| **Level** | Knob sets the output trim, ±12 dB. | 0 dB |
| **Body** | Knob raises the converter's own low-order harmonics. 0 % is the published M3 distortion figure. | 35 % |
| **Filter** | Minimum: no ringing before a transient. Linear (lamp on): ringing on both sides. The frequency response is the same. | Minimum |
| **Output** | Headphone: the output stage drives a modelled 300 ohm headphone. Each press moves on: Headphone, LCD-5 (lamp on), Line. LCD-5 is described below. No lamp shows for Line; the display names the output in use. Headphone and Line sound almost the same, as the hardware's figures say they should. | Headphone |
| **Phase** | Inverts polarity before the converter. | Normal |
| **Compare** | Bypass. The dry signal has the same delay, and the two are matched in level (at 1 kHz, or in loudness with LCD-5), so the comparison is fair when Level is at 0. | Off |

Double-click the knob to return the selected control to its default. For the closest approach to the published hardware figures, set Body to 0 % and Output to Headphone or Line.

## The LCD-5 setting

One press of Output from its default connects a first-generation Audeze LCD-5: its load on the output stage and its sound, together.

**The load.** The LCD-5 is published as 14 ohms. Audeze describes its planar drivers as purely resistive, TechPowerUp's measurement of the LCD-5 shows an even impedance across the band, and the related LCD-X measures 19.3 to 20.0 ohms from 40 Hz to 15 kHz. The M3H's headphone amplifier has an output impedance of only 0.32 to 0.65 ohms. Together they lower the level by 0.2 dB and change the frequency response by less than 0.02 dB. The level is made up, so the load on its own is inaudible: the amplifier keeps full control of the driver.

**The sound.** The audible change is the headphone's own response. It is fitted to the average of two independent measurements, relative to flat loudspeakers in a treated room:

| 20 Hz | 100 Hz | 500 Hz | 1 kHz | 1.3 kHz | 2 kHz | 3 kHz | 5 kHz | 7.5 kHz | 10 kHz | 20 kHz |
|---|---|---|---|---|---|---|---|---|---|---|
| +0.2 | +1.9 | +1.0 | +2.1 | +2.8 | -1.0 | +1.2 | -1.5 | -5.3 | -3.7 | -2.3 |

All figures are in dB.

![Measured LCD-5 response and the plugin's](Docs/lcd5-response.png)

The crinacle curve is reconstructed from AutoEq's published correction for it, because the raw data is not in the collection.

The rise near 3 kHz that all headphones have, which stands in for the outer ear, is left out, because your own ears supply it. The result matches the loudness of Line for pink noise, but peaks can be higher, so watch the peak reading.

**Know before use.** The setting colours the audio that you export. If you listen on an LCD-5 at the same time, you hear its response twice.

**Not modelled.** The amplifier's current limit: 845 mW into 25 ohms is about 0.18 A, which the LCD-5 would only ask for above roughly 117 dB SPL. Also unit-to-unit variation, pad wear, fit, stereo presentation on the head and the headphone's own distortion, which Audeze gives only as below 0.1 % at 100 dB. Above about 9 kHz the measuring heads are unreliable, so the model uses a smooth shelf there.

## What comes from the hardware and what does not

**Published or measured by others**

- Converter: two Analog Devices AD1955 chips, each used in mono for one channel, with Bricasti's own oversampling filters running in an Analog Devices SHARC. This is in Bricasti's manual. The full-scale current in the model is the AD1955's.
- Headphone output impedance: below 0.5 ohm in Bricasti's data sheet, 0.315 ohm at 20 Hz to 0.65 ohm at 20 kHz in Hi-Fi News' lab. Line output impedance: 40 ohms.
- THD 0.00025 % at the headphone output, and THD+N below 0.0008 %.
- A-weighted noise: 116.3 dB down at the headphone output, in both the data sheet and the lab. For the line output, Bricasti gives more than 120 dB and the lab measured 114.5 dB. The model uses the lab's figure.
- Filter at 44.1 kHz: pass band to 20 kHz, stop band from 22.05 kHz, 110 dB, in minimum and linear phase. This is Filter 0 in the manual.
- Roll-off at higher rates from the lab: -3 dB at 36 kHz in a 96 kHz session and at 60 kHz in a 192 kHz session. -0.14 dB at 20 kHz.
- Clock jitter of 8 ps and 6 ps, as published. The lab's J-Test reading is much larger, 1.9 ns, from sidebands within 45 Hz of the tone. It is not modelled, because the level of each sideband is not given.

**From Bricasti's M1, assumed for the M3**

- AD843 op-amps for the current-to-voltage stage (34 MHz, 250 V/us). The M3's manual says only that its op-amps are fast and have a high slew rate.
- The filter's band edges at 48 kHz.

**Inferred**

- The remaining resistor and capacitor values. No schematic is public. They are chosen so that the whole matches the measured response.
- The split between second, third and fifth harmonic. It leans on the second, as Stereophile measured on the M21.
- The LCD-5's load as a pure resistance, and its response above 9 kHz.
- The filter at DXD, where no figure is available.

**My own voicing**

- The Body control above 0 %, including its lean towards bass and away from treble. The hardware has no such control.
- The choice of headphone load, a generic 300 ohm open dynamic model.
- The default settings.

**Deliberately different from the hardware**

- The input is never rounded to 24 bits, and it does not clip at 0 dBFS.
- After two seconds of exact digital silence the output mutes, so digital black stays black.
- No native DSD path: the plugin receives PCM. In a DSD project it works on the DXD mix.

## Measurements

Made with `Tests/measure.py`. Several of these were tuned to match the published figures, so they confirm the tuning rather than predict the hardware.

| | Published | Esco |
|---|---|---|
| THD, 1 kHz, 0 dBFS, Headphone, Body 0 % | 0.00025 % (-112 dB) | -112.4 dB |
| THD+N, the same | below 0.0008 % (-101.9 dB) | -110.1 dB |
| Noise, A-weighted, Line | -114.5 dB (lab) | -114.5 dB |
| Noise, A-weighted, Headphone | -116.3 dB | -116.3 dB |
| Level at 20 kHz, 48 kHz session | -0.15 dB (lab) | -0.14 dB |
| Level at 36 and 40 kHz, 96 kHz session | -3 and -16 dB (lab) | -2.9 and -16.0 dB |
| Level at 60 and 80 kHz, 192 kHz session | -3 and -24 dB (lab) | -3.0 and -24.6 dB |

| Body | 2nd harmonic, 1 kHz at 0 dBFS | 3rd harmonic |
|---|---|---|
| 0 % | -114 dB | -118 dB |
| 35 % | -67 dB | -74 dB |
| 60 % | -55 dB | -64 dB |
| 100 % | -41 dB | -51 dB |

At -12 dBFS the harmonics are about 12 and 20 dB lower again. The strongest alias at Body 100 % is below -145 dB. A tone at -180 dBFS passes with its level intact.

Latency is 267 samples at 44.1 kHz, 234 at 48 kHz, 210 at 96 kHz, 198 at 192 kHz and 255 at DXD, and it is reported to the host. One stereo instance uses about 20 to 30 % of one core on the machine used for testing.

## Signal path

1. **Reconstruction filter**, minimum or linear phase.
2. **Clock** jitter.
3. **Converter** harmonics and noise.
4. **Output circuit**, solved part by part at 16 times the base sample rate (705.6 or 768 kHz, DXD included): current-to-voltage stage, second-order filter, driver, output resistance, cable and load. One leg of the balanced output is solved and the other is taken as its mirror image. With LCD-5 selected, the headphone's response follows, as seven minimum-phase filters listed in [Headphone.h](Source/Headphone.h).
5. **Return to the session's rate.** All processing is 64-bit floating point.

The parts list is at the top of [Circuit.h](Source/Circuit.h), with the origin of every value.

## Testing status

- The Windows VST3 was loaded in a small test host under Wine, and the Linux VST3 in the same host and in pluginval at its strictest level. The host test runs at 44.1 to 384 kHz.
- It has **not** been run in Pyramix or any other commercial DAW, or on a real Windows machine.
- The macOS version compiles on GitHub's Mac runner. The build is configured for both Apple silicon and Intel, which has not been confirmed on the result. It has not been loaded in a DAW.
- The Windows plugin was cross-compiled with JUCE 7.0.12. The Linux plugin, and any build with the default settings, uses JUCE 8.0.4.

## Build from source

You need CMake 3.22 or later and a C++17 compiler. CMake downloads JUCE itself.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Esco_All --parallel
```

The plugins are written to `build/Esco_artefacts/Release`. On GitHub, `.github/workflows/build.yml` builds all three systems after every push.

To repeat the measurements: `cmake --build build --config Release --target render`, then `python3 Tests/measure.py build/render` (needs numpy). To render the panel again, see the top of [panel.py](Panel/panel.py).

## Sources

- Bricasti's [M3H data sheet](https://www.bricasti.com/images/product_downloads/M3H_Data_Sheet.pdf) and [M3 manual](https://www.bricasti.com/images/product_downloads/M3_Manual_8_22.pdf)
- [Hi-Fi News' lab report on the M3](https://hifinews.com/content/bricasti-m3-network-attached-dac-lab-report)
- [audioXpress on the inside of the M1](https://www.bricasti.com/en/consumer/reviews/Bricasti_audioXpress.pdf) and the [AD843 datasheet](https://www.analog.com/en/products/ad843.html)
- [Bricasti's M3H page](https://www.consumer.bricasti.com/consumer/m3h-stereo-da) and [Moon Audio's copy of the specification](https://www.moon-audio.com/bricasti-design-m3-dac.html)
- [Stereophile's measurements of the M21](https://www.stereophile.com/content/bricasti-design-m21-da-processor-measurements) and [M1](https://www.stereophile.com/content/bricasti-design-m1-da-converter-measurements)
- [Hificlube's M3 review](https://hificlube.net/artigos/reviews-testes/bricasti-design-m3-de-ilustre-desconhecido-a-referencia-dsd/), on the two filters
- [AD1955 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/AD1955.pdf)
- LCD-5: [Audeze's specification](https://www.audeze.com/products/lcd-5) and its pages on [planar drivers](https://www.audeze.com/blogs/technology-and-innovation/planar-magnetic-technology) and [diaphragms](https://www.audeze.com/blogs/technology-and-innovation/diaphragms-nano-scale-uniforce-ultra-thin), [TechPowerUp's measurements](https://techpowerup.com/review/audeze-lcd-5-planar-magnetic-headphones/5.html)
- LCD-5 frequency response: measurements by oratory1990 and crinacle, from the [AutoEq](https://github.com/jaakkopasanen/AutoEq) collection, with its Harman over-ear 2018 curves
- Audeze impedance: LCD-X by [Reference Audio Analyzer](https://reference-audio-analyzer.pro/en/report/hp/audeze-lcd-x.php) and [Stereophile](https://www.stereophile.com/content/audeze-lcd-x-headphones-measurements), and [DIY-Audio-Heaven on the LCD-2 Classic](https://diyaudioheaven.wordpress.com/measurements/audeze/lcd-2-classic/), which sounded the same from 0.2 and 120 ohm sources
- Listening reports used for the voicing: [Stereo Times](https://stereotimes.com/post/bricasti-design-m3-dac-by-terry-london/), [Moon Audio](https://www.moon-audio.com/blogs/expert-advice/bricasti-design-m3h-dac-amp-review), [What Hi-Fi](https://www.whathifi.com/reviews/bricasti-design-m3)

## Licences

- **This project's own code and artwork:** no licence has been chosen yet.
- **JUCE:** version 8 is available under the AGPLv3 or a commercial JUCE licence. Version 7 has [its own terms](https://github.com/juce-framework/JUCE/blob/7.0.12/LICENSE.md). The Linux build here uses version 8 and the Windows build version 7.0.12. Check the terms before distributing or selling builds.
- **Steinberg VST3 SDK:** GPLv3, or a licence agreement signed with Steinberg.
- **Instrument Sans and Jura typefaces:** SIL Open Font Licence, in [Panel/fonts](Panel/fonts).

## Changes

- **1.3.1:** the Windows file properties show the right version. The developer name is wavRely, as before, and the host test now checks it. The sound is unchanged.
- **1.3.0:** Output gains an LCD-5 setting, load and sound together. It is a separate automation parameter, so sessions and automation made with earlier versions keep their meaning. 
  - The headphone output impedance is corrected from 40 ohms to about 0.5 ohm. The 40 ohms belongs to the line outputs. **The Headphone setting loses the 0.5 dB of warmth at 100 Hz that this mistake caused, so existing sessions that use it change slightly.**
  - Distortion at Body 0 %, line noise, the op-amps, and the filters at 48 kHz, 2x and 4x rates now follow Bricasti's documents and lab measurements. The harmonics at the default Body setting are unchanged.
  - Latency is shorter and depends on the sample rate.
- **1.2.7:** solid, sharp green a little under full brightness. The smoke and blur are gone.
- **1.2.6:** the green is another 20 % brighter.
- **1.2.5:** the green is 15 % brighter.
- **1.2.4:** the display is a faded green sunk behind dark, uneven smoked glass.
- **1.2.3:** thinner lettering and meter lines, a dimmer green and much less glow.
- **1.2.2:** everything on the display is one green. A peak over 0 dBFS shows as a solid green block.
- **1.2.1:** the display and lamps are now a brightly lit green and white.
- **1.2.0:** renamed from Tamarack to Esco. Same plugin inside, so sessions made with Tamarack should open with Esco. Delete the old `wavRely Tamarack.vst3` folder; keep only one of the two installed.
- **1.1.0:** new interface: a black metal unit with one knob and a large display. The sound and saved settings are unchanged.
- **1.0.0:** first version.
