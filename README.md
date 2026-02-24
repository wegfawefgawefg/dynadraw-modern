# dynadraw-modern

Modern SDL2 desktop port of Paul Haeberli's 1989 `dynadraw`.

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
./scripts/run.sh -- --size 1280x720
./scripts/run.sh -- --size 1280x720 --floating
```

On i3, `--floating` also triggers `i3-msg` (when available) so the window is actually put into floating mode for this app PID.

## Controls

- Left mouse: draw
- Left mouse on bottom sliders: adjust `drag` (bottom row) / `mass` (top row)
- Middle mouse: clear page
- Right mouse: toggle line style (`fixed-angle` vs velocity-based)
- Up / Down: wider / narrower strokes
- `S`: save `dynadraw.ps`
- `C`: clear page
- `Esc` or `Q`: quit
