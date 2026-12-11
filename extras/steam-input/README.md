# Steam Input layout (optional)

`alien-isolation-cinematic.vdf` is a Steam Input layout for Alien: Isolation (app 214490) made to work with
CameraAlien's deadzone fix and cinematic smoothing. Steam Input can only shape the stick (deadzone, curve); it
can't smooth it over time, so the work is split:

| Job | Where |
|---|---|
| Right stick deadzone: 4%, round (`deadzone_enable_type` 2 = custom, `deadzone_shape` 1 = circle, inner 1310) | Steam Input |
| Linear response, full output from 98% of the travel (outer 32000) | Steam Input |
| Top turn speed lowered to 85% (`sensitivity_horiz_scale` / `sensitivity_vert_scale` 85), still linear | Steam Input |
| The game's own 31% deadzone, removed | CameraAlien `[Analogico] CorrigirZonaMorta = 1`, `ZonaMorta = 0.01` |
| Easing into and out of turns, capped glide after letting go | CameraAlien `[Cinematico] 150 / 400 / 3` |

Every button is the standard gamepad layout, so B stays B and the QuickTurn gesture (B + left stick back) still works.

## Install (Linux)

Close Steam first (it rewrites this file while it runs), then:

```
cfg="$HOME/.local/share/Steam/steamapps/common/Steam Controller Configs/<your id>/config/214490"
cp "$cfg/controller_generic.vdf" "$cfg/controller_generic.vdf.bak"
cp alien-isolation-cinematic.vdf "$cfg/controller_generic.vdf"
```

This assumes your pad is a generic one (the file is `controller_generic.vdf`) and that the game uses its autosaved
layout. For Xbox or PlayStation pads the file name differs: open the game's controller layout in Steam once, make any
change, and use the file Steam creates in that folder.
