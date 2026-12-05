/** @file
  GuiLib widgets: container, label, button, spacer, scrolling list, settings row.

  Copyright (c) 2026, edk2-gui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "GuiInternal.h"

#define COL(S, Id)  ((S)->Theme.Color[(Id)])

//
// ------------------------------------------------------------- container
//
STATIC
VOID
ContainerMeasure (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  GUI_CONTAINER  *C;
  GUI_WIDGET     *Ch;
  INT32          Cw;
  INT32          Chh;
  INT32          N;

  C   = (GUI_CONTAINER *)W;
  *Pw = 0;
  *Ph = 0;
  N   = 0;
  for (Ch = W->Child; Ch != NULL; Ch = Ch->Next) {
    if ((Ch->Flags & GUI_WF_HIDDEN) != 0) {
      continue;
    }

    GuiMeasure (Ch, S, &Cw, &Chh);
    Cw  = GUI_MAX (Cw, 0);
    Chh = GUI_MAX (Chh, 0);
    if (C->Dir == GuiDirColumn) {
      *Pw  = GUI_MAX (*Pw, Cw);
      *Ph += Chh + ((N > 0) ? C->Gap : 0);
    } else {
      *Ph  = GUI_MAX (*Ph, Chh);
      *Pw += Cw + ((N > 0) ? C->Gap : 0);
    }

    N++;
  }

  *Pw += 2 * C->Pad;
  *Ph += 2 * C->Pad;
}

STATIC
VOID
ContainerLayout (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S
  )
{
  GUI_CONTAINER  *C;
  GUI_RECT       In;
  GUI_RECT       R;
  GUI_WIDGET     *Ch;
  INT32          Fixed;
  INT32          Weights;
  INT32          Count;
  INT32          Avail;
  INT32          Pos;
  INT32          Size;
  INT32          Cw;
  INT32          Chh;
  INT32          Left;
  INT32          Wsum;

  C    = (GUI_CONTAINER *)W;
  In   = W->Rect;
  In.X += C->Pad;
  In.Y += C->Pad;
  In.W -= 2 * C->Pad;
  In.H -= 2 * C->Pad;
  Fixed   = 0;
  Weights = 0;
  Count   = 0;
  for (Ch = W->Child; Ch != NULL; Ch = Ch->Next) {
    if ((Ch->Flags & GUI_WF_HIDDEN) != 0) {
      continue;
    }

    Count++;
    GuiMeasure (Ch, S, &Cw, &Chh);
    Size = (C->Dir == GuiDirColumn) ? Chh : Cw;
    if (Size == GUI_SIZE_FILL) {
      Weights += GUI_MAX (Ch->Weight, 1);
    } else {
      Fixed += Size;
    }
  }

  Avail = ((C->Dir == GuiDirColumn) ? In.H : In.W) - Fixed - C->Gap * GUI_MAX (Count - 1, 0);
  Avail = GUI_MAX (Avail, 0);
  Left  = Avail;
  Wsum  = Weights;
  Pos   = (C->Dir == GuiDirColumn) ? In.Y : In.X;
  for (Ch = W->Child; Ch != NULL; Ch = Ch->Next) {
    if ((Ch->Flags & GUI_WF_HIDDEN) != 0) {
      continue;
    }

    GuiMeasure (Ch, S, &Cw, &Chh);
    Size = (C->Dir == GuiDirColumn) ? Chh : Cw;
    if (Size == GUI_SIZE_FILL) {
      Size  = (Wsum <= GUI_MAX (Ch->Weight, 1)) ? Left : Avail * GUI_MAX (Ch->Weight, 1) / GUI_MAX (Weights, 1);
      Wsum -= GUI_MAX (Ch->Weight, 1);
      Left -= Size;
    }

    if (C->Dir == GuiDirColumn) {
      R.X = In.X;
      R.W = In.W;
      R.Y = Pos;
      R.H = Size;
      if ((Cw > 0) && (Cw != GUI_SIZE_FILL) && (Ch->PrefW > 0)) {
        R.W = GUI_MIN (Cw, In.W);   // fixed width: keep, left aligned
      }
    } else {
      R.Y = In.Y;
      R.H = In.H;
      R.X = Pos;
      R.W = Size;
      if ((Chh > 0) && (Chh != GUI_SIZE_FILL) && (Ch->PrefH > 0)) {
        R.H = GUI_MIN (Chh, In.H);
        R.Y = In.Y + (In.H - R.H) / 2;   // fixed height: center
      }
    }

    GuiLayoutTree (Ch, S, R);
    Pos += Size + C->Gap;
  }
}

STATIC
VOID
ContainerPaint (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S
  )
{
  GUI_CONTAINER  *C;
  GUI_WIDGET     *Ch;

  C = (GUI_CONTAINER *)W;
  if (C->Fill != 0) {
    GuiFillRect (S, W->Rect, C->Fill);
  }

  for (Ch = W->Child; Ch != NULL; Ch = Ch->Next) {
    GuiPaintTree (Ch, S);
  }
}

CONST GUI_WIDGET_CLASS  gGuiContainerClass = {
  "Container", sizeof (GUI_CONTAINER), ContainerMeasure, ContainerLayout, ContainerPaint, NULL, NULL
};

GUI_WIDGET *
EFIAPI
GuiContainerNew (
  IN GUI_DIRECTION  Dir,
  IN INT32          Gap,
  IN INT32          Pad,
  IN GUI_COLOR      Fill
  )
{
  GUI_CONTAINER  *C;

  C = (GUI_CONTAINER *)GuiWidgetNew (&gGuiContainerClass);
  if (C != NULL) {
    C->Dir  = Dir;
    C->Gap  = Gap;
    C->Pad  = Pad;
    C->Fill = Fill;
  }

  return &C->Base;
}

//
// ------------------------------------------------------------- label
//
STATIC
GUI_FONT_ID
LabelFont (
  IN GUI_LABEL_STYLE  St
  )
{
  switch (St) {
    case GuiLabelTitle:   return GuiFontLarge;
    case GuiLabelSmall:   return GuiFontSmall;
    default:              return GuiFontNormal;
  }
}

STATIC
VOID
LabelMeasure (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  GUI_LABEL  *L;
  GUI_RECT   R;
  UINTN      Lines;

  L   = (GUI_LABEL *)W;
  *Pw = GuiTextWidth (LabelFont (L->Style), W->Text);
  *Ph = GuiTextHeight (LabelFont (L->Style));
  if ((W->PrefW > 0) && (W->Text != NULL)) {
    R.X   = 0;
    R.Y   = 0;
    R.W   = W->PrefW;
    R.H   = 0x7FFF;
    Lines = GuiDrawWrapped (S, R, LabelFont (L->Style), W->Text, 0, FALSE);
    *Ph   = (INT32)GUI_MAX (Lines, 1) * GuiTextHeight (LabelFont (L->Style));
  }
}

STATIC
VOID
LabelPaint (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S
  )
{
  GUI_LABEL  *L;
  GUI_COLOR  C;
  INT32      H;
  GUI_FONT_ID F;

  L = (GUI_LABEL *)W;
  if (W->Text == NULL) {
    return;
  }

  F = LabelFont (L->Style);
  C = ((W->Flags & GUI_WF_ERROR) != 0) ? COL (S, GuiColError) :
      ((L->Style == GuiLabelDim) || (L->Style == GuiLabelSmall) || ((W->Flags & GUI_WF_DISABLED) != 0)) ? COL (S, GuiColTextDim) :
      (L->Style == GuiLabelHeading) ? COL (S, GuiColAccent) : COL (S, GuiColText);
  if (W->UserData != NULL) {
    C = (GUI_COLOR)(UINTN)W->UserData;    // explicit color
  }

  H = GuiTextHeight (F);
  if ((GuiTextWidth (F, W->Text) <= W->Rect.W) || (W->Rect.H < 2 * H)) {
    INT32  X = W->Rect.X;
    if ((W->Flags & GUI_WF_CENTER) != 0) {
      X += GUI_MAX ((W->Rect.W - GuiTextWidth (F, W->Text)) / 2, 0);
    }

    GuiDrawText (S, X, W->Rect.Y + (W->Rect.H - H) / 2, W->Rect.W, F, W->Text, C);
  } else {
    GuiDrawWrapped (S, W->Rect, F, W->Text, C, TRUE);
  }
}

CONST GUI_WIDGET_CLASS  gGuiLabelClass = {
  "Label", sizeof (GUI_LABEL), LabelMeasure, NULL, LabelPaint, NULL, NULL
};

GUI_WIDGET *
EFIAPI
GuiLabelNew (
  IN CONST CHAR16     *Text,
  IN GUI_LABEL_STYLE  Style
  )
{
  GUI_LABEL  *L;

  L = (GUI_LABEL *)GuiWidgetNew (&gGuiLabelClass);
  if (L != NULL) {
    L->Style = Style;
    GuiSetText (&L->Base, Text);
  }

  return &L->Base;
}

//
// ------------------------------------------------------------- spacer
//
STATIC
VOID
SpacerMeasure (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  *Pw = 0;
  *Ph = 0;
}

CONST GUI_WIDGET_CLASS  gGuiSpacerClass = {
  "Spacer", sizeof (GUI_WIDGET), SpacerMeasure, NULL, NULL, NULL, NULL
};

GUI_WIDGET *
EFIAPI
GuiSpacerNew (
  IN INT32  W,
  IN INT32  H
  )
{
  GUI_WIDGET  *Sp;

  Sp = GuiWidgetNew (&gGuiSpacerClass);
  if (Sp != NULL) {
    Sp->PrefW = W;
    Sp->PrefH = H;
  }

  return Sp;
}

//
// ------------------------------------------------------------- button
//
STATIC
VOID
ButtonMeasure (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  *Pw = GuiTextWidth (GuiFontNormal, W->Text) + 48;
  *Ph = S->Theme.ButtonHeight;
}

/**
  Thick anti-aliased line: round stamps along the segment.
**/
STATIC
VOID
ThickLine (
  IN GUI_SCREEN  *S,
  IN INT32       X0,
  IN INT32       Y0,
  IN INT32       X1,
  IN INT32       Y1,
  IN INT32       Radius,
  IN GUI_COLOR   C
  )
{
  INT32  Dx;
  INT32  Dy;
  INT32  N;
  INT32  I;

  Dx = X1 - X0;
  Dy = Y1 - Y0;
  N  = GUI_MAX ((Dx < 0) ? -Dx : Dx, (Dy < 0) ? -Dy : Dy);
  for (I = 0; I <= N; I++) {
    GuiFillCircle (S, X0 + ((N == 0) ? 0 : Dx * I / N), Y0 + ((N == 0) ? 0 : Dy * I / N), Radius, C);
  }
}

