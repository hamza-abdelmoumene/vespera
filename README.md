<div align="center">

<img src="packaging/icons/vespera.svg" width="92" alt="Vespera icon">

# Vespera

### The music companion that paints your desktop with your music.

Vespera rides along with whatever you're already playing — Spotify, a browser, any
MPRIS source — and turns it into something beautiful: **synced lyrics**, a **living
album-coloured interface**, a **10-band equalizer**, and glassy, deeply customizable
visuals. No streaming, no accounts, no telemetry. Just a gorgeous window over the
music you already have.

[![CI](https://github.com/hamza-abdelmoumene/vespera/actions/workflows/ci.yml/badge.svg)](https://github.com/hamza-abdelmoumene/vespera/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/hamza-abdelmoumene/vespera?include_prereleases&sort=semver)](https://github.com/hamza-abdelmoumene/vespera/releases)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
![Platform: Linux](https://img.shields.io/badge/Platform-Linux%20(Wayland%20%7C%20X11)-333)

<img src="docs/screenshots/hero.png" width="880" alt="Vespera — the whole interface recoloured from the album art">

</div>

---

Vespera is a **controller, not a player**. It doesn't stream or decode audio — it
drives whatever is already playing on your system and wraps it in a premium,
themeable interface. It has **zero desktop-environment coupling** by design: no
dependency on any shell, compositor, or dotfiles, so it installs and runs for a
stranger on Fedora GNOME just as well as on Arch with a tiling WM.

## ✦ Highlights

- **🎨 Dynamic theming that actually follows your music.** The flagship *Vespera*
  theme extracts a palette from each cover (in-process, OKLCh-normalised) and
  recolours the **entire** room — backdrop, glass, orbs, equalizer, lyrics — with a
  smooth cross-fade on every track. Prefer a fixed mood? Ship-in themes include
  Ember, Obsidian, Velvet, Starlit, Noir, Aurora and Neon.
- **🎤 Karaoke lyrics.** Words light up as they are sung, in big **ASCII block letters**
  or a scrolling list you can click to seek. Right-click a line to **loop** it until you
  have the words down. Every script works, from Arabic to Korean, and lyrics you have
  seen before load instantly and offline.
- **✦ Your night sky.** Every song you really listen to becomes a **star**, in the colour
  of its album and brighter the more you play it. Artists form constellations, and the
  sky grows outward as you discover more. It lives in one file on your computer, and you
  can switch it off.
- **🖼 Lyric cards.** Press `C` to save the line being sung as a picture, set over the
  album's own colours. It lands on your clipboard too.
- **🌙 A sleep timer** that fades the music out, pauses it, and puts the volume back.
- **🎚 A real 10-band equalizer** applied live through EasyEffects, with presets and a
  smooth **lightning-sweep** transition that ripples across the bands on every change.
- **🫧 A living backdrop.** A softly-blurred album field with slow **floating orbs**
  and adjustable **transparency**, so it melts into your compositor's blur.
- **🛠 Deeply customizable.** A structured Settings drawer puts *everything* on a live
  slider — cover presence, orbs, transparency, glass frost & blur, glow, accent
  shift, motion, vignette, typography, and more — plus a first-run **tutorial** and a
  `?` help panel any time.
- **⌨ Built for keyboards & tiling WMs.** Single-instance D-Bus control so any window
  manager can bind play/pause, next, toggle, and more.
- **🔒 No telemetry. No accounts. No DRM. Unprivileged.**

> **How this was built** — Vespera was written collaboratively with an AI coding
> assistant; it is, honestly, *"vibe-coded."* It builds reproducibly in CI, contains
> no telemetry, talks only to the session bus, public lyric APIs and your player's cover-art
> host over HTTPS, and
> needs no elevated privileges. Read the source before use in sensitive contexts —
> see [SECURITY.md](SECURITY.md).

## Screenshots

<div align="center">

**Every track repaints the room** — the same app, two different albums:

<img src="docs/screenshots/hero.png" width="440" alt="Warm album"> <img src="docs/screenshots/theme-aurora.png" width="440" alt="Aurora theme">

**Equalizer with the lightning sweep** · **Deep, organized Settings**

<img src="docs/screenshots/equalizer.png" width="440" alt="Equalizer"> <img src="docs/screenshots/settings.png" width="440" alt="Settings">

**Your night sky** — everything you have listened to, artist by artist

<img src="docs/screenshots/night-sky.png" width="880" alt="A dark sky where each star is a song and each cluster an artist">

**A lyric card** · **Compact mini-player**

<img src="docs/screenshots/lyric-card.png" width="330" alt="A saved lyric card"> <img src="docs/screenshots/compact.png" width="226" alt="Compact">

</div>

## Install

### 🚀 Quick install (any distro, one line)

Builds and installs into `~/.local` — no root, no clone. **Review scripts before
piping them to a shell** (see [SECURITY.md](SECURITY.md)):

```sh
curl -fsSL https://raw.githubusercontent.com/hamza-abdelmoumene/vespera/main/install.sh | bash -s -- --user
```

### 📦 AppImage (portable, nothing to install)

Grab the latest `.AppImage` from the
[releases page](https://github.com/hamza-abdelmoumene/vespera/releases):

```sh
chmod +x vespera-*-x86_64.AppImage
./vespera-*-x86_64.AppImage
```

### 🐧 Arch Linux (AUR)

```sh
yay -S vespera        # latest release  (or paru, or makepkg -si on packaging/aur)
yay -S vespera-git    # build from main
```

### 🔧 From a clone

```sh
git clone https://github.com/hamza-abdelmoumene/vespera && cd vespera
./install.sh --user     # -> ~/.local  (no root)
./install.sh            # -> /usr/local (uses sudo)
```

The installer auto-detects and installs Qt build dependencies on Arch, Debian/Ubuntu
and Fedora, then builds and installs the binary, desktop entry and icon.

### 📦 Flatpak

A manifest lives in
[`packaging/flatpak`](packaging/flatpak/io.github.hamza_abdelmoumene.vespera.yml).
(The cava visualizer and EasyEffects equalizer are host tools and aren't available
inside the sandbox — use the AppImage or a native install for those.)

## Usage

```sh
vespera                 # launch, or raise the running instance
vespera --compact       # compact mini layout
vespera doctor          # report detected players and optional features
vespera --version

# control a running instance — bind these to your WM keys:
vespera toggle          # show / hide the window
vespera play-pause
vespera next
vespera prev
vespera sleep 30        # fade out and pause in 30 minutes; `off` cancels
vespera card            # save the current lyric as a picture, print its path

# for scripts and status bars:
vespera status          # Vesper Lake — Lantern Weather  ♪ a streetlight kept the second hand
vespera status --json   # everything: track, position, lyric, accent colour
```

**In the window**

| Key | Does | Key | Does |
|---|---|---|---|
| `Space` | play / pause | `L` | loop the current line, or stop |
| `←` `→` | seek 5 s | `C` | save a lyric card |
| `↑` `↓` | volume | `S` | your night sky |
| `N` `P` | next / previous | `?` | help |

Click a lyric to jump to it, right-click to loop it. The toggle in the Lyrics header
switches between block letters and the list, and **Settings** (◈, top-right) customizes
everything.

**Example Hyprland binds:**

```ini
bind = SUPER SHIFT, M, exec, vespera toggle
bind = , XF86AudioPlay, exec, vespera play-pause
```

**Live lyrics in Waybar:**

```json
"custom/vespera": {
    "exec": "vespera status --waybar --follow",
    "return-type": "json",
    "max-length": 60,
    "on-click": "vespera toggle"
}
```

### Your own lyrics

Put an `.lrc` file next to a song with the same name and Vespera uses it before anything
online. Files with word timing (`<00:12.30>`) drive the karaoke sweep exactly; for the
rest it is estimated from the syllables.

## Optional dependencies

Vespera works out of the box; these unlock extra features when present and hide
gracefully when not. Run `vespera doctor` to see what's detected.

| Tool | Unlocks |
|---|---|
| [`cava`](https://github.com/karlstav/cava) | audio-reactive spectrum on the disc |
| [`easyeffects`](https://github.com/wwmm/easyeffects) | the live 10-band equalizer |

## Configuration

Everything lives under XDG paths — nothing user-specific is hardcoded:

- `~/.config/vespera/` — window geometry, theme + all customization knobs, cava/EQ state
- `~/.local/share/vespera/` — per-track lyric offsets and the night sky (`journal.json`)
- `~/.cache/vespera/` — lyrics seen before; safe to delete
- `~/Pictures/Vespera/` — lyric cards
- `~/.config/vespera/themes/*.json` — drop in your own themes (hot-reloaded)

Every look setting is also a live control in the in-app **Settings** drawer.

## Building from source

Requires **Qt 6.5+** (Core, Gui, Qml, Quick, QuickControls2, DBus, Network),
CMake 3.21+, and a C++20 compiler. Ubuntu 24.04 ships Qt 6.4: use the AppImage there.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/vespera
ctest --test-dir build      # tests, with a pretend player on a private D-Bus
```

```sh
# Arch
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-declarative
# Debian / Ubuntu
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-declarative-dev \
  qml6-module-qt{core,qml,qml-workerscript,quick,quick-window,quick-layouts} \
  qml6-module-qtquick-{controls,templates,effects}
# Fedora
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel qt6-qtdeclarative-devel
```

## How it works

| Layer | What it does |
|---|---|
| **MPRIS core** (C++) | ranked active-player selection, metadata, transport, volume/shuffle/repeat, single-instance D-Bus control |
| **Palette engine** (C++) | in-process OKLCh cover-art quantisation → album accent/base/text, cross-faded per track |
| **Theme engine** (C++) | declarative themes (`struct` + JSON, hot-reloaded) interpreting the album palette; all customization knobs |
| **QML front-end** | glass panels (real backdrop blur), orb backdrop, disc, equalizer, lyrics, settings & tutorial |

## Contributing

Contributions welcome — see [CONTRIBUTING.md](CONTRIBUTING.md) and the
[Code of Conduct](CODE_OF_CONDUCT.md). Issues and ideas go through the
[issue tracker](https://github.com/hamza-abdelmoumene/vespera/issues).

## Acknowledgements

Lyrics via [lrclib](https://lrclib.net); spectrum via
[cava](https://github.com/karlstav/cava); equalizer via
[EasyEffects](https://github.com/wwmm/easyeffects). The block-letter lyrics and
equalizer feel follow the author's personal Quickshell player.

## License

MIT © Hamza Abdelmoumene. See [LICENSE](LICENSE).
