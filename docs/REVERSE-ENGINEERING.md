# Inside the player camera

*Português: [Por dentro da câmera do jogador](REVERSE-ENGINEERING.pt-BR.md)*

Notes for anyone who wants to understand or extend CameraAlien. Everything here is for the **Steam build** of
`AI.exe` (32-bit, SHA-256 `dde66521…5819a90`). Addresses are virtual addresses with the file's image base
`0x400000`; under Proton the game is usually relocated (for example to `0x7A040000`), so the mod always works
with `module base + (VA − 0x400000)`.

Tags: **[C]** confirmed by reading the disassembly or by measurement in game, **[L]** likely, **[G]** guess.

## 1. From the controller to the camera

| Step | Where | What happens |
|---|---|---|
| Poll | `0xA0EE30` (gamepad device, vtable `0x13E7670`, slot 8) | Calls `XInputGetState` through the thunk `0x1008A7C` (call sites `0xA0EE65`, `0xA0EE87`). Sticks are stored as `short / 32767`, clamped to ±1 (`0x9765F0`), at device `+0x268` (LX), `+0x26C` (LY), `+0x270` (RX), `+0x274` (RY); triggers `/255` at `+0x278`, `+0x27C`. **No deadzone here.** [C] |
| Axis getter | `0x976780` (slot 2) | Returns those fields by axis id `0x10..0x17`. [C] |
| Actions | `DATA/INPUT.XML` | `cam_horizontal_rot` = `rstick_x`, `cam_vertical_rot` = `rstick_y`; action ids 3 and 2 in the table at `0x164F30C`. [C] |
| Camera input | struct passed to the camera behaviour (see §2) | Already deadzoned and shaped when it arrives. Where that happens was not located; it was **measured** instead (§4). [C] for the measurement |

## 2. The camera behaviour

The player camera is a CATHODE camera behaviour (vtable `0x11C65F0`, no RTTI). The dispatcher `0x4290D0`
(vtable `0x11C64F8`, slot 2) calls each behaviour's slot 15 with `(float dt, Input *in)`; for the player camera
that is **`0x42D200`**. [C]

### Input struct (`in`)

| Offset | Type | Meaning |
|---|---|---|
| `+0x00` | float | Pitch input. Measured: `= −RY` after the game's deadzone. [C] |
| `+0x04` | float | Yaw input. Measured: `= RX` after the game's deadzone. [C] |
| `+0x10` | float | Magnitude, `hypot(x, y)`. The acceleration ramp starts above `0.1`. [C] |
| `+0x18`, `+0x1C` | float | Mouse deltas, used instead of `+0` / `+4` when `+0x28` is set. [C] |
| `+0x20` | float | Multiplier, `0.95` in play (sensitivity). [L] |
| `+0x28` | byte | Mouse is the source. [C] |
| `+0x29` | byte | "Has input": set exactly when the magnitude is above zero (1,355 samples, no exception). [C] |

### Camera object (`cam`, `this` of `0x42D200`)

| Offset | Meaning | Value in play |
|---|---|---|
| `+0xB4` / `+0xB8` | horizontal limits | |
| `+0xBC` / `+0xC0` | vertical limits | |
| `+0xC4` / `+0xC8` | `movement_speed` horizontal / vertical (stick) | `1.0` / `0.6`; `0.40` / `0.32` in some states [C] |
| `+0xCC` / `+0xD0` | `mouse_speed_hori` / `mouse_speed_vert` | |
| `+0xD4` | `movement_damping` | `0.75`; `0.87` in some states [C] |
| `+0xE0` / `+0xE4` / `+0xE8` | `acceleration_duration` / `ease_in` / `ease_out` | `0.10` / `0.05` / `0.05` s [C] |
| `+0x1FC` / `+0x200` | **visible** yaw / pitch | |
| `+0x204` / `+0x208` | **target** yaw / pitch | |
| `+0x244` | time the stick has been held (acceleration ramp) | |

Angles are in units of π: yaw wraps at ±1 (one full turn is 2.0). The parameter names come from the CATHODE
parameter getters at `0x8DFDA0..0x8E01F0` (defaults: speed 0.7, damping 0.7 clamped to 0..1). [C]

### Turning: `0x42D200`

`target_yaw += speed_h × y × |cos θ| × accel × in[+0x20] × dt` (and the same for pitch with `speed_v`, `x` and the
1.7778 aspect factor). With `speed_h = 1.0` and the 0.95 multiplier that is **0.95 × 180° ≈ 171° per second** at
full stick, after a 0.1 s ramp. [C]

### The drift: `0x42E040`

Once per frame, for yaw and pitch:

```
d       = wrap(target − visible)
visible += d × powf(|d|, 1 − movement_damping)        // 0x42E340..0x42E3C3, powf = 0xA6E08A
```

With damping 0.75 the exponent is 0.25: a gap of 0.005 (about 1°) closes by `0.005^0.25 ≈ 27%` per frame, so the
tail lasts several frames. When both gaps are below 0.001 the target is snapped to the visible angle (this is the
store Mouse Fix removes at `0x42E3ED`). [C]

## 3. What CameraAlien patches

| Site | Bytes checked | Change |
|---|---|---|
| `0x42E353` (16 bytes) | `F3 0F 10 0D ?? ?? ?? ?? F3 0F 5C 8E D4 00 00 00 F3 0F 11 4C 24 1C E8`, and the constant must read 1.0 | Jumps to a stub computing `xmm1 = (1 − damping) × Inercia`. `Inercia = 0` makes the step the whole gap. |
| `0x42D200` (5 bytes) | `83 EC 14 53 56 8B F1 32 DB 38 9E 64 02 00 00` | Calls the mod with `(dt, in, cam)` before the original code: deadzone remap and quick turn. |
| `0xA0EE65`, `0xA0EE87` (call rel32) | `E8` + target `0x1008A7C`, thunk `FF 25` | The game's XInput calls go through the mod first, then to whatever the thunk leads to (QuickTurn hooks there). |

If any check fails, that part is skipped and the log says so.

## 4. Measurements

- **Deadzone.** 1,462 frames logged with the raw XInput right stick next to `in[+0x10]`: zero up to a radius of
  0.31 in every direction, then linear to 1.0, i.e. `magnitude = (r − 0.31) / 0.69`, plus a small snap that zeroes
  the minor axis near the axes. [C]
- **QuickTurn.** Its push shows up as `|in[+0x04]| = 1.0` while the real right stick rests (it hooks the game's
  import only; `GetProcAddress("XInputGetState")` still returns real values). Every turn on its own ended in its
  safety cutoff after ~900 ms; it keeps the left stick zeroed until ~650 ms after the start. [C]
- **CameraAlien turn.** 40+ turns logged at 350 ms (one at 366 ms, a late frame), all reported as completed by
  QuickTurn. [C]

## 5. Open questions

- Where the stick deadzone is applied between the device and the camera input.
- Whether Amanda's body yaw has its own smoothing (it follows the camera fine in testing).
- A standalone gesture (B + back) with the inventory delay, so QuickTurn is no longer needed.