/**
  Drawn chevron (instead of a font glyph): Dir 0 up, 1 down, 2 right.
**/
STATIC
VOID
DrawChevron (
  IN GUI_SCREEN  *S,
  IN INT32       Cx,
  IN INT32       Cy,
  IN INT32       Half,
  IN UINTN       Dir,
  IN GUI_COLOR   C
  )
{
  INT32  H2;

  H2 = Half / 2;
  switch (Dir) {
    case 0:
      ThickLine (S, Cx - Half, Cy + H2, Cx, Cy - H2, 1, C);
      ThickLine (S, Cx, Cy - H2, Cx + Half, Cy + H2, 1, C);
      break;
    case 1:
      ThickLine (S, Cx - Half, Cy - H2, Cx, Cy + H2, 1, C);
      ThickLine (S, Cx, Cy + H2, Cx + Half, Cy - H2, 1, C);
      break;
    default:
      ThickLine (S, Cx - H2, Cy - Half, Cx + H2, Cy, 1, C);
      ThickLine (S, Cx + H2, Cy, Cx - H2, Cy + Half, 1, C);
      break;
  }
}

STATIC
VOID
BackButtonPaint (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S,
  IN BOOLEAN     Pressed,
  IN BOOLEAN     Focused
  )
{
  INT32      X0;
  INT32      Cy;
  INT32      Len;
  INT32      Wing;
  GUI_RECT   F;

  // Plain arrow with the weight of the title text, its tip on the left edge
  // of the box (the box is the touch target; it is drawn only when pressed
  // or focused, with the same shapes as the other buttons).
  if (Pressed) {
    GuiFillRoundRect (S, W->Rect, S->Theme.Radius, COL (S, GuiColRowPressed));
  }

  if (Focused) {
    F.X = W->Rect.X - 3;
    F.Y = W->Rect.Y - 3;
    F.W = W->Rect.W + 6;
    F.H = W->Rect.H + 6;
    GuiStrokeRoundRect (S, F, S->Theme.Radius + 3, 2, COL (S, GuiColText));
  }

  Len  = 22;
  Wing = 8;
  X0   = W->Rect.X + 8;
  Cy   = W->Rect.Y + W->Rect.H / 2;
  ThickLine (S, X0, Cy, X0 + Len, Cy, 1, COL (S, GuiColText));
  ThickLine (S, X0, Cy, X0 + Wing, Cy - Wing, 1, COL (S, GuiColText));
  ThickLine (S, X0, Cy, X0 + Wing, Cy + Wing, 1, COL (S, GuiColText));
}

