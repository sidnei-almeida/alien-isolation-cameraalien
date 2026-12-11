<p align="center">
  <img src="assets/banner.jpg" alt="Alien: Isolation Camera Mod: better camera control and a quick turn on controller" width="100%">
</p>

<h1 align="center">CameraAlien</h1>

<p align="center">
  <b>A better gamepad camera for Alien: Isolation.</b><br>
  The view stops when you let go of the stick, and a 180° quick turn takes 350 ms instead of over a second.
</p>

<p align="center">
  <a href="https://github.com/sidnei-almeida/alien-isolation-cameraalien/releases/latest"><img alt="Release" src="https://img.shields.io/github/v/release/sidnei-almeida/alien-isolation-cameraalien?color=2ea043&label=release"></a>
  <a href="https://github.com/sidnei-almeida/alien-isolation-cameraalien/actions/workflows/build.yml"><img alt="Build" src="https://github.com/sidnei-almeida/alien-isolation-cameraalien/actions/workflows/build.yml/badge.svg"></a>
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-blue.svg"></a>
  <img alt="Platforms" src="https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20(Proton)-555">
  <img alt="Game" src="https://img.shields.io/badge/Alien%3A%20Isolation-Steam-171a21">
</p>

<p align="center"><a href="README.pt-BR.md">🇧🇷 Leia em português</a></p>

---

Play Alien: Isolation on a controller and two things give it away. Flick the right stick to check a corner and
**the view keeps sliding after you let go**, so you overshoot exactly when you need to stop. And turning around
to run from the Alien takes a full second of holding the stick, because **the camera can't turn faster than about
170° per second**.

<p align="center">
  <img src="assets/quick-turn.webp" alt="CameraAlien quick turn in game: five 180 degree turns, each in 350 ms" width="100%">
</p>
<p align="center"><sub>Real gameplay on a controller: B + back, 180° in 350 ms, walking again right after. Brightened for the web.</sub></p>

**CameraAlien fixes the camera itself.** It doesn't fake input or fight the game: it changes the two places in
the game's camera code where those limits live, and checks every byte before it touches anything.

## Contents

