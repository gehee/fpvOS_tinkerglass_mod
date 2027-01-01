# Build, test and help

## Where the code is

| Part | Repository | What is in it |
|---|---|---|
| HUD, menus, gallery, Stats, AR | [kestrel-gnd](https://github.com/gehee/kestrel-gnd), `KESTREL_HAL=goggles3` | `app/goggles.h` (the interface), `app/goggles_ui.cpp`, `app/goggles_ar.cpp`, `cmake/goggles.cmake`. The pages themselves are shared with fpvOS's receivers: `ui/`, `ui_lvgl/` |
| Radio, pairing, video, recording, buttons | this one | `dsp/`, `service/`, `preload/`. `service/fpvos_kestrel.c` joins it to kestrel-gnd's library |
| The package | [fpvOS](https://github.com/gehee/fpvOS), `./build.sh dji-goggles-3` | `scripts/tinkerglass-mod/`; `pins.mk` there names the commit of each part |
| HUD layout from a computer | [fpvOS Companion](https://github.com/gehee/fpvOS_companion) | `devices/fpvos-goggles3.js`, `transports/tinkerglass-usb.js` |

A change of how something looks or reads goes into kestrel-gnd, so that every fpvOS receiver stays alike. `service/fpvos_ui*.c` here is the
older HUD: it is only built by its tests.

## Build

Needs Docker and about 6 GB of disk, no goggles:

```sh
git clone https://github.com/gehee/fpvOS && cd fpvOS
./build.sh dji-goggles-3     # the ZIP is in output/dji-goggles-3/images/
```

With your own changes, committed in a checkout beside it:

```sh
TINKERGLASS_MOD_SITE=~/src/fpvOS_tinkerglass_mod TINKERGLASS_MOD_PIN=my-branch \
KESTREL_GOGGLES_SITE=~/src/kestrel-gnd KESTREL_GOGGLES_PIN=my-branch ./build.sh dji-goggles-3
```

The build drives the screens through a simulator, runs this mod's host tests and TinkerGlass's check, and makes no ZIP if one fails. The simulator's pictures
are in `output/dji-goggles-3/work/kestrel-build/shots`. So most of the work on the screens and on AR needs no goggles.

`pnpm tg dev pack` alone does not work here: it lacks kestrel-gnd's library, which the builder puts in `kestrel/`.

## Test on goggles

Read the warnings in the [README](README.md) first, and TinkerGlass's [safety notes](https://github.com/tinkerglass-org/tinkerglass/blob/main/docs/safety.md).

1. Look at the review first (`tg install ZIP --dry-run`), then install. One change at a time. Keep the ZIP that worked before.
2. Props off. Antennas on the goggles and on the air unit. Start **FPVOS** in Select Aircraft.
3. Worth trying, and saying how it went: pairing and unpairing, the air unit off and on again, a second air unit, every video mode, 20 and 40 MHz, the menu while video
   runs, recording, Exit to DJI, and that DJI's own air unit still links afterwards.
4. Fly only when all of that is good, close by, with a spotter.

**A report** has the air unit and its fpvOS version, the ZIP's name, what you did and what happened. `tg logs --mod=fpvos` gives the log. Read it before you post it:
a log can hold addresses of your devices, and a recording shows where you fly. Post neither recordings nor GPS positions.

## Open work

| | What | Where to start | Goggles needed |
|---|---|---|---|
| 1 | **Take in bkleiner's newer commits** (72 of them on 2027-01-01): a fix in the four-antenna capture (perhaps why our radio stops), the Ascent Lite+'s power scale, recorded microphone sound, the N3's newer firmware, a simulator of the radio chip | `git merge` of his `main`; 9 files conflict, mostly `service/fpvos_join.c`, the menu and the docs | to confirm |
| 2 | **Replies from two antennas**, for the Ascent GT Pro 4W. The air unit says so in byte 3 of its broadcast, bit 6 clear | `service/ar8030_tx.c`, `dsp/`. The exact form of these replies is not known: it has to be measured first | yes, and such an air unit |
| 3 | **AR on the goggles**: do all games start, and how many pictures a second beside live video | `app/goggles_ar.cpp`, the log's lines that begin with `ar:` | yes |
| 4 | **Recordings in the gallery** | the decoder is there (`service/video_dec.c`), fed from a file | yes |
| 5 | **The Stats page's radio time** is an estimate, 1 to 2 ms low: the goggles and the air unit share no clock | `include/fpvos_latency.h` | yes |
| 6 | **Strips** (some 5 ms sooner) restarted the goggles once | docs/architecture.md, "Strips and Refresh Sync" | yes, with care |
| 7 | **The Goggles N3** with kestrel-gnd's screens | `mod.json`, fpvOS's `scripts/tinkerglass-mod.sh` | N3 |
| 8 | **A signed release**, which TinkerGlass can install from this repository: its workflow does not know kestrel-gnd's library | `.github/workflows/ci.yml` | no |

Say in an issue what you take, so that two do not do the same.

## Rules

- [AGENTS.md](AGENTS.md) holds for everybody: nothing of DJI's or Artosyn's, no keys, no serial numbers.
- Never raise or go round the transmit power limits ([docs/tx_power_and_cal.md](docs/tx_power_and_cal.md)).
- Tests use made-up data, never a recorded flight.
- One pull request for one thing, and say what you tried on goggles and what only on a computer.