STATIC
VOID
ButtonPaint (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S
  )
{
  GUI_BUTTON  *B;
  BOOLEAN     Pressed;
  BOOLEAN     Focused;
  BOOLEAN     Disabled;
  GUI_COLOR   Fg;
  GUI_RECT    R;
  INT32       Tw;
  INT32       Th;

  B        = (GUI_BUTTON *)W;
  Pressed  = (BOOLEAN)(S->Pressed == W && !S->Dragging);
  Focused  = (BOOLEAN)(S->Focus == W && S->KeyboardMode);
  Disabled = (BOOLEAN)((W->Flags & GUI_WF_DISABLED) != 0);
  R        = W->Rect;
  Th       = GuiTextHeight (GuiFontNormal);
  Tw       = GuiTextWidth (GuiFontNormal, W->Text);
  if (B->Style == GuiButtonBack) {
    BackButtonPaint (W, S, Pressed, Focused);
    return;
  }

  switch (B->Style) {
    case GuiButtonPrimary:
      GuiFillRoundRect (S, R, S->Theme.Radius, Disabled ? COL (S, GuiColToggleOff) : Pressed ? GUI_RGB (0x00, 0x4E, 0x92) : COL (S, GuiColAccent));
      Fg = COL (S, GuiColAccentText);
      break;
    case GuiButtonSecondary:
      GuiFillRoundRect (S, R, S->Theme.Radius, Pressed ? COL (S, GuiColRowPressed) : COL (S, GuiColRow));
      GuiStrokeRoundRect (S, R, S->Theme.Radius, 2, Disabled ? COL (S, GuiColToggleOff) : COL (S, GuiColAccent));
      Fg = Disabled ? COL (S, GuiColTextDim) : COL (S, GuiColAccent);
      break;
    case GuiButtonSidebar:
      if ((W->Flags & GUI_WF_SELECTED) != 0) {
        GuiFillRect (S, R, COL (S, GuiColSidebarSel));
        Fg = COL (S, GuiColSidebarSelText);
      } else {
        GuiFillRect (S, R, Pressed ? GUI_RGB (0x3A, 0x3A, 0x3A) : COL (S, GuiColSidebar));
        Fg = COL (S, GuiColSidebarText);
      }

      if (Focused) {
        GuiStrokeRoundRect (S, R, 0, 2, GUI_RGB (0xFF, 0xFF, 0xFF));
      }

      GuiDrawText (S, R.X + 28, R.Y + (R.H - Th) / 2, R.W - 40, GuiFontNormal, W->Text, Fg);
      return;
    default:
      if (Pressed) {
        GuiFillRoundRect (S, R, S->Theme.Radius, COL (S, GuiColRowPressed));
      }

      Fg = Disabled ? COL (S, GuiColTextDim) : COL (S, GuiColAccent);
      break;
  }

  if (Focused) {
    GUI_RECT  F;
    F.X = R.X - 3;
    F.Y = R.Y - 3;
    F.W = R.W + 6;
    F.H = R.H + 6;
    GuiStrokeRoundRect (S, F, S->Theme.Radius + 3, 2, COL (S, GuiColText));
  }

  // Up / down buttons (spinners, reorder) get drawn chevrons.
  if ((W->Text != NULL) && ((W->Text[0] == 0x25B2) || (W->Text[0] == 0x25BC)) && (W->Text[1] == 0)) {
    DrawChevron (S, R.X + R.W / 2, R.Y + R.H / 2, 8, (W->Text[0] == 0x25B2) ? 0 : 1, Fg);
    return;
  }

  GuiDrawText (S, R.X + GUI_MAX ((R.W - Tw) / 2, 8), R.Y + (R.H - Th) / 2, R.W - 16, GuiFontNormal, W->Text, Fg);
}

