# ControlEditor

Make your own control look for Haiku, RenkuOS and V\OS without touching core system libraries: colors,
shapes, gradients, shadows, check and radio marks, arrows, buttons, scroll bars and small animations.
Start from a template, see it in the preview, save it as a mockup (Delete removes the one chosen) and apply it when you like it.
"Export..." writes the look you see to a file to pass on; "Import..." adds such a file to your mockups.
"Compare..." opens a second preview beside it: what is applied now, a template or a saved mockup.
Buttons, text fields and pop-up menus can have a border 1 to 3 pixels wide.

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

## State (2026-12-31)
The Haiku packages are built on R1/beta6 and need hrev59866 (Beta 6) or newer, 64 or 32 bit. Apply and
Revert are tested on Beta 6 in virtual machines and on a real 32 bit Haiku PC (0.1.5); RenkuOS and V\OS
were tested with apply and revert too (V\OS in a virtual machine). RenkuOS switches the look in running
programs too (Tracker and Deskbar included); Haiku and V\OS only in programs started afterwards. The
add-on stays mapped in such programs after revert, unused. On 32 bit Haiku, programs built with the newer
compiler (x86) keep the stock look. Not covered: fonts, window decorators, icons, wallpaper.

## Animations and your own marks
- Per theme (`animations` bits): marks draw in, buttons fade on hover, default button pulses, progress
  bars move, ripple when pressed, end caps glow on hover, tab line slides, default button glints, check
  marks bounce, menu highlight fades in. Templates turn on the first two; Blank Slate and the Dan0 ones none.
  "Play animations" shows them in the preview.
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
- "Button end caps" puts the accent at the ends of buttons: which ends, shaded or flat, and "Draw..." for
  their own color and shape (`button.caps...`).
- "Buttons and scroll bars..." has Flat, Pill and Glossy styles for each (`button.style`, `scroll.style`),
  the thumb's thickness (`thumb.fill`),
  the colors of the button face and text, scroll thumb, track and grip (`thumb.grip.color`), grids to paint light and dark bands, top to bottom (`shade`) and left to right over it (`shade.across`), nine each from -4 to 4,
  and two drawings: a button corner, mirrored to all four (`button.corner`), and a grip on the scroll thumb
  (`thumb.grip`).
- The "Draw..." windows for check mark, radio mark, arrows and scroll bar arrows also set their color
  (`check.color`, `radio.color`, `arrow.color`, `scroll.color`); "Theme color" goes back to the theme's.
  "Own shadow" gives that mark a shadow of its own strength (`check.shadow` and so on; -1 follows
  "Shadows").
- Only one editor runs at a time.
- "Shadows" (`shadow` 0..1, off in the templates): under buttons, menu fields, marks, arrows and
  chevrons, radio dots, scroll and slider thumbs and the thumb grip,
  inside the top of text fields. Tested applied in a V\OS VM; on Haiku and RenkuOS built and rendered only.

## License
MIT, see `LICENSE`.
