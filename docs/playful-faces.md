# Five playful faces

These animations run live on the 64×64 board and in Widget Studio:

| Face | What it does | USB mode |
| --- | --- | --- |
| Neon Flock | Boids flock together, avoid crowding, and chase a moving attractor with neon trails. | `boids` |
| Lava Lounge | Liquid blobs stretch and merge in a glowing lava lamp. | `lava` |
| Warp Drive | Colorful stars rush out of a space tunnel. | `warp` |
| Jellyfish Disco | Little jellyfish pulse and drift with wavy tentacles and bubbles. | `jellyfish` |
| Firework Party | Rockets bloom into colorful falling sparks. | `fireworks` |

## Colors and motion

Edit **`boids-config.json`** for Neon Flock, or **`fun-faces-config.json`** for
the other four faces. Each file documents its settings and allowed ranges in
`_comments`. Settings cover colors, color cycling, backgrounds, animation speed,
population or density, and the behavior and shape controls specific to each face.
Boids exposes separation, alignment, cohesion, neighbor distances, steering and
speed limits, trails, and its attractor.

Reload the local Studio after editing a configuration file. Invalid values are
rejected with an error. For the board, rebuild and flash firmware; its dashboard
and native renderers receive the same validated settings in that build:

```powershell
.\scripts\idf.ps1 build
.\scripts\idf.ps1 -p COM4 flash
```

Configuration applies to all instances of that animation. The ordinary widget
color and movement controls are disabled for these backgrounds; use the JSON
settings. Position and size remain editable. In Studio, each preset has a separate
live clock and dark backing: move, resize, recolor, hide, or remove those layers.
Use the screen brightness control to dim the preview.

## Finding and displaying them

Reload Studio to add the five presets and reusable animation widgets to existing
libraries. Existing designs and selection stay intact. Deleted presets stay
deleted after this one-time upgrade. A full library is left at its existing limit.

In the board dashboard, select a new built-in face from **BOOT button menu** and
add it, or open an editable preset and choose **Add** / **Update**. Saved button
order is preserved until you change it. The built-in versions use a fixed top
clock; publish an editable preset for a custom clock layout. A firmware update
is required before sending these live scene layers to an older board.

USB can select a built-in immediately, for example:

```powershell
.\.tools\host-python\Scripts\python.exe scripts/device.py mode boids
```

Flocking follows Craig Reynolds' [separation, alignment, and cohesion steering
behaviors](https://www.red3d.com/cwr/steer/gdc99/). The four other faces are creative
choices inspired by classic animated display effects, rather than a popularity ranking.