STATIC
BOOLEAN
ButtonEvent (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S,
  IN GUI_EVENT   *E
  )
{
  GUI_EVENT  A;

  if ((E->Type == GuiEvtKey) && (GuiKeyIs (&E->Key, SCAN_NULL, CHAR_CARRIAGE_RETURN) || GuiKeyIs (&E->Key, SCAN_NULL, L' '))) {
    ZeroMem (&A, sizeof (A));
    A.Type   = GuiEvtActivate;
    A.Source = W;
    GuiDispatch (S, W, &A);
    return TRUE;
  }

  if ((E->Type == GuiEvtActivate) && ((W->Flags & GUI_WF_DISABLED) != 0)) {
    return TRUE;    // swallow
  }

  return FALSE;
}

CONST GUI_WIDGET_CLASS  gGuiButtonClass = {
  "Button", sizeof (GUI_BUTTON), ButtonMeasure, NULL, ButtonPaint, ButtonEvent, NULL
};

GUI_WIDGET *
EFIAPI
GuiButtonNew (
  IN CONST CHAR16      *Text,
  IN GUI_BUTTON_STYLE  Style
  )
{
  GUI_BUTTON  *B;

  B = (GUI_BUTTON *)GuiWidgetNew (&gGuiButtonClass);
  if (B != NULL) {
    B->Style       = Style;
    B->Base.Flags |= GUI_WF_FOCUSABLE;
    GuiSetText (&B->Base, Text);
  }

  return &B->Base;
}

//
// ------------------------------------------------------------- list
//
STATIC
VOID
ListMeasure (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  GUI_WIDGET  *C;
  INT32       Cw;
  INT32       Ch;

  *Pw = GUI_SIZE_FILL;
  *Ph = 0;
  for (C = W->Child; C != NULL; C = C->Next) {
    if ((C->Flags & GUI_WF_HIDDEN) == 0) {
      GuiMeasure (C, S, &Cw, &Ch);
      *Ph += Ch;
    }
  }
}

STATIC
VOID
ListLayout (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S
  )
{
  GUI_LIST    *L;
  GUI_WIDGET  *C;
  GUI_RECT    R;
  INT32       Y;
  INT32       Cw;
  INT32       Ch;
  INT32       SelTop;
  INT32       SelH;
  INT32       LeadTop;

  L       = (GUI_LIST *)W;
  Y       = 0;
  SelTop  = -1;
  SelH    = 0;
  LeadTop = 0;
  for (C = W->Child; C != NULL; C = C->Next) {
    if ((C->Flags & GUI_WF_HIDDEN) != 0) {
      continue;
    }

    GuiMeasure (C, S, &Cw, &Ch);
    if (C == L->Sel) {
      SelTop = Y;
      SelH   = Ch;
    }

    Y += Ch;
    if ((SelTop < 0) && GuiIsFocusable (C)) {
      LeadTop = Y;            // what follows belongs to the next item (headings, panels)
    }
  }

  L->Content = Y;
  // Bring a keyboard selection into view (touch scrolling stays as dragged),
  // with the headings and panels just above it.
  if ((SelTop >= 0) && L->Reveal) {
    if (SelTop < L->Scroll) {
      L->Scroll = (SelTop + SelH - LeadTop <= W->Rect.H) ? LeadTop : SelTop;
    } else if (SelTop + SelH > L->Scroll + W->Rect.H) {
      L->Scroll = SelTop + SelH - W->Rect.H;
    }
  }

  L->Reveal = FALSE;

  L->Scroll = GUI_MAX (0, GUI_MIN (L->Scroll, GUI_MAX (0, L->Content - W->Rect.H)));
  Y         = W->Rect.Y - L->Scroll;
  for (C = W->Child; C != NULL; C = C->Next) {
    if ((C->Flags & GUI_WF_HIDDEN) != 0) {
      continue;
    }

    GuiMeasure (C, S, &Cw, &Ch);
    R.X = W->Rect.X;
    R.W = W->Rect.W - ((L->Content > W->Rect.H) ? 8 : 0);    // scrollbar gutter only when it scrolls
    R.Y = Y;
    R.H = Ch;
    GuiLayoutTree (C, S, R);
    Y += Ch;
  }
}

