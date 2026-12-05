# NutriaBoot GUI (GuiPkg)

Small, reusable graphical UI toolkit for UEFI, touch first. No dependency on
HII or on any Setup code.

- Draws only through `EFI_GRAPHICS_OUTPUT_PROTOCOL.Blt` (works with
  `PixelBltOnly`) into a back buffer; flushes the changed region
- Screen rotation 0/90/180/270 (`PcdGuiRotation`) for drawing and input; rotated overlay surfaces and logical/physical rectangle helpers for input panels
- Anti-aliased rounded rectangles, circles, text from bitmap fonts generated
  at build-preparation time (`Tools/GenFont.py`, DejaVu Sans; optional
  Japanese build from BIZ UDPGothic, Morisawa, OFL, fetched by
  `Tools/fetch_fonts.sh`; licenses in `Fonts/`)
- Input: absolute pointer (touch), simple pointer (mouse, with cursor) and
  keyboard. Pointer state is sampled every 10 ms into a queue so quick taps
  are not lost while painting
- Keyboard only works too (desktops without touch or mouse): Tab /
  Shift+Tab walk the controls, arrows move inside lists and to the nearest
  control in that direction (dialog buttons, keypad, spinners), Enter /
  Space activate, Esc cancels; the focused control is highlighted
- Widgets: containers, labels, buttons, drag-scrolling list, settings rows
  (toggle switch, choice, numeric, text, password, ordered list, date, time,
  link, action, heading); modal dialogs (message, choice, text with the
  on-screen input panel, numeric keypad, reorder, date/time spinners)
- `GUI_INPUT_PANEL_PROTOCOL`: contract with an on-screen keyboard (e.g.
  edk2-virtual-keyboard) for showing it, sharing touch input and keeping
  application drawing out of its area

## Sample and tests

`Application/GuiSample` is a Surface-like settings screen.
`tests/m5_gui_sample.py` drives it in QEMU with touch only (virtio-tablet);
the test build (`-D GUI_TEST=TRUE`) logs widget rectangles on the debug port.

## License

BSD-2-Clause-Patent (code). Font data: see `GuiPkg/Fonts/`.
