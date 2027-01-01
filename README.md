<div align="center">

<img src="docs/images/logo.svg" alt="fpvOS for tinkerglass" width="460">

### fpvOS air units on the DJI Goggles 3 and Goggles N3, with nothing plugged in

The goggles' own radio receives the video. No receiver module, no PC, nothing to solder.

[![CI](https://img.shields.io/github/actions/workflow/status/bkleiner/tinkerglass-mod-fpvos/ci.yml?branch=main&label=CI)](https://github.com/bkleiner/tinkerglass-mod-fpvos/actions/workflows/ci.yml)
[![License: AGPL-3.0-or-later](https://img.shields.io/badge/license-AGPL--3.0--or--later-informational)](LICENSE)

[What works](#what-works) · [Install](#install) · [Fly](#fly) · [Options](#options) · [Known problems](#known-problems) · [Develop](#developing-locally)

</div>

---

A [tinkerglass](https://github.com/tinkerglass-org/tinkerglass) mod that receives
[fpvOS](https://github.com/gehee/fpvOS) / [Open8030](https://github.com/gehee/Open8030) digital FPV links.
**FPVOS** becomes one more aircraft in the goggles' Select Aircraft menu.

> [!WARNING]
> **Early alpha.** It has flown a few short flights, with one kind of air unit. The picture can break up or freeze.
> Fly only where losing it does no harm, and never beyond line of sight.
>
> **The goggles transmit on 5.8 GHz during a session**, as the air unit needs their replies. Have an antenna on every port before
> you power them, and keep to the rules for radio where you are.

## What works

- **Goggles:** DJI Goggles 3 (`zv902`), firmware `01.00.1600`. DJI Goggles N3 (`zv300`), firmware `01.00.0900`: experimental, see [below](#goggles-n3)
- **Air unit:** BETAFPV P1 with fpvOS. Others, such as the Caddx Ascent, are untested
- **Video:** Flown at up to 100 pictures a second (4:3 720p). The menu offers the modes your air unit has
- **Link:** 5 to 40 MHz wide (up to 20 unless you allow more), rate and width chosen by the signal, all four antennas
- **On screen:** The flight controller's OSD, and the fpvOS HUD, with its own menu and Stats screen. Or a small reception HUD: antennas, channel, signal, goggles battery
- **Recording:** To the SD card, also by itself from arming to disarming
- **Settings:** Channel, video mode, air unit power, camera, bitrate and more, all from the goggles

### Goggles N3

The N3 is supported as an **experimental** build. It has run on one pair of goggles, on the bench, and is not in the releases yet.

| | Goggles 3 | Goggles N3 |
|---|---|---|
| **Firmware** | `01.00.1600` | `01.00.0900` |
| **Package** | In the releases | Build it yourself: [Install on the N3](#on-the-goggles-n3) |
| **fpvOS HUD and menu** | Not tried on the goggles yet | Tried on the bench |
| **Transmit power of the goggles** | Controlled, with a stop when the amplifier gets hot | **Fixed, not measured, without that stop** |
| **Screen** | 100 Hz | 60 Hz |

> [!CAUTION]
> On the N3 nothing protects the transmitter from getting too hot. Have an antenna, or a 50 ohm load, on every port before you power
> the goggles, and keep sessions short.

What has been tried on it and what has not: [docs/n3.md](docs/n3.md).

## Install

**In the browser**, with Chrome or Edge on a computer:

1. Connect the goggles over USB and open **[dev.tinkerglass.org](https://dev.tinkerglass.org/app/)**. That is tinkerglass's development site: the
   mod needs a newer tinkerglass than release v0.4.0 (SDK 1.6 or newer).
2. If tinkerglass is not on the goggles yet, install it first. Its core is enough.
3. Under **More** in the overview, turn on **Developer mode** and tick **Show and install untrusted mods**. The mod is built outside the
   tinkerglass organisation, so it counts as untrusted. The tick lasts until you reload the page.
4. **Mods** > **Add or remove mods**: add the repository `https://github.com/bkleiner/tinkerglass-mod-fpvos`, review, install.

**Or on the command line**, with [Node.js](https://nodejs.org) 24 or newer and `adb`:

```sh
npm i -g tinkerglass@latest
tg adb                # turns on ADB over USB
tg install https://github.com/bkleiner/tinkerglass-mod-fpvos --allow-untrusted
```

Mods start at power-on only once you turn that on in tinkerglass.

### On the Goggles N3

The releases hold the Goggles 3's package only, so build the N3's from a [tinkerglass](https://github.com/tinkerglass-org/tinkerglass) checkout
with N3 support (newer than v0.4.0; what it needs is under [Developing locally](#developing-locally)):

```sh
cd /path/to/tinkerglass
./tg dev pack --dir=/path/to/tinkerglass-mod-fpvos
./tg install out/tinkerglass-mod-zv300.zip --allow-untrusted
```

`tinkerglass-mod-zv300.zip` is the N3's and `tinkerglass-mod.zip` the Goggles 3's. Do not install one on the other.

## Fly

1. **Start:** in Select Aircraft, choose **FPVOS**.
2. **Pair, once:** with no air unit paired yet the pairing window opens by itself, for two minutes: press the air unit's pairing button.
   One BACK cancels it.
   Later, for another one: OK, then the air unit's side, **RADIO > Bind**, with the linked one off.
   Several air units can be paired with the goggles: the one that is on links, with its own settings. *Paired to another receiver* on the
   idle screen means that the one heard belongs to another receiver: Bind it, or switch it off.
3. **Settings:** OK opens the menu.
   BACK, with nothing open, opens the gallery: the live picture and **STATS**, whose page OK opens. Recordings are not shown in it yet.
4. **Stop:** in the menu, the goggles' side, **SYSTEM > Exit to DJI**, with the aircraft disarmed. Or choose another aircraft in Select Aircraft.
   BACK does not end a session. DJI's own radio firmware is loaded again.

To record by itself from arming to disarming, turn on DJI's setting for that and keep **Low power while disarmed** on. DJI's
**Camera View Recording** has to be on for any recording. Files have 50 pictures a second at most.

The HUD's layout can also be set from a computer, in Chrome or Edge: start FPVOS, connect the goggles over USB, and press **DJI Goggles 3** on
the fpvOS Companion's page. It needs TinkerGlass's USB mode, as TinkerGlass's own page does, and both pages can be open.

## Options

In fpvOS's own menu, or under **More > tinkerglass > Mods > fpvOS**: it is the same setting in both. They take effect at once, also during a session. The defaults are a good start; the ones
worth knowing first are channel, video mode, air unit power and max bandwidth. Air unit power, video mode and the camera's settings are
kept for each air unit. What an air unit cannot do is left out.

### Pages

| Page | What it does |
|---|---|
| **Channels** | A fixed channel, **AUTO** (the quietest, chosen once) or **AUTO HOP** (the air unit changes channel as it needs) |
| **Pair** | Choose this, then press the air unit's pairing button |
| **Air unit power** | What the air unit may send with when armed. 25 mW unless you choose more; more reaches further and gets hotter |
| **Video mode** | Size and rate of the picture, 1080p 60 unless you choose another. More pictures a second mean less delay |

### Link

| Option | Default | What it does |
|---|---|---|
| **Max bandwidth** | 20 MHz | The link starts at 5 MHz and widens up to this while the signal allows. Wider carries more video but reaches less far. 40 MHz needs a strong signal and still has short breaks |
| **Max MCS** | No limit | The fastest rate the link may use. Lower reaches further with less video |
| **Link profile** | Balanced | **Low latency** drops to a slower rate at the first loss. **Quality** puts up with a little more loss first |
| **Max bitrate** | No limit | The most video the air unit makes, even if the link could carry more |
| **Video strategy** | Race | **Wing** allows the slowest rate too, which reaches furthest |
| **Low power while disarmed** | On | 25 mW until you arm, which keeps the air unit cooler. Recording by itself needs this on |
| **Refresh Sync** | On | The camera keeps step with the goggles' screen, for less delay. For 50 and 100 pictures a second |
| **Strips (experimental)** | Off | Sends each picture in parts, for some 5 ms less delay. **Can restart the goggles: not for flying** |

### Camera

| Option | Default | What it does |
|---|---|---|
| **Max exposure** | No limit | Shorter is sharper in motion, and darker at dusk |
| **Anti-flicker** | Off | Against stripes under lamps: 50 or 60 Hz, as your mains |
| **Exposure (EV)** | 0 | Brighter or darker than the camera would choose |
| **White balance** | Auto | A fixed temperature, or **Lock current** to keep the colours as they are now |
| **Saturation, Contrast, Sharpness** | Auto | 1 to 10 |
| **Noise reduction (3D)** | Auto | High smears fast motion |
| **Focus mode** | Auto | More of the bitrate for the middle of the picture |
| **Rotate** | Off | 180 degrees, for a camera mounted upside down |
| **Scene** | Race | Race or Standard. The P1 does not have this |

### Goggles

| Option | Default | What it does |
|---|---|---|
| **Reception HUD** | Center | Only with **HUD and menu** on Reception HUD, as the next one. Center, Right, Left or Off. Green, amber and red say how much gets lost. It is in recordings too |
| **HUD position, HUD size** | Top, Medium | Move it if it covers part of your flight controller's OSD |
| **Tones** | On | Beeps for recordings, pairing and the aircraft's low battery. **ALERTS > All Tones** in fpvOS's menu |
| **HUD and menu** | Automatic | Reception HUD or fpvOS: a HUD, an on-screen menu, a Stats screen, a Dynamic HUD and a recorder of the camera's stream. Automatic is fpvOS, which has not been tried on the Goggles 3 yet: should its screen stay empty there, choose Reception HUD here |

## Known problems

- **Short breaks at 40 MHz**, some 50 ms each, also with a good signal. That is why **Max bandwidth** is 20 MHz unless you change it.
- **Strips** have crashed the goggles' decoder driver once and restarted them. Leave them off in flight.
- **Goggles N3:** the transmitter's power has not been measured, and recordings may play too slowly. More in
  [docs/n3.md](docs/n3.md).
- Range and long flights are untested.

What was tried, how, and what is open: [docs/status.md](docs/status.md). When you report a problem, add the output of `tg logs --mod=fpvos`,
your air unit and its fpvOS version.

## Architecture at a glance

```text
fpvOS / AR8030 air unit (5 GHz OFDM, 5 to 40 MHz)
   ))) Sparrow2 RF front-end (4x RX, TX for the replies)
     ──► L1C (M7): runs the RF, timed TX, fills the IQ ring
     ──► our CEVA-XC DSP image: finds the air unit, combines antennas, FFT, equalizer, LDPC,
         and makes the symbols of our replies
     ──► AP (M7): follows the bursts, runs the replies, chooses rate and width
           ──USB bulk──► fpvos_view (the goggles' Linux)
                           ├── packets from the corrected bits, Open8030 MAC
                           ├── session supervisor, pairing
                           └── VC8000D HEVC → video plane, OSD in DJI's UI
```

## Developing locally

Requires an upstream [tinkerglass](https://github.com/tinkerglass-org/tinkerglass)
checkout (`main`, Node ≥ 24, `pnpm`, Android NDK r25+).

```sh
# 1. Host unit tests: this one is the Open8030 MAC/control codec, the others are in test/
cc -std=c11 -Wall -Wextra -Werror -Iinclude \
  service/open8030_mac.c test/open8030_mac_test.c -o /tmp/open8030_mac_test
/tmp/open8030_mac_test

# 2. Pack a standalone schema-3 release archive from a tinkerglass checkout
cd /path/to/tinkerglass
./tg dev pack --dir=/path/to/tinkerglass-mod-fpvos

# 3. Or develop via mods-external/
ln -s /path/to/tinkerglass-mod-fpvos mods-external/fpvos
./tg dev build
./tg dev push fpvos            # RAM-only install; power-cycle undoes it
./tg logs -f --mod=fpvos
```

## Safety

- **The mod never writes to `/system` or `/vendor`.** (tinkerglass installs mods in its own folder on `/vendor`.) Our AP, L1C and DSP firmware is loaded
  into volatile radio RAM only; exiting fpvOS or power-cycling
  restores DJI's stock O4 radio firmware.
- **No proprietary blobs.** No DJI firmware dumps, keys, decompiled code, or
  Artosyn vendor binaries are committed to this repository.

## Documentation

- [Architecture and air interface](docs/architecture.md)
- [Status, how to run it, open items](docs/status.md)
- [Goggles N3](docs/n3.md)
- [Sparrow2 DSP & M7 staging notes](dsp/README.md)
- [Agent & contributor rules](AGENTS.md)

## Credits

| Project | What comes from it | License |
|---|---|---|
| [fpvOS](https://github.com/gehee/fpvOS), [kestrel-gnd](https://github.com/gehee/kestrel-gnd) and [kestrel-air](https://github.com/gehee/kestrel-air) by gehee | The fpvOS HUD, ARENA, menu and Stats screen; the idle screen and OSD glyphs; time zones and channel rules; Refresh Sync LEAD; the air unit's settings, video modes and power levels; Record on Arm; the telemetry track; the tones; the name and look of the logo and icons | GPL-3.0 |
| [Open8030](https://github.com/gehee/Open8030) by mh1412 | Wireless protocol documentation, message checks, link rates | MIT |
| [fpvDROID](https://github.com/apoorv1in/fpvDROID) by apoorv1in, who also made the N3 port | AR8030 PHY, LDPC decoder, H.265 record framing, OSD and command codecs | GPL-2.0-or-later |
| [tinkerglass](https://github.com/tinkerglass-org/tinkerglass) | SDK, mod template, the `pcdisplay` mod's decoder and screen handling | AGPL-3.0-or-later |
| [tinkerglass-mod-analog](https://github.com/tinkerglass-org/tinkerglass-mod-analog) | Radio loader, Select Aircraft row, recording, handling of DJI's UI, session, panel timing, reception HUD (its renderer by yi5, AnalG3N) | AGPL-3.0-or-later |
| OpenOFDM: [tinkerglass-mod-open-ofdm](https://github.com/earlynerd/tinkerglass-mod-open-ofdm), [dji-goggles-3-dangy-ofdm](https://github.com/fpvdangy/dji-goggles-3-dangy-ofdm) | Select Aircraft row, recording and its times, clip polling, OSD font tool; the N3's radio front end and the [CEVA-XC toolchain](dsp/ceva/sdk/README.md) (both MIT) | AGPL-3.0-or-later, MIT |
| [Dji-N3-G3-ceva-x-dsp-sdk-asm-dsm](https://github.com/E420Z/Dji-N3-G3-ceva-x-dsp-sdk-asm-dsm) | CEVA-X instruction, VPU and DMA reference | AGPL-3.0 |
| [OpenDJI](https://github.com/LAP87/OpenDJI) | Radio loading method | MIT |
| [Betaflight Configurator](https://github.com/betaflight/betaflight-configurator) | OSD font | GPL-3.0-only |
| [Chakra Petch](https://github.com/m4rc1e/Chakra-Petch) | HUD font | SIL OFL 1.1 ([text](service/hud_font/OFL.txt)) |

The files concerned are in [NOTICE](NOTICE); see also [THIRD-PARTY-NOTICES](THIRD-PARTY-NOTICES).

## License

AGPL-3.0-or-later; see [LICENSE](LICENSE) and [NOTICE](NOTICE).
The parts ported from fpvOS are under [GPL-3.0](LICENSES/GPL-3.0-only.txt); NOTICE lists them. Release archives after v0.1.0 carry all of these texts.
Not affiliated with, authorized, or endorsed by DJI, Artosyn, Caddx, BETAFPV, or Skyzone.