STATIC
VOID
ListPaint (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S
  )
{
  GUI_LIST    *L;
  GUI_WIDGET  *C;
  GUI_RECT    Bar;

  L = (GUI_LIST *)W;
  for (C = W->Child; C != NULL; C = C->Next) {
    if ((C->Rect.Y + C->Rect.H > W->Rect.Y) && (C->Rect.Y < W->Rect.Y + W->Rect.H)) {
      GuiPaintTree (C, S);
    }
  }

  if (L->Content > W->Rect.H) {
    Bar.W = 4;
    Bar.X = W->Rect.X + W->Rect.W - 6;
    Bar.H = GUI_MAX (24, W->Rect.H * W->Rect.H / L->Content);
    Bar.Y = W->Rect.Y + (W->Rect.H - Bar.H) * L->Scroll / GUI_MAX (L->Content - W->Rect.H, 1);
    GuiFillRoundRect (S, Bar, 2, COL (S, GuiColToggleOff));
  }
}

STATIC
GUI_WIDGET *
ListStep (
  IN GUI_WIDGET  *W,
  IN GUI_WIDGET  *From,
  IN INT32       Dir,
  IN INT32       Count
  )
{
  GUI_WIDGET  *C;
  GUI_WIDGET  *Best;
  GUI_WIDGET  *Prev;
  INT32       Moved;

  Best  = From;
  Moved = 0;
  if (Dir > 0) {
    for (C = (From != NULL) ? From->Next : W->Child; C != NULL && Moved < Count; C = C->Next) {
      if (GuiIsFocusable (C)) {
        Best = C;
        Moved++;
      }
    }
  } else {
    while (Moved < Count) {
      Prev = NULL;
      for (C = W->Child; C != NULL && C != Best; C = C->Next) {
        if (GuiIsFocusable (C)) {
          Prev = C;
        }
      }

      if (Prev == NULL) {
        break;
      }

      Best = Prev;
      Moved++;
    }
  }

  return Best;
}

STATIC
BOOLEAN
ListEvent (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S,
  IN GUI_EVENT   *E
  )
{
  GUI_LIST    *L;
  GUI_WIDGET  *N;
  INT32       Page;

  L = (GUI_LIST *)W;
  switch (E->Type) {
    case GuiEvtPointerDown:
      L->DragStartScroll = L->Scroll;
      return FALSE;
    case GuiEvtPointerMove:
      if (S->Dragging) {
        L->Scroll = L->DragStartScroll - (E->Y - S->DownY);
        L->Scroll = GUI_MAX (0, GUI_MIN (L->Scroll, GUI_MAX (0, L->Content - W->Rect.H)));
        return TRUE;
      }

      return FALSE;
    case GuiEvtKey:
      Page = GUI_MAX (W->Rect.H / GUI_MAX (S->Theme.RowHeight, 1) - 1, 1);
      N    = L->Sel;
      switch (E->Key.Key.ScanCode) {
        case SCAN_UP:        N = ListStep (W, L->Sel, -1, 1);
          break;
        case SCAN_DOWN:      N = ListStep (W, L->Sel, 1, 1);
          break;
        case SCAN_PAGE_UP:   N = ListStep (W, L->Sel, -1, Page);
          break;
        case SCAN_PAGE_DOWN: N = ListStep (W, L->Sel, 1, Page);
          break;
        case SCAN_HOME:      N = ListStep (W, NULL, 1, 1);
          L->Scroll = 0;
          break;
        case SCAN_END:       N = ListStep (W, NULL, 1, 0x7FFFFFFF);
          break;
        default:
          return FALSE;
      }

      // At the first / last row the arrow leaves the list (focus moves to
      // the nearest control above / below it).
      if (((E->Key.Key.ScanCode == SCAN_UP) || (E->Key.Key.ScanCode == SCAN_DOWN)) &&
          ((N == NULL) || (N == L->Sel)) && (L->Sel != NULL) && (S->Focus == L->Sel))
      {
        return FALSE;
      }

      if ((N != NULL) && (N != L->Sel)) {
        GuiListSelect (S, W, N);
      }

      return TRUE;
    default:
      return FALSE;
  }
}

CONST GUI_WIDGET_CLASS  gGuiListClass = {
  "List", sizeof (GUI_LIST), ListMeasure, ListLayout, ListPaint, ListEvent, NULL
};

GUI_WIDGET *
EFIAPI
GuiListNew (
  VOID
  )
{
  return GuiWidgetNew (&gGuiListClass);
}

VOID
EFIAPI
GuiListSelect (
  IN GUI_SCREEN  *S,
  IN GUI_WIDGET  *List,
  IN GUI_WIDGET  *Row OPTIONAL
  )
{
  GUI_LIST    *L;
  GUI_WIDGET  *C;
  INTN        I;

  L = (GUI_LIST *)List;
  if (Row == NULL) {
    Row = ListStep (List, NULL, 1, 1);
  }

  L->Sel    = Row;
  L->Reveal = TRUE;
  if ((Row != NULL) && (S != NULL)) {
    GuiSetFocus (S, Row);
    I = 0;
    for (C = List->Child; C != NULL && C != Row; C = C->Next) {
      I++;
    }

    GuiEmit (S, List, GuiEvtSelect, I);
  }
}

