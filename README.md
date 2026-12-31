# ControlEditor

Make your own control look for Haiku, RenkuOS and V\OS without touching core system libraries: colors,
shapes, gradients, shadows, check and radio marks, arrows, buttons, scroll bars and small animations.
Start from a template, see it in the preview, save it as a mockup and apply it when you like it.

## Install
Use the Ablyss Package Manager, or take the package for your system from the releases:
`controleditor-*-x86_64.hpkg` for 64 bit Haiku, `controleditor-*-x86_gcc2.hpkg` for 32 bit Haiku,
`controleditor_renku-*.hpkg` for RenkuOS,
`controleditor_*.deb` for V\OS. Press Revert in ControlEditor before uninstalling it.

## Build
One build per OS, made on that OS (the look subclasses the private `HaikuControlLook`).

    make                                   # Haiku, RenkuOS
    make VOS=/path/to/headers-parent VOS_FLAGS="$(pkg-config --cflags vos, without /private)"   # V\OS

For V\OS, `VOS` is a folder that holds `headers/private` from the Vitruvian source tree.

`out/ControlEditor` is the editor; `out/ControlEditorLook` is the add-on and must stay beside it.

## Packages
    make hpkg      # Haiku: out/controleditor-<version>-<arch>.hpkg, RenkuOS: out/controleditor_renku-...
    make deb       # V\OS (with the same VOS= settings as above): out/controleditor_<version>_amd64.deb

The version is in `VERSION`. A package only fits the system it was built on. The hpkg asks for that
`haiku` revision or newer, so the Haiku one does not install on an older system; do not put the
RenkuOS one (`controleditor_renku`) on Haiku or the other way round. Install: copy the hpkg to `~/config/packages`, or
`sudo vos-bundle install ./controleditor_*.deb` on V\OS. Press Revert before uninstalling: the
applied add-on is a copy in your settings and stays otherwise.

## Command line
    ControlEditor --apply "Slate Panel"    # a template name or a theme file
    ControlEditor --revert                 # put back what was there before the first apply
    ControlEditor --render "Quiet Paper" preview.png

## What Apply changes
- copies the add-on to `~/config/non-packaged/add-ons/control_look/` (V\OS: `~/config/add-ons/control_look/`)
- writes `~/config/settings/ControlEditor/active.theme` and `snapshot` (the earlier control look and colors)
- sets the system UI colors and the control look

If the desktop is unusable: create `~/config/settings/ControlEditor/off` or delete the add-on file.

## State (2026-12-30)
Builds on Haiku hrev60531, RenkuOS 4859 and V\OS. Apply and revert tested on all three (V\OS in a test VM).
RenkuOS switches the look in running programs too (Tracker and Deskbar included); Haiku and V\OS only in
programs started afterwards. The add-on stays mapped in such programs after revert, unused.
The button and scroll bar styles, drawings and colors of 0.1.5 are tested in a V\OS VM only; on Haiku
and RenkuOS they are built, not yet tried. The 32 bit (gcc2) build is tested on a real 32 bit Haiku PC;
programs built with the newer compiler there (x86) are not covered by it. Not covered: fonts, window decorators, icons, wallpaper.

## Animations and your own marks
- Per theme (`animations` bits): marks draw in, buttons fade on hover, default button pulses, progress
  bars move. Templates turn on the first two; Blank Slate none. "Play animations" shows them in the preview.
- They redraw by counted BMessageRunner messages (`src/Motion.cpp`), so they stop by themselves. Pulse and
  stripes only move in the active window. Measured in a V\OS VM without GPU acceleration, both running:
  program about 0.6% of a CPU, app_server about 2% above idle; minimized: nothing.
  On Haiku hrev60531: program about 1.2%, app_server about 2% above the minimized figure. Not measured on RenkuOS.
- "Draw..." beside Check mark / Radio mark opens a grid: up to 32 points, as lines or filled shapes
  (`check.mark`, `radio.mark` in the theme file). The dashed 12x12 square is the box; points may lie up to
  6 squares outside. A real check box's view starts at the box's left edge and 2 px above it, so there is
  room above only a little, up and right the most, and none on the left. Menu check marks stay stock.
- "Draw..." beside Arrows uses the same grid (`arrow.mark`, `arrow.filled`, `arrow.style 2`). Draw the
  arrow pointing up; it is turned for the other directions. Pop-up fields, submenus and scroll bars use it.
- "Draw..." beside "Show scroll bar arrows" gives scroll bars their own arrow (`scroll.mark`,
  `scroll.filled`). Empty (or cleared), they use the other arrows.
- "Buttons and scroll bars..." has Flat, Pill and Glossy styles for each (`button.style`, `scroll.style`),
  the thumb's thickness (`thumb.fill`),
  the colors of the button face and text, scroll thumb, track and grip (`thumb.grip.color`), a grid to paint light and dark bands (`shade`, nine from -4 to 4),
  and two drawings: a button corner, mirrored to all four (`button.corner`), and a grip on the scroll thumb
  (`thumb.grip`).
- "Shadows" (`shadow` 0..1, off in the templates): under buttons, menu fields, marks and slider thumbs,
  inside the top of text fields. Tested applied in a V\OS VM; on Haiku and RenkuOS built and rendered only.

## License
MIT, see `LICENSE`.