- [Highlights](#highlights)
- [How it works](#how-it-works)
- [The quick turn](#the-quick-turn)
- [The stick deadzone (optional)](#the-stick-deadzone-optional)
- [Requirements](#requirements)
- [Installation](#installation)
- [First launch](#first-launch)
- [Configuration](#configuration)
- [Uninstall](#uninstall)
- [Troubleshooting](#troubleshooting)
- [Compatibility](#compatibility)
- [Building from source](#building-from-source)
- [Credits](#credits)

## Highlights

- **No more drift.** The view stops the moment you let go of the stick. Want a little weight back for a more
  cinematic feel? One number in the ini, from `0` (none) to `1` (stock).
- **A real quick turn.** 180° in 350 ms with a smooth start and stop, in the spirit of the Resident Evil 2 remake.
  The game's own camera speed limit doesn't apply, so every turn completes.
- **Walk away at once.** Amanda stays put while she turns and your left stick works again right at the end:
  push forward and she is already moving when the turn finishes. No waiting for anything to "let go".
- **Turn again right away, never twice by mistake.** The next turn is accepted 100 ms after the last one ends, and
  only once QuickTurn's push has stopped, so its tail can't fire a second spin.
- **Optional deadzone fix.** The game ignores the first 31% of the right stick's travel. CameraAlien can replace
  that with 8%, so small, slow aims finally register. Off by default.
- **Live settings.** Edit `CameraAlien.ini` while the game runs: changes apply within a second.
- **Safe by design.** Every patch site is byte-checked at startup. If anything doesn't match (another build, an
  update), that part stays stock and the log says why. No game files are modified.
- **Small and open.** One C file, MIT licensed.

## How it works

<p align="center">
  <img src="assets/how-it-works.svg" alt="How CameraAlien works: right stick, game input, camera target angle, what you see; quick turn path from QuickTurn to CameraAlien" width="100%">
</p>

The player camera keeps **two angles**: a *target* that your stick moves, and the *visible* angle that is drawn on
screen. Every frame the visible angle walks part of the way to the target:

```
visible += d × |d|^(1 − movement_damping)        d = target − visible
```

`movement_damping` is **0.75** in normal play (up to 0.87 in some situations). Because the step shrinks as the gap
gets small, the last few degrees take a long time to close, and that is the drift you feel after letting go.
CameraAlien scales the exponent by `Inercia`: at `0` the step is the whole gap, so the view sits exactly on the
target.

Turning is limited somewhere else: your stick adds `movement_speed × stick × time` to the target, and
`movement_speed` is 1.0 (half a turn per second, about 170°/s once sensitivity is applied). That's why holding
the stick fully takes over a second to turn around. The quick turn writes the target angle directly, so that cap
never applies.

Curious about the details, or want to build on this? The guide [Inside the player camera](docs/REVERSE-ENGINEERING.md)
lists every address, structure field and measurement.

## The quick turn

The gesture itself (**B + left stick back**, or the **G** key) comes from the [**QuickTurn**](https://www.nexusmods.com/alienisolation/mods/187) mod, which also keeps B
from opening the inventory wheel. On its own, QuickTurn turns by pushing the camera stick for you, so it is bound
by the same 170°/s limit: in our tests none of its turns reached 180° before its safety cutoff (after ~900 ms),
and it kept the left stick blocked for about 650 ms.

With CameraAlien installed:

| | QuickTurn alone | QuickTurn + CameraAlien |
|---|---|---|
| Completes 180° | no, cut off before 180° | every time |
| Turn time | ~900 ms, then cut off | 350 ms (configurable) |
| Left stick usable again | ~650 ms after the start | ~270 ms, at the end of the turn |
| Accidental double turn | possible | prevented; next turn 100 ms after the last |

How it fits together: CameraAlien spots the moment QuickTurn starts its push (camera input at full while your
real right stick rests), takes over, turns the target angle 180° on an eased curve, holds Amanda still, then hands
your real left stick back to the game. QuickTurn sees the angle reached and logs the turn as completed.

> Without QuickTurn, everything else in CameraAlien works; only the quick turn has nothing to trigger it.
> A version that recognises the gesture by itself is planned.

## The stick deadzone (optional)

<p align="center">
  <img src="assets/deadzone.svg" alt="Right stick response: the game ignores the first 31% of travel; CameraAlien can start at 8%" width="100%">
</p>

We measured it in game, comparing the raw controller value with what reaches the camera: the camera input stays
at **zero until the stick is 31% of the way out**, in any direction, then rises in a straight line to 100%. Slow,
small aims simply don't happen.

With `CorrigirZonaMorta = 1`, CameraAlien re-maps that response to start at 8% (`ZonaMorta`). The game's own
near-axis snapping is kept, and input that other mods inject (like QuickTurn's push) passes through unchanged.
It is off by default because a worn stick may drift with a small deadzone; raise `ZonaMorta` if that happens.

## Requirements

- **Alien: Isolation, Steam version.** Other builds (Epic, GOG, Microsoft Store) have different code; CameraAlien
  detects that and stays disabled.
- **Windows**, or **Linux with Steam + Proton**.
- **A controller.** The camera fixes work with any XInput pad, including controllers through Steam Input.
- An **ASI loader**: [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader). If you already use
  mods such as Alias Isolation, Mouse Fix or VozAlien you probably have it; otherwise the installers add it.
- For the quick turn: the [**QuickTurn**](https://www.nexusmods.com/alienisolation/mods/187) mod (`AlienIsolationQuickTurn.asi`), on Nexus Mods.

## Installation

### Linux (Steam / Proton)

```bash
curl -fsSL https://raw.githubusercontent.com/sidnei-almeida/alien-isolation-cameraalien/main/install.sh | bash
```

Then make sure the game's **Launch Options** in Steam load the ASI loader (the installer prints the exact line):

```
WINEDLLOVERRIDES="d3d11=n,b" %command%
```

Already have a `WINEDLLOVERRIDES` (ReShade, DXVK tweaks…)? Add `d3d11=n,b` to it with a `;`, e.g.
`WINEDLLOVERRIDES="d3d11=n,b;dxgi=n,b" %command%`.

### Windows (PowerShell)

```
irm https://raw.githubusercontent.com/sidnei-almeida/alien-isolation-cameraalien/main/install.ps1 | iex
```

### What the installers do

1. Find Alien: Isolation in all your Steam libraries (or use `--game-dir` / `-GameDir`).
2. Warn if `AI.exe` is not the supported Steam build.
3. Download `CameraAlien.asi` and `CameraAlien.ini` from the latest release.
4. Keep your existing ASI loader, or install Ultimate ASI Loader **v10.0.1** (pinned, SHA-256 verified) as
   `d3d11.dll` (or `winmm.dll` if `d3d11.dll` is taken).
5. Copy the mod next to `AI.exe`. An existing `CameraAlien.ini` is never overwritten.

### Manual install

1. Download `CameraAlien.asi` and `CameraAlien.ini` from [Releases](https://github.com/sidnei-almeida/alien-isolation-cameraalien/releases/latest).
2. Put both next to `AI.exe`.
3. Make sure an ASI loader is installed (and, on Proton, overridden as shown above).

## First launch

Start the game and check `CameraAlien.log` next to `AI.exe`. A healthy start looks like:

```
--- CameraAlien 1.0.0 ---
config: Ativo=1 Inercia=0.00 CorrigirZonaMorta=0 ZonaMorta=0.08 ZonaMortaDoJogo=0.31 Diagnostico=0
AI.exe base 7A040000
inertia hook installed @ 7A06E353
XInputGetState found
camera input hook installed @ 7A06D200
stick hook installed (game XInput poll)
quick turn: 180 deg in 350 ms (curve 0)
```

The last line appears each time you quick turn.

## Configuration

Edit `CameraAlien.ini` next to `AI.exe`. **Changes apply while the game is running.**

| Section / key | Default | What it does |
|---|---|---|
| `[Geral] Ativo` | `1` | `0` turns everything back to stock instantly. |
| `[Camera] Inercia` | `0.0` | Drift after you let go. `0` = none, `1` = stock, `0.3` to `0.5` keeps a little weight. Also applies to mouse look. |
| `[GiroRapido] DuracaoMs` | `350` | Quick turn time. `250` is snappier; `0` falls back to QuickTurn's own turn. |
| `[GiroRapido] Curva` | `0` | `0` eases in and out; `1` starts fast and brakes at the end. |
| `[GiroRapido] LiberarAntesMs` | `80` | How early before the end of the turn your left stick counts again. |
| `[GiroRapido] TrasDepoisDeMs` | `150` | "Back" only counts if still held this long after the turn, so going from back to forward doesn't nudge you backwards. |
| `[GiroRapido] IntervaloMs` | `100` | Minimum time between two turns, after the first one ends. |
| `[Analogico] CorrigirZonaMorta` | `0` | `1` replaces the game's 31% right stick deadzone. |
| `[Analogico] ZonaMorta` | `0.08` | Your deadzone when the fix is on. Raise it if the view drifts on its own. |
| `[Analogico] Expoente` | `1.0` | Right stick response: turn speed = travel ^ `Expoente`. `1.0` = linear; `1.5` turns slower in the first part of the travel (35% speed at half travel) for fine aim, full travel still full speed. |
| `[Cinematico] AceleracaoMs` | `0` | Fluid-head camera (off by default): time for the view to pick up the speed you ask for. `150` for recording. |
| `[Cinematico] FrenagemMs` | `0` | Time to slow down when you ease off or let go. `300` for recording; `0` = stops with the stick. |
| `[Cinematico] ParadaMaxGraus` | `3` | The most the view glides after you let go, however fast you were turning. `0` = no limit. |
| `[Diagnostico] Ativo` | `0` | `1` logs the raw stick against the camera input every frame. For bug reports only. |

*The section and key names are in Portuguese, like in VozAlien; every key is explained in the ini.*

## Uninstall

```
# Linux
curl -fsSL https://raw.githubusercontent.com/sidnei-almeida/alien-isolation-cameraalien/main/install.sh | bash -s -- --uninstall
```

```
# Windows (PowerShell)
$script = irm https://raw.githubusercontent.com/sidnei-almeida/alien-isolation-cameraalien/main/install.ps1
& ([scriptblock]::Create($script)) -Uninstall
```

Or simply delete `CameraAlien.asi` from the game folder. The ASI loader is left in place (other mods may use it).

## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| No `CameraAlien.log` at all | The ASI loader isn't loading. On Proton check the `WINEDLLOVERRIDES` launch option. |
| `signature mismatch ... NOT patched` | Not the Steam build, or the game was updated. That part of the mod stays off by design. |
| Quick turn does nothing | [QuickTurn](https://www.nexusmods.com/alienisolation/mods/187) isn't installed, or `DuracaoMs = 0`. Check that QuickTurn's own log shows the turn. |
| The view creeps on its own | Only with `CorrigirZonaMorta = 1`: raise `ZonaMorta` to `0.12` or `0.15`. |
| I miss the old weight | Set `Inercia = 0.3` (or anything up to `1`) while playing and compare. |
| Antivirus flags the `.asi` | ASI mods are unsigned DLLs injected by a loader; build it yourself from source if in doubt. |

When reporting an issue, attach `CameraAlien.log` (and, if asked, a log with `[Diagnostico] Ativo = 1`).

## Compatibility

Tested together, all running at once: **Mouse Fix** (Sevastopol Patch), **QuickTurn**, **VozAlien**,
**Alias Isolation**, ReShade, and the Enhanced Graphics / Bay's Overhaul texture mods. CameraAlien and Mouse Fix
patch different instructions of the same camera code, and CameraAlien sits in front of QuickTurn on the game's
XInput calls, so each keeps working.

## Building from source

```bash
# Arch: pacman -S mingw-w64-gcc    Debian/Ubuntu: apt install gcc-mingw-w64-i686
./build.sh            # -> dist/CameraAlien.asi + dist/CameraAlien.ini
./install.sh --local  # install your build into the game
```

On Windows, use an MSYS2 **MINGW32** shell (`pacman -S mingw-w64-i686-gcc`) and run `CC=gcc ./build.sh`.

## Credits

- The author of [**QuickTurn**](https://www.nexusmods.com/alienisolation/mods/187), for the quick turn gesture and the B handling that CameraAlien builds on.
- **lukeman3000**: [Mouse Fix / Sevastopol Patch](https://github.com/lukeman3000/sevastopol-patch) (MIT), whose
  notes on the camera code were the starting point for finding the gamepad path.
- **ThirteenAG**: [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) (MIT), downloaded by the installers when needed.

## Disclaimer

CameraAlien is an unofficial fan modification. It is not affiliated with or endorsed by SEGA, Creative Assembly or
20th Century Studios. Alien: Isolation and all related marks belong to their respective owners. No game files are
distributed.

## License

[MIT](LICENSE) © 2026 Sidnei Alves de Almeida