//
// ------------------------------------------------------------- row
//
CHAR16 *
EFIAPI
GuiRowValueText (
  IN GUI_ROW  *R
  )
{
  CHAR16  *B;
  UINTN   N;
  UINTN   I;

  if (R->ValueText != NULL) {
    return GuiStrDup (R->ValueText);
  }

  N = 256;
  B = AllocateZeroPool (N * sizeof (CHAR16));
  if (B == NULL) {
    return NULL;
  }

  switch (R->Kind) {
    case GuiRowChoice:
      StrCpyS (B, N, (R->ChoiceIndex < R->ChoiceCount) ? R->Choices[R->ChoiceIndex] : L"");
      break;
    case GuiRowNumeric:
      UnicodeSPrint (B, N * sizeof (CHAR16), R->Hex ? L"0x%lX" : L"%ld", R->Num);
      break;
    case GuiRowText:
      StrnCpyS (B, N, (R->Str != NULL) ? R->Str : L"", N - 1);
      break;
    case GuiRowOrdered:
      for (I = 0; I < R->ChoiceCount && R->Order != NULL; I++) {
        if (StrLen (B) + StrLen (R->Choices[R->Order[I]]) + 3 >= N) {
          break;
        }

        if (I > 0) {
          StrCatS (B, N, L", ");
        }

        StrCatS (B, N, R->Choices[R->Order[I]]);
      }

      break;
    case GuiRowDate:
      UnicodeSPrint (B, N * sizeof (CHAR16), L"%04d-%02d-%02d", R->Date[0], R->Date[1], R->Date[2]);
      break;
    case GuiRowTime:
      UnicodeSPrint (B, N * sizeof (CHAR16), L"%02d:%02d:%02d", R->Date[0], R->Date[1], R->Date[2]);
      break;
    default:
      break;
  }

  return B;
}

STATIC
VOID
RowMeasure (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  GUI_ROW  *R;

  R   = (GUI_ROW *)W;
  *Pw = GUI_SIZE_FILL;
  *Ph = (R->Kind == GuiRowHeading) ? S->Theme.RowHeight - 8 : S->Theme.RowHeight;
}

STATIC
VOID
DrawToggle (
  IN GUI_SCREEN  *S,
  IN INT32       Xr,
  IN INT32       Cy,
  IN BOOLEAN     On,
  IN BOOLEAN     Dim
  )
{
  GUI_RECT   T;
  GUI_COLOR  C;

  T.W = 52;
  T.H = 28;
  T.X = Xr - T.W;
  T.Y = Cy - T.H / 2;
  C   = Dim ? COL (S, GuiColToggleOff) : COL (S, GuiColToggleOn);
  if (On) {
    GuiFillRoundRect (S, T, 14, C);
    GuiFillCircle (S, T.X + T.W - 14, Cy, 9, COL (S, GuiColKnob));
  } else {
    GuiFillRoundRect (S, T, 14, COL (S, GuiColRow));
    GuiStrokeRoundRect (S, T, 14, 2, COL (S, GuiColToggleOff));
    GuiFillCircle (S, T.X + 14, Cy, 7, COL (S, GuiColToggleOff));
  }
}

