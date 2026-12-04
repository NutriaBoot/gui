/** @file
  GuiFontLib instance: Latin (DejaVu Sans) 16/20/28 px.

  Copyright (c) 2026, edk2-gui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Library/GuiLib.h>

extern CONST GUI_FONT  gLatin16;
extern CONST GUI_FONT  gLatin20;
extern CONST GUI_FONT  gLatin28;

CONST GUI_FONT *
EFIAPI
GuiFontGet (
  IN GUI_FONT_ID  Id
  )
{
  switch (Id) {
    case GuiFontSmall: return &gLatin16;
    case GuiFontLarge: return &gLatin28;
    default:           return &gLatin20;
  }
}
