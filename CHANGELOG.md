# Changelog

All notable changes to this project are documented here. The format is based on
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project
adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.3.0] - 2026-12-25

### Added

- **Karaoke**: words light up as they are sung, in the block-letter view and the list.
  Word-timed lyrics are followed exactly; the rest are paced by syllable.
- **Your night sky**: every song you listen to becomes a star, coloured by its album,
  grouped by artist, brighter the more you play it. Kept only on your computer; switch
  it off or clear it any time.
- **Lyric cards**: `C`, the header button or `vespera card` saves the current line as a
  picture and copies it.
- **Line looping**: right-click a lyric, or press `L`, to repeat it.
- **Sleep timer**: the moon in the header or `vespera sleep 30`. The music fades out and
  pauses, and the volume comes back.
- **Status output**: `vespera status`, with `--json`, `--waybar` and `--follow`.
- **Offline lyrics**: anything fetched once is cached, and an `.lrc` beside a local file
  is used first.
- Volume on `↑` / `↓`. Inline (`data:`) cover art.
- A test suite, and CI that opens the interface and runs the installer on Debian.

### Fixed

- **Lyrics in Korean, Arabic, Japanese, Cyrillic and other scripts showed an empty
  panel** in block mode, the default. Accented letters now draw as block letters too.
- **A media player that hung froze Vespera with it**, for up to 25 seconds at launch.
  Nothing waits on a player any more.
- A player that was already paused showed 0:00, and seeking while paused snapped back.
- After the player closed, its cover stayed, or could even arrive late.
- `playerctld` was treated as a second player and competed with the real one.
- cava kept running for good if Vespera was killed, and never came back if it crashed.
- Dragging an equalizer band started two EasyEffects processes per step.
- Songs with `+` in their name were looked up wrongly. Lines with several timestamps
  sharing word tags, `[offset:]` and old encodings are read properly, and a sung line
  that merely contains a word like "mixing" is no longer dropped as a credit.
- Wide covers (video thumbnails) were squashed on the disc.
- The installer failed deep inside the build when Qt was older than 6.5. It now says so
  first, and names the Qt modules it needs on Debian and Ubuntu instead of relying on
  them being pulled in.
- The block letter `I` looked exactly like `]`.

## [0.2.1] - 2026-09-30

### Fixed

- Near-idle when the window is on a hidden or special workspace: Wayland keeps
  reporting the window as visible, so cava kept streaming at 60 fps and the
  scene kept animating off screen. Vespera now notices when the compositor stops
  taking frames and pauses cava, the backdrop, the disc spin and the lyrics
  follow timer until it is shown again (3.7% → 0.7% of a core while hidden).

## [0.2.0] - 2026-09-30

A full visual redesign. (Everything below was only in `vespera-git` until now —
the `vespera` package was still on 0.1.0.)

### Added

- **Theme engine**: eight built-in themes (Vespera, Ember, Obsidian, Velvet,
  Starlit, Noir, Aurora, Neon) plus user JSON themes in
  `~/.config/vespera/themes`. The new default, Vespera, is fully album-dynamic —
  accent, base, grade and orbs recolour per track with a smooth cross-fade
  across every surface.
- **Real glass**: panels blur what is behind them (with a frost fallback on
  software rendering), with elevation shadows and inner depth.
- **Backdrop**: a translucent album-tinted ground, a blurred and graded cover
  as a colour field, and large soft floating orbs.
- **Block-letter karaoke lyrics** alongside the synced list, plus a toggle to
  hide lyrics and go full-width.
- **Equalizer**: a one-shot "lightning" bolt sweeps through the bands when a
  preset is applied, each slider reacting as it passes (can be switched off).
- **Settings drawer** with live knobs for cover, orbs, transparency, frost,
  blur, glow, accent, vignette, motion, lyrics, EQ and type; a reduce-motion
  switch; all persisted.
- **First-run tutorial** and a `?` help overlay.
- Window drag-to-move and a minimize button; press/hover feedback throughout.
- The installer now installs Qt and the toolchain for your distro.

### Changed

- Transport controls are centred on the wide layout, and the compact view
  scales cleanly from the minimum window size up.

### Fixed

- Lyrics for the previous track could appear after the player closed, and every
  track skip fired a wasted lyrics request: cancelling a lookup let the aborted
  request start the next fallback search.
- The lyrics loading spinner never turned.
- Blocky, muddy cover backdrop at large window sizes.
- Effects silently rendering blank on software/offscreen rendering.
- Demo/screenshot mode no longer leaks the live player's cover art.

## [0.1.0] - 2026-07-18

Initial release.

### Added

- MPRIS controller over QtDBus: enumerate players, ranked active-player
  selection with browser de-prioritisation, play/pause/next/previous/seek, live
  position and metadata.
- In-process album-art palette extraction (OKLCh-normalised, no ImageMagick)
  driving the whole UI theme.
- Synced lyrics via lrclib with a NetEase fallback: auto-scroll, click-to-seek,
  per-track offset (persisted), and resync.
- cava audio visualizer (optional) with an album-tinted bar spectrum.
- 10-band equalizer applied through EasyEffects (optional) with presets and a
  lightning-sweep animation.
- Responsive layout: player | lyrics two-pane on wide windows, compact
  now-playing card on narrow ones; remembers size and position.
- Single-instance D-Bus control (`org.vespera.Control`) and a CLI:
  `toggle | show | hide | play-pause | next | prev`.
- Keyboard shortcuts (space, arrows, n/p) and `vespera doctor` health check.
- Packaging: CMake install (binary, desktop entry, icon, AppStream metainfo),
  AUR PKGBUILDs, Flatpak manifest, AppImage recipe, and CI that ships an
  AppImage and source tarball on tag.

[Unreleased]: https://github.com/hamza-abdelmoumene/vespera/compare/v0.3.0...HEAD
[0.3.0]: https://github.com/hamza-abdelmoumene/vespera/compare/v0.2.1...v0.3.0
[0.2.1]: https://github.com/hamza-abdelmoumene/vespera/compare/v0.2.0...v0.2.1
[0.2.0]: https://github.com/hamza-abdelmoumene/vespera/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/hamza-abdelmoumene/vespera/releases/tag/v0.1.0