STATIC
VOID
RowPaint (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S
  )
{
  GUI_ROW    *R;
  GUI_RECT   Rc;
  BOOLEAN    Pressed;
  BOOLEAN    Focused;
  BOOLEAN    Dim;
  GUI_COLOR  Fg;
  GUI_COLOR  Vc;
  INT32      Th;
  INT32      Cy;
  INT32      Xr;
  INT32      Vw;
  INT32      Pw;
  CHAR16     *V;

  R       = (GUI_ROW *)W;
  Rc      = W->Rect;
  Pressed = (BOOLEAN)(S->Pressed == W && !S->Dragging);
  Focused = (BOOLEAN)(S->Focus == W && S->KeyboardMode);
  Dim     = (BOOLEAN)((W->Flags & GUI_WF_DISABLED) != 0);
  Th      = GuiTextHeight (GuiFontNormal);
  Cy      = Rc.Y + Rc.H / 2;
  if (R->Kind == GuiRowHeading) {
    // Section heading: plain text colour (blue is kept for values and actions).
    GuiDrawText (S, Rc.X + 20, Rc.Y + Rc.H - Th - 6, Rc.W - 40, GuiFontNormal, W->Text, COL (S, GuiColText));
    return;
  }

  // A list marked GUI_WF_SELECTED (e.g. a reorder dialog) always shows which
  // row is selected, also for touch.
  if (!Focused && (W->Parent != NULL) && (W->Parent->Class == &gGuiListClass) &&
      ((W->Parent->Flags & GUI_WF_SELECTED) != 0) && (((GUI_LIST *)W->Parent)->Sel == W))
  {
    Focused = TRUE;
  }

  GuiFillRect (S, Rc, Pressed ? COL (S, GuiColRowPressed) : Focused ? COL (S, GuiColRowFocus) : COL (S, GuiColRow));
  GuiFillRect (S, (GUI_RECT) { Rc.X + 20, Rc.Y + Rc.H - 1, Rc.W - 40, 1 }, COL (S, GuiColDivider));

  Fg = Dim ? COL (S, GuiColTextDim) : (R->Kind == GuiRowAction) ? COL (S, GuiColAccent) : COL (S, GuiColText);
  Vc = Dim ? COL (S, GuiColTextDim) : COL (S, GuiColAccent);
  Xr = Rc.X + Rc.W - 20;

  // Value part (right aligned), measured first so the prompt can use the rest.
  Vw = 0;
  V  = NULL;
  switch (R->Kind) {
    case GuiRowToggle:
      DrawToggle (S, Xr, Cy, R->Bool, Dim);
      Vw = 60;
      if (R->ValueText != NULL) {
        Pw = GuiTextWidth (GuiFontNormal, R->ValueText);
        GuiDrawText (S, Xr - 64 - Pw, Cy - Th / 2, Pw, GuiFontNormal, R->ValueText, COL (S, GuiColTextDim));
        Vw += Pw + 8;
      }

      break;
    case GuiRowLink:
    case GuiRowPassword:
      DrawChevron (S, Xr - 4, Cy, 5, 2, COL (S, GuiColTextDim));
      Vw = 24;
      if (R->ValueText != NULL) {
        Pw = GUI_MIN (GuiTextWidth (GuiFontNormal, R->ValueText), Rc.W / 2);
        GuiDrawText (S, Xr - 24 - Pw, Cy - Th / 2, Pw, GuiFontNormal, R->ValueText, COL (S, GuiColTextDim));
        Vw += Pw + 8;
      }

      break;
    case GuiRowAction:
      break;
    default:
      V = GuiRowValueText (R);
      if ((V != NULL) && (*V != 0)) {
        Pw = GUI_MIN (GuiTextWidth (GuiFontNormal, V), Rc.W / 2);
        if ((R->Kind == GuiRowChoice) || (R->Kind == GuiRowOrdered)) {
          DrawChevron (S, Xr - 6, Cy, 5, (R->Kind == GuiRowChoice) ? 1 : 2, COL (S, GuiColTextDim));
          Xr -= 24;
        }

        GuiDrawText (S, Xr - Pw, Cy - Th / 2, Pw, GuiFontNormal, V, (R->Kind == GuiRowLabel) ? COL (S, GuiColTextDim) : Vc);
        Vw = Pw + ((Xr != Rc.X + Rc.W - 20) ? 24 : 0) + 12;
      }

      break;
  }

  if (V != NULL) {
    FreePool (V);
  }

  if ((R->Note != NULL) && (*R->Note != 0)) {
    // Prompt and a small second line, centred together.
    INT32  Ts  = GuiTextHeight (GuiFontSmall);
    INT32  Top = Cy - (Th + 2 + Ts) / 2;
    GuiDrawText (S, Rc.X + 20, Top, Rc.W - 40 - Vw - 12, GuiFontNormal, W->Text, Fg);
    GuiDrawText (S, Rc.X + 20, Top + Th + 2, Rc.W - 40 - Vw - 12, GuiFontSmall, R->Note, COL (S, GuiColTextDim));
    return;
  }

  GuiDrawText (S, Rc.X + 20, Cy - Th / 2, Rc.W - 40 - Vw - 12, GuiFontNormal, W->Text, Fg);
}

STATIC
VOID
RowChanged (
  IN GUI_SCREEN  *S,
  IN GUI_ROW     *R
  )
{
  GuiEmit (S, &R->Base, GuiEvtChange, 0);
}

STATIC
BOOLEAN
RowDefault (
  IN GUI_SCREEN  *S,
  IN GUI_ROW     *R
  )
{
  UINTN   I;
  INT64   N;
  CHAR16  *Str;
  UINTN   *Ord;

  switch (R->Kind) {
    case GuiRowToggle:
      R->Bool = (BOOLEAN) !R->Bool;
      RowChanged (S, R);
      return TRUE;
    case GuiRowChoice:
      I = R->ChoiceIndex;
      if (GuiChooseDialog (S, R->Base.Text, R->ChoiceCount, (CONST CHAR16 **)R->Choices, &I) && (I != R->ChoiceIndex)) {
        R->ChoiceIndex = I;
        RowChanged (S, R);
      }

      return TRUE;
    case GuiRowNumeric:
      N = R->Num;
      if (GuiNumberDialog (S, R->Base.Text, R->Min, R->Max, R->Step, R->Hex, &N) && (N != R->Num)) {
        R->Num = N;
        RowChanged (S, R);
      }

      return TRUE;
    case GuiRowText:
    case GuiRowPassword:
      if (GuiInputDialog (S, R->Base.Text, (R->Kind == GuiRowText) ? R->Str : L"", R->MinLen, R->MaxLen, (BOOLEAN)(R->Kind == GuiRowPassword), &Str)) {
        if (R->Str != NULL) {
          ZeroMem (R->Str, StrSize (R->Str));
          FreePool (R->Str);
        }

        R->Str = Str;
        RowChanged (S, R);
      }

      return TRUE;
    case GuiRowOrdered:
      Ord = AllocateCopyPool (R->ChoiceCount * sizeof (UINTN), R->Order);
      if ((Ord != NULL) && GuiOrderDialog (S, R->Base.Text, R->ChoiceCount, (CONST CHAR16 **)R->Choices, Ord) &&
          (CompareMem (Ord, R->Order, R->ChoiceCount * sizeof (UINTN)) != 0))
      {
        CopyMem (R->Order, Ord, R->ChoiceCount * sizeof (UINTN));
        RowChanged (S, R);
      }

      if (Ord != NULL) {
        FreePool (Ord);
      }

      return TRUE;
    case GuiRowDate:
    case GuiRowTime:
      {
        UINT16  V[3];
        CopyMem (V, R->Date, sizeof (V));
        if (GuiDateTimeDialog (S, R->Base.Text, (BOOLEAN)(R->Kind == GuiRowTime), V) && (CompareMem (V, R->Date, sizeof (V)) != 0)) {
          CopyMem (R->Date, V, sizeof (V));
          RowChanged (S, R);
        }
      }

      return TRUE;
    default:
      return FALSE;
  }
}

