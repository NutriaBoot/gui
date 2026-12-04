/** @file
  GuiFontLib instance: Latin (DejaVu Sans) + Japanese subset (Droid Sans
  Fallback) 16/20/28 px.

  Copyright (c) 2026, edk2-gui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Library/GuiLib.h>

extern CONST GUI_FONT  gLatinJa16;
extern CONST GUI_FONT  gLatinJa20;
extern CONST GUI_FONT  gLatinJa28;

CONST GUI_FONT *
EFIAPI
GuiFontGet (
  IN GUI_FONT_ID  Id
  )
{
  switch (Id) {
    case GuiFontSmall: return &gLatinJa16;
    case GuiFontLarge: return &gLatinJa28;
    default:           return &gLatinJa20;
  }
}
