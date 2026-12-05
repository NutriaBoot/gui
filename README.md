# NutriaBoot GUI

<img src="docs/images/logo.svg" width="96" alt="NutriaBoot logo">

GuiPkg is a graphical user interface library for UEFI applications and
drivers, made for touch screens. It does not depend on HII or on the
NutriaBoot setup code. [NutriaBoot Setup](https://github.com/NutriaBoot/setup)
uses it for its tablet build.

## Screenshots

The GuiPkg sample application with a choice dialog.

![Sample application](docs/images/sample.png)

## Overview

Drawing goes through `EFI_GRAPHICS_OUTPUT_PROTOCOL.Blt` into a back buffer,
and only the changed region is copied to the screen, so displays that only
support `PixelBltOnly` work. The screen can be rotated by 0, 90, 180 or 270
degrees (`PcdGuiRotation`); drawing and input follow the rotation.

Input comes from absolute pointers (touch), simple pointers (mouse, with a
cursor) and the keyboard. Pointer state is sampled every 10 ms, so short
taps are not lost while the screen is being drawn. Everything can also be
operated with the keyboard alone: Tab and Shift+Tab move between controls,
arrow keys move within lists and to the nearest control, Enter or Space
activates, Esc cancels.

Widgets: containers, labels, buttons, a scrolling list and setting rows
(switch, choice, number, text, password, ordered list, date, time, link,
action, heading). Dialogs: message, choice, text input, numeric keypad,
reordering, date and time.

Text is drawn from bitmap fonts generated before the build by
`GuiPkg/Tools/GenFont.py`: DejaVu Sans for Latin text, and BIZ UDPGothic
for Japanese builds (fetched by `GuiPkg/Tools/fetch_fonts.sh`). The
generated fonts are in the repository; font licenses are in `GuiPkg/Fonts`.

`GUI_INPUT_PANEL_PROTOCOL` connects applications with an on-screen keyboard,
such as [NutriaBoot vkbd](https://github.com/NutriaBoot/vkbd): the
application shows and hides the keyboard, passes touch input to it and keeps
its own drawing out of the keyboard area.

The public interface is `GuiPkg/Include/Library/GuiLib.h`.

## Building

GuiPkg builds with the scripts of NutriaBoot Setup. With the `edk2-setup`
checkout next to this one (see its README):

    ../edk2-setup/scripts/build.sh GuiPkg/GuiPkg.dsc X64 DEBUG

This builds the sample application `GuiPkg/Application/GuiSample`, a
settings screen, to `../workspace/Build/GuiPkg/DEBUG_GCC/X64/GuiSample.efi`.
Add `-D GUI_TEST=TRUE` for the build used by the tests, which logs widget
positions on the debug port.

## Testing

`tests/m5_gui_sample.py` runs the sample in QEMU and operates it by touch
only (virtio-tablet). It uses the QEMU harness in `edk2-setup/scripts`:

    python3 tests/m5_gui_sample.py <ovmf firmware directory> <GuiSample.efi>

## License

BSD-2-Clause-Patent. See [License.txt](License.txt). The fonts have their own
licenses, in `GuiPkg/Fonts`.