STATIC
BOOLEAN
RowEvent (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S,
  IN GUI_EVENT   *E
  )
{
  GUI_ROW  *R;
  CHAR16   Ch;
  BOOLEAN  Plus;
  BOOLEAN  Minus;

  R = (GUI_ROW *)W;
  if (E->Type == GuiEvtKey) {
    Ch = (E->Key.Key.ScanCode == SCAN_NULL) ? E->Key.Key.UnicodeChar : 0;
    if (Ch == CHAR_CARRIAGE_RETURN) {
      GUI_EVENT  A;
      ZeroMem (&A, sizeof (A));
      A.Type   = GuiEvtActivate;
      A.Source = W;
      return RowEvent (W, S, &A);
    }

    if ((W->Flags & GUI_WF_DISABLED) != 0) {
      return FALSE;
    }

    Plus  = (BOOLEAN)(Ch == L'+' || Ch == L'=');
    Minus = (BOOLEAN)(Ch == L'-' || Ch == L'_');
    if ((R->Kind == GuiRowToggle) && (Plus || Minus || (Ch == L' '))) {
      R->Bool = (BOOLEAN) !R->Bool;
      RowChanged (S, R);
      return TRUE;
    }

    if ((R->Kind == GuiRowChoice) && (Plus || Minus) && (R->ChoiceCount > 0)) {
      R->ChoiceIndex = Minus ? ((R->ChoiceIndex == 0) ? R->ChoiceCount - 1 : R->ChoiceIndex - 1) : (R->ChoiceIndex + 1) % R->ChoiceCount;
      RowChanged (S, R);
      return TRUE;
    }

    if ((R->Kind == GuiRowNumeric) && (Plus || Minus)) {
      R->Num = Plus ? ((R->Num > R->Max - R->Step) ? R->Max : R->Num + R->Step) : ((R->Num < R->Min + R->Step) ? R->Min : R->Num - R->Step);
      RowChanged (S, R);
      return TRUE;
    }

    return FALSE;
  }

  if (E->Type == GuiEvtActivate) {
    // The application sees the tap first; otherwise the row edits itself.
    if (GuiEmit (S, W, GuiEvtActivate, 0)) {
      return TRUE;
    }

    if ((W->Flags & GUI_WF_DISABLED) != 0) {
      return TRUE;
    }

    RowDefault (S, R);
    return TRUE;
  }

  return FALSE;
}

STATIC
VOID
RowDestroy (
  IN GUI_WIDGET  *W
  )
{
  GUI_ROW  *R;

  R = (GUI_ROW *)W;
  GuiStrArrayFree (R->ChoiceCount, R->Choices);
  if (R->Order != NULL) {
    FreePool (R->Order);
  }

  if (R->Str != NULL) {
    ZeroMem (R->Str, StrSize (R->Str));
    FreePool (R->Str);
  }

  if (R->ValueText != NULL) {
    FreePool (R->ValueText);
  }
}

CONST GUI_WIDGET_CLASS  gGuiRowClass = {
  "Row", sizeof (GUI_ROW), RowMeasure, NULL, RowPaint, RowEvent, RowDestroy
};

GUI_ROW *
EFIAPI
GuiRowNew (
  IN GUI_ROW_KIND  Kind,
  IN CONST CHAR16  *Prompt
  )
{
  GUI_ROW  *R;

  R = (GUI_ROW *)GuiWidgetNew (&gGuiRowClass);
  if (R == NULL) {
    return NULL;
  }

  R->Kind = Kind;
  R->Step = 1;
  GuiSetText (&R->Base, Prompt);
  if (Kind != GuiRowHeading) {
    R->Base.Flags |= GUI_WF_FOCUSABLE;
  }

  return R;
}

VOID
EFIAPI
GuiRowSetChoices (
  IN GUI_ROW       *R,
  IN UINTN         Count,
  IN CONST CHAR16  **Choices
  )
{
  UINTN  I;

  GuiStrArrayFree (R->ChoiceCount, R->Choices);
  if (R->Order != NULL) {
    FreePool (R->Order);
    R->Order = NULL;
  }

  R->ChoiceCount = Count;
  R->Choices     = GuiStrArrayDup (Count, Choices);
  if (R->Kind == GuiRowOrdered) {
    R->Order = AllocateZeroPool ((Count + 1) * sizeof (UINTN));
    for (I = 0; R->Order != NULL && I < Count; I++) {
      R->Order[I] = I;
    }
  }
}

VOID
EFIAPI
GuiRowSetStr (
  IN GUI_ROW       *R,
  IN CONST CHAR16  *Str
  )
{
  if (R->Str != NULL) {
    ZeroMem (R->Str, StrSize (R->Str));
    FreePool (R->Str);
  }

  R->Str = GuiStrDup ((Str != NULL) ? Str : L"");
}

VOID
EFIAPI
GuiRowSetValueText (
  IN GUI_ROW       *R,
  IN CONST CHAR16  *Text OPTIONAL
  )
{
  if (R->ValueText != NULL) {
    FreePool (R->ValueText);
  }

  R->ValueText = GuiStrDup (Text);
}
