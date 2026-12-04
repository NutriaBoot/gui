/** @file
  GuiLib internal declarations.

  Copyright (c) 2026, edk2-gui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef GUI_INTERNAL_H_
#define GUI_INTERNAL_H_

#include <Library/GuiLib.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Library/PrintLib.h>
#include <Library/DebugLib.h>
#include <Library/PcdLib.h>

#define GUI_MIN(a, b)  (((a) < (b)) ? (a) : (b))
#define GUI_MAX(a, b)  (((a) > (b)) ? (a) : (b))

extern CONST GUI_WIDGET_CLASS  gGuiContainerClass;
extern CONST GUI_WIDGET_CLASS  gGuiLabelClass;
extern CONST GUI_WIDGET_CLASS  gGuiButtonClass;
extern CONST GUI_WIDGET_CLASS  gGuiSpacerClass;
extern CONST GUI_WIDGET_CLASS  gGuiListClass;
extern CONST GUI_WIDGET_CLASS  gGuiRowClass;

typedef struct {
  GUI_WIDGET         Base;
  GUI_LABEL_STYLE    Style;
} GUI_LABEL;

typedef struct {
  GUI_WIDGET          Base;
  GUI_BUTTON_STYLE    Style;
} GUI_BUTTON;

/// Front buffer: what the screen shows (logical layout).
typedef struct {
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL    *Front;
} GUI_PRIVATE;

GUI_RECT GuiIntersect (IN GUI_RECT A, IN GUI_RECT B);
BOOLEAN  GuiInRect (IN GUI_RECT R, IN INT32 X, IN INT32 Y);
CHAR16  *GuiStrDup (IN CONST CHAR16 *S);
CHAR16 **GuiStrArrayDup (IN UINTN Count, IN CONST CHAR16 **Src);
VOID     GuiStrArrayFree (IN UINTN Count, IN CHAR16 **Arr);
VOID     GuiPaintBase (IN GUI_SCREEN *S);
/** Read pending pointer/keyboard input; returns TRUE and *E when an event is available. */
BOOLEAN  GuiPollInput (IN GUI_SCREEN *S, OUT GUI_EVENT *E);
/** Wait until input may be available or TimeoutMs elapsed (0 = forever). */
EFI_STATUS GuiWaitInput (IN GUI_SCREEN *S, IN UINTN TimeoutMs);
/** Deliver a pointer/key event to the tree rooted at Root (modal aware). */
VOID     GuiDeliver (IN GUI_SCREEN *S, IN GUI_WIDGET *Root, IN GUI_EVENT *E);
VOID     GuiPanelSync (IN GUI_SCREEN *S);
VOID     GuiLogLayout (IN GUI_SCREEN *S, IN GUI_WIDGET *Root);
VOID     GuiStopSampling (VOID);

#endif
