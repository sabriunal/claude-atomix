# Atomix (GTK 4)

**WARNING: Do not publish!**

> This is 100% (Claude Code) port of GNOME Atomix. Not intended to be published on any software store. 

![Screenshot](https://raw.githubusercontent.com/sabriunal/claude-atomix/0e5a23df02ca56a273e3eeaa00f6a73680e7565d/data/screenshot.png)

---

An unofficial GTK 4 and libadwaita port of GNOME Atomix, a puzzle game in
which you build molecules out of single atoms. Once you push an atom in a
direction, it keeps moving until it hits a wall or another atom.

Application ID: `io.github.sabriunal.claude-atomix`

This port is not affiliated with the GNOME project and is maintained
separately from the upstream repository.

## Features

- Sharp SVG tiles on a board that grows with the window, and fullscreen
  mode (F11)
- Dark and high contrast themes that follow the system style
- A game in progress is saved when the window closes and continues where
  it was left: the level, the moves made on it and the time spent
- Every level adds one point for each second left of its five minutes;
  the clock warns when the time is up, and a notification tells the time
  and the points when a level is finished
- The atoms of a finished molecule celebrate before the next level starts
- Any level can be chosen from the level list and played for practice;
  practice games earn no points. The list marks the levels finished at
  least once, with the best time of each
- Keyboard and mouse controls, undo and redo, pause and a scores dialog
- Follows the system setting to reduce animations
- The window opens with the size it had when it was closed

## Playing

Select an atom by clicking it, or move the cursor with the arrow keys, or
from atom to atom with Tab and Shift+Tab, and press Enter. Then click an
arrow, or press an arrow key, to push it. Build the molecule shown on the
right to finish the level.

| Key | Action |
| --- | --- |
| Ctrl+N | New game |
| Ctrl+P | Pause or continue |
| Ctrl+L | Select a level |
| Ctrl+Z | Undo a move |
| Ctrl+Shift+Z, Ctrl+Y | Redo an undone move |
| F11 | Toggle fullscreen |
| Tab, Shift+Tab | Go to the next or the previous atom |
| Escape | Release the selected atom |
| Ctrl+Q | Quit; a scored game is saved |
| Shift+F1 | About Atomix |

## Building

With Flatpak:

    flatpak run org.flatpak.Builder --user --install --force-clean build-dir io.github.sabriunal.claude-atomix.yaml
    flatpak run io.github.sabriunal.claude-atomix

With Meson (requires GTK ≥ 4.18, libadwaita ≥ 1.8,
librsvg ≥ 2.52, libgee and Vala; libgnome-games-support is bundled as a
subproject):

    meson setup _build
    meson compile -C _build
    meson test -C _build

## Theme

The tiles in `data/themes` are generated: the default theme, and its dark
and high contrast variants (`default-dark`, `default-hc` and
`default-hc-dark`), which have their own floor. To change them, edit
`tools/generate-theme.py` and run it:

    tools/generate-theme.py

The script also writes `data/themes/themes.gresource.xml`, which builds the
themes into the application, as the levels are. Levels and themes in
`~/.atomix/level` and `~/.atomix/themes` are used too, and take the place
of those of Atomix with the same name.

## Source layout

| File | Contents |
| --- | --- |
| `src/main.c` | Starts the application |
| `src/atomix-application.c` | `AtomixApplication`: levels, themes, settings, scores and application actions |
| `src/atomix-window.c` | `AtomixWindow`: the window built from `data/ui/window.ui`, its actions, the level list and the statistics |
| `src/game.c` | `AtomixGame`: the game state, scoring and the saved game |
| `src/board-gtk.c`, `src/board-animation.c`, `src/board-selector.c` | `AtomixBoard`: drawing the level and its moves; sliding atoms and the celebration; the selector and the controls |
| `src/tile-picture.c` | Widgets that show theme images |
| `src/undo.c`, `src/goal-view.c`, `src/clock.c` | Move history, the molecule preview and the level clock |
| `src/level*.c`, `src/theme*.c`, `src/playfield.c`, `src/tile.c` | Loading levels and themes, and the board model |

## Credits

Based on GNOME Atomix by Jens Finke, Guilherme de S. Pastore, Robert Roth,
Jakub Steiner and many contributors and translators. Licensed under the GNU
General Public License, version 2 or later.
