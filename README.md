# dynadraw-modern

![dynadraw screenshot](pic.png)

Modern SDL2 desktop port of Paul Haeberli's 1989 `dynadraw` with one dynamics model and live-tunable feel settings.

Original reference: https://www.graficaobscura.com/dyna/

## Scripts

```bash
./scripts/configure.sh
./scripts/build.sh
./scripts/run.sh
```

One command build+run:

```bash
./scripts/dev.sh
```

If SDL2 is not installed system-wide:

```bash
./scripts/configure.sh --bundled-sdl
./scripts/build.sh --bundled-sdl
./scripts/run.sh --bundled-sdl
```

Pass app args after `--`:

```bash
./scripts/run.sh -- --help
./scripts/run.sh -- --size 1280x720 --floating
./scripts/run.sh -- --profile pure
./scripts/run.sh -- --profile modern
```

Recommended launch:

```bash
./scripts/run.sh -- --size 1280x720 --floating --profile pure
```

On i3, `--floating` also triggers `i3-msg` (when available) so the window is actually put into floating mode for this app PID.

## Controls

- Left mouse: draw
- Left mouse on bottom sliders: adjust `drag` (bottom row) / `mass` (top row)
- Middle mouse: clear page
- Right mouse or `F`: toggle line angle mode (`fixed-angle` vs velocity-based)
- Up / Down: wider / narrower strokes
- `S`: save `dynadraw.ps`
- `C`: clear page
- `Ctrl+Z`: undo last stroke
- `Ctrl+Shift+Z` or `Ctrl+Y`: redo stroke
- `Esc` or `Q`: quit

## Presets And Live Tuning

- `--profile pure|modern`: set initial settings at launch
- `1`: load pure preset
- `2`: load modern preset
- `P`: cycle preset
- `R`: reset current preset (drop custom tweaks)

Live feel tuning (same dynamics model, different settings):

- `T`: toggle fixed-step vs adaptive stepping
- `[` / `]`: decrease / increase input smoothing
- `,` / `.`: decrease / increase adaptive distance scale
- `N` / `M`: decrease / increase max substeps
- `-` / `=`: decrease / increase velocity-to-width scale

When values differ from the preset, title shows `+custom`.
