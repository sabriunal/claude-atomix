# Atomix (GTK 4)

**WARNING: Do not publish!**

> This is 100% (Claude Code) port of GNOME Atomix. Not intended to be published on any software store. 

![Screenshot](https://raw.githubusercontent.com/sabriunal/claude-atomix/735fcd3dc4198d1925b3c5f514d60e9eacdfa3b3/data/screenshot.png)

---

An unofficial GTK 4 and libadwaita port of GNOME Atomix, a puzzle game in
which you build molecules out of single atoms. Once you push an atom in a
direction, it keeps moving until it hits a wall or another atom.

Application ID: `io.github.sabriunal.claude-atomix`

This port is not affiliated with the GNOME project and is maintained
separately from the upstream repository.

## Building

With Flatpak:

    flatpak run org.flatpak.Builder --user --install --force-clean build-dir io.github.sabriunal.claude-atomix.yaml
    flatpak run io.github.sabriunal.claude-atomix

With Meson (requires GTK ≥ 4.18, libadwaita ≥ 1.8, gdk-pixbuf, libgee and
Vala; libgnome-games-support is bundled as a subproject):

    meson setup _build
    meson compile -C _build
    meson test -C _build

## Credits

Based on GNOME Atomix by Jens Finke, Guilherme de S. Pastore, Robert Roth,
Jakub Steiner and many contributors and translators. Licensed under the GNU
General Public License, version 2 or later.
