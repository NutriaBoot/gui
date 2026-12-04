/** @file
  GuiLib modal dialogs (touch first, keyboard also works): message, choice,
  text/password input (shows the on-screen input panel), number with keypad,
  reorder and date/time.

  Copyright (c) 2026, edk2-gui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "GuiInternal.h"

#define COL(S, Id)  ((S)->Theme.Color[(Id)])

typedef struct {
  BOOLEAN    Done;
  UINTN      Result;
} DLG_STATE;

//
// ------------------------------------------------------------- edit field
//
typedef struct {
  GUI_WIDGET    Base;
  CHAR16        *Buf;
  UINTN         Max;
  UINTN         Cursor;
  BOOLEAN       Masked;
  CONST CHAR16  *Allowed;
} GUI_EDIT;

STATIC
VOID
EditMeasure (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S,
  OUT INT32      *Pw,
  OUT INT32      *Ph
  )
{
  *Pw = GUI_SIZE_FILL;
  *Ph = 52;
}

STATIC
VOID
EditPaint (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S
  )
{
  GUI_EDIT  *E;
  GUI_RECT  R;
  CHAR16    *Show;
  UINTN     Len;
  UINTN     I;
  INT32     Th;
  INT32     Cx;
  CHAR16    Save;

  E  = (GUI_EDIT *)W;
  R  = W->Rect;
  Th = GuiTextHeight (GuiFontNormal);
  GuiFillRoundRect (S, R, 6, COL (S, GuiColEdit));
  GuiStrokeRoundRect (S, R, 6, (S->Focus == W) ? 2 : 1, (S->Focus == W) ? COL (S, GuiColAccent) : COL (S, GuiColToggleOff));
  Len  = StrLen (E->Buf);
  Show = AllocateZeroPool ((Len + 1) * sizeof (CHAR16));
  if (Show == NULL) {
    return;
  }

  for (I = 0; I < Len; I++) {
    Show[I] = E->Masked ? L'\x2022' : E->Buf[I];
  }

  GuiDrawText (S, R.X + 12, R.Y + (R.H - Th) / 2, R.W - 24, GuiFontNormal, Show, COL (S, GuiColText));
  Save         = Show[E->Cursor];
  Show[E->Cursor] = 0;
  Cx           = R.X + 12 + GuiTextWidth (GuiFontNormal, Show);
  Show[E->Cursor] = Save;
  if (S->Focus == W) {
    GuiFillRect (S, (GUI_RECT) { Cx, R.Y + 10, 2, R.H - 20 }, COL (S, GuiColAccent));
  }

  FreePool (Show);
}

STATIC
BOOLEAN
EditKey (
  IN GUI_EDIT            *E,
  IN CONST EFI_KEY_DATA  *K
  )
{
  UINTN   Len;
  CHAR16  Ch;

  Len = StrLen (E->Buf);
  Ch  = K->Key.UnicodeChar;
  switch (K->Key.ScanCode) {
    case SCAN_LEFT:
      if (E->Cursor > 0) {
        E->Cursor--;
      }

      return TRUE;
    case SCAN_RIGHT:
      if (E->Cursor < Len) {
        E->Cursor++;
      }

      return TRUE;
    case SCAN_HOME:
      E->Cursor = 0;
      return TRUE;
    case SCAN_END:
      E->Cursor = Len;
      return TRUE;
    case SCAN_DELETE:
      if (E->Cursor < Len) {
        CopyMem (&E->Buf[E->Cursor], &E->Buf[E->Cursor + 1], (Len - E->Cursor) * sizeof (CHAR16));
      }

      return TRUE;
    case SCAN_NULL:
      break;
    default:
      return FALSE;
  }

  if (Ch == CHAR_BACKSPACE) {
    if (E->Cursor > 0) {
      CopyMem (&E->Buf[E->Cursor - 1], &E->Buf[E->Cursor], (Len - E->Cursor + 1) * sizeof (CHAR16));
      E->Cursor--;
    }

    return TRUE;
  }

  if ((Ch < 0x20) || (Ch == 0x7F)) {
    return FALSE;
  }

  if (E->Allowed != NULL) {
    CONST CHAR16  *P;
    for (P = E->Allowed; *P != 0 && *P != Ch; P++) {
    }

    if (*P == 0) {
      return TRUE;
    }
  }

  if (Len >= E->Max) {
    return TRUE;
  }

  CopyMem (&E->Buf[E->Cursor + 1], &E->Buf[E->Cursor], (Len - E->Cursor + 1) * sizeof (CHAR16));
  E->Buf[E->Cursor++] = Ch;
  return TRUE;
}

STATIC
BOOLEAN
EditEvent (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S,
  IN GUI_EVENT   *Ev
  )
{
  GUI_EDIT  *E;

  E = (GUI_EDIT *)W;
  if (Ev->Type != GuiEvtKey) {
    return FALSE;
  }

  if (GuiKeyIs (&Ev->Key, SCAN_NULL, CHAR_CARRIAGE_RETURN)) {
    return FALSE;     // bubbles: the dialog treats Enter as OK
  }

  return EditKey (E, &Ev->Key);
}

STATIC CONST GUI_WIDGET_CLASS  mEditClass = {
  "Edit", sizeof (GUI_EDIT), EditMeasure, NULL, EditPaint, EditEvent, NULL
};

STATIC
GUI_EDIT *
EditNew (
  IN CHAR16        *Buf,
  IN UINTN         Max,
  IN BOOLEAN       Masked,
  IN CONST CHAR16  *Allowed OPTIONAL
  )
{
  GUI_EDIT  *E;

  E = (GUI_EDIT *)GuiWidgetNew (&mEditClass);
  if (E != NULL) {
    E->Buf         = Buf;
    E->Max         = Max;
    E->Cursor      = StrLen (Buf);
    E->Masked      = Masked;
    E->Allowed     = Allowed;
    E->Base.Flags |= GUI_WF_FOCUSABLE;
  }

  return E;
}

//
// ------------------------------------------------------------- modal runner
//
STATIC
GUI_WIDGET *
FirstFocusableIn (
  IN GUI_WIDGET  *W
  )
{
  GUI_WIDGET  *C;
  GUI_WIDGET  *F;

  if (GuiIsFocusable (W)) {
    return W;
  }

  for (C = W->Child; C != NULL; C = C->Next) {
    F = FirstFocusableIn (C);
    if (F != NULL) {
      return F;
    }
  }

  return NULL;
}

/**
  Run Dlg (a widget tree) modally in a card of Width x Height centered in the
  free area (above the input panel when it is shown) until *Done.
**/
STATIC
VOID
ModalRun (
  IN GUI_SCREEN  *S,
  IN GUI_WIDGET  *Dlg,
  IN INT32       Width,
  IN INT32       Height,
  IN GUI_WIDGET  *InitialFocus OPTIONAL,
  IN DLG_STATE   *St
  )
{
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL  *Snap;
  UINTN                          Bytes;
  GUI_RECT                       Card;
  GUI_RECT                       Full;
  GUI_WIDGET                     *SavedFocus;
  GUI_EVENT                      E;
  INT32                          Avail;
  INT32                          Mw;
  INT32                          Mh;

  Bytes = (UINTN)S->W * S->H * sizeof (EFI_GRAPHICS_OUTPUT_BLT_PIXEL);
  Snap  = AllocatePool (Bytes);
  if (Snap == NULL) {
    return;
  }

  // Background: the current page dimmed.
  GuiPanelSync (S);
  GuiPaintBase (S);
  Full.X  = 0;
  Full.Y  = 0;
  Full.W  = S->W;
  Full.H  = S->H;
  S->Clip = Full;
  GuiFillRect (S, Full, COL (S, GuiColOverlay));
  CopyMem (Snap, S->Back, Bytes);

  SavedFocus = S->Focus;
  S->Focus   = (InitialFocus != NULL) ? InitialFocus : FirstFocusableIn (Dlg);
  while (!St->Done) {
    GuiPanelSync (S);
    Avail = (S->Blocked.H > 0) ? S->Blocked.Y : S->H;
    if (Height <= 0) {
      GuiMeasure (Dlg, S, &Mw, &Mh);
      Height = Mh;
    }

    Card.W = GUI_MIN (Width, S->W - 32);
    Card.H = GUI_MIN (Height, Avail - 32);
    Card.X = (S->W - Card.W) / 2;
    Card.Y = GUI_MAX ((Avail - Card.H) / 2, 16);
    CopyMem (S->Back, Snap, Bytes);
    S->Clip = Full;
    GuiFillRoundRect (S, Card, S->Theme.Radius * 2, COL (S, GuiColDialog));
    GuiLayoutTree (Dlg, S, Card);
    GuiPaintTree (Dlg, S);
    GuiFlush (S);
    GuiLogLayout (S, Dlg);
    if (S->Panel != NULL) {
      S->Panel->Redraw (S->Panel);
    }

    while (!GuiPollInput (S, &E)) {
      GuiWaitInput (S, 30);
    }

    if ((E.Type == GuiEvtPointerDown) && !GuiInRect (Card, E.X, E.Y)) {
      continue;     // taps outside the card are ignored
    }

    GuiDeliver (S, Dlg, &E);
  }

  S->Focus   = SavedFocus;
  S->Pressed = NULL;
  FreePool (Snap);
}

STATIC
BOOLEAN
EFIAPI
DoneHandler (
  IN GUI_WIDGET  *W,
  IN GUI_EVENT   *E,
  IN VOID        *Ctx
  )
{
  DLG_STATE  *St;

  St = (DLG_STATE *)Ctx;
  if (E->Type == GuiEvtActivate) {
    St->Result = E->Source->Tag;
    St->Done   = TRUE;
    return TRUE;
  }

  if (E->Type == GuiEvtCancel) {
    St->Result = MAX_UINTN;
    St->Done   = TRUE;
    return TRUE;
  }

  return FALSE;
}

STATIC
GUI_WIDGET *
DlgBody (
  IN CONST CHAR16  *Title
  )
{
  GUI_WIDGET  *Body;

  Body = GuiContainerNew (GuiDirColumn, 16, 28, 0);
  GuiAppend (Body, GuiLabelNew (Title, GuiLabelTitle));
  return Body;
}

STATIC
GUI_WIDGET *
AddButton (
  IN GUI_WIDGET        *Row,
  IN CONST CHAR16      *Text,
  IN GUI_BUTTON_STYLE  Style,
  IN UINTN             Tag
  )
{
  GUI_WIDGET  *B;

  B        = GuiButtonNew (Text, Style);
  B->Tag   = Tag;
  B->PrefW = GUI_MAX (GuiTextWidth (GuiFontNormal, Text) + 56, 120);
  GuiAppend (Row, B);
  return B;
}

STATIC
GUI_WIDGET *
ButtonRow (
  VOID
  )
{
  GUI_WIDGET  *Row;

  Row        = GuiContainerNew (GuiDirRow, 12, 0, 0);
  Row->PrefH = 52;
  GuiAppend (Row, GuiSpacerNew (GUI_SIZE_FILL, 0));
  return Row;
}

UINTN
EFIAPI
GuiMessageBox (
  IN GUI_SCREEN    *S,
  IN CONST CHAR16  *Title,
  IN CONST CHAR16  *Text,
  IN GUI_MSG_KIND  Kind
  )
{
  GUI_WIDGET  *Body;
  GUI_WIDGET  *Row;
  GUI_WIDGET  *Lbl;
  GUI_WIDGET  *First;
  DLG_STATE   St;
  INT32       Width;

  ZeroMem (&St, sizeof (St));
  // Wide enough for the buttons (they may name their action: "Save and exit").
  {
    INT32  Bw = 0;
    if (Kind == GuiMsgOk) {
      Bw = GUI_MAX (GuiTextWidth (GuiFontNormal, S->Str.Ok) + 56, 120);
    } else {
      Bw = GUI_MAX (GuiTextWidth (GuiFontNormal, S->Str.Yes) + 56, 120) + 12 +
           GUI_MAX (GuiTextWidth (GuiFontNormal, S->Str.No) + 56, 120);
      if (Kind == GuiMsgYesNoCancel) {
        Bw += 12 + GUI_MAX (GuiTextWidth (GuiFontNormal, S->Str.Cancel) + 56, 120);
      }
    }

    // + card padding (2 x 28) + the row's leading spacer gap (12) + slack
    Width = GUI_MIN (GUI_MAX (640, Bw + 2 * 28 + 12 + 24), S->W - 64);
  }

  Body  = DlgBody (Title);
  GuiSetHandler (Body, DoneHandler, &St);
  Lbl        = GuiLabelNew (Text, GuiLabelNormal);
  Lbl->PrefW = Width - 56;
  GuiAppend (Body, Lbl);
  Row = ButtonRow ();
  if (Kind == GuiMsgOk) {
    First = AddButton (Row, S->Str.Ok, GuiButtonPrimary, 0);
  } else {
    if (Kind == GuiMsgYesNoCancel) {
      AddButton (Row, S->Str.Cancel, GuiButtonSecondary, 2);
    }

    AddButton (Row, S->Str.No, GuiButtonSecondary, 1);
    First = AddButton (Row, S->Str.Yes, GuiButtonPrimary, 0);
  }

  GuiAppend (Body, Row);
  ModalRun (S, Body, Width, 0, First, &St);
  GuiWidgetFree (Body);
  if (St.Result == MAX_UINTN) {
    return (Kind == GuiMsgOk) ? 0 : ((Kind == GuiMsgYesNo) ? 1 : 2);
  }

  return St.Result;
}

BOOLEAN
EFIAPI
GuiChooseDialog (
  IN     GUI_SCREEN    *S,
  IN     CONST CHAR16  *Title,
  IN     UINTN         Count,
  IN     CONST CHAR16  **Items,
  IN OUT UINTN         *Index
  )
{
  GUI_WIDGET  *Body;
  GUI_WIDGET  *List;
  GUI_WIDGET  *Row;
  GUI_ROW     *Item;
  GUI_ROW     *Sel;
  DLG_STATE   St;
  UINTN       I;
  INT32       H;

  if (Count == 0) {
    return FALSE;
  }

  ZeroMem (&St, sizeof (St));
  Body = DlgBody (Title);
  GuiSetHandler (Body, DoneHandler, &St);
  List = GuiListNew ();
  H    = (INT32)GUI_MIN ((INT32)Count * S->Theme.RowHeight, S->H * 6 / 10);
  List->PrefH = H;
  Sel         = NULL;
  for (I = 0; I < Count; I++) {
    Item           = GuiRowNew (GuiRowLabel, Items[I]);
    Item->Base.Tag = I + 1;
    if (I == *Index) {
      GuiRowSetValueText (Item, L"\x2713");
      Sel = Item;
    }

    GuiAppend (List, &Item->Base);
  }

  GuiAppend (Body, List);
  Row = ButtonRow ();
  AddButton (Row, S->Str.Cancel, GuiButtonSecondary, 0);
  GuiAppend (Body, Row);
  ((GUI_LIST *)List)->Sel = (Sel != NULL) ? &Sel->Base : NULL;
  ModalRun (S, Body, GUI_MIN (560, S->W - 64), 0, (Sel != NULL) ? &Sel->Base : NULL, &St);
  GuiWidgetFree (Body);
  if ((St.Result == MAX_UINTN) || (St.Result == 0)) {
    return FALSE;
  }

  *Index = St.Result - 1;
  return TRUE;
}

typedef struct {
  DLG_STATE       St;
  GUI_EDIT        *Edit;
  GUI_WIDGET      *Err;
  UINTN           MinLen;
  INT64           Min;
  INT64           Max;
  INT64           Step;
  BOOLEAN         Hex;
  GUI_SCREEN      *S;
} INPUT_CTX;

STATIC
BOOLEAN
ParseNum (
  IN  CONST CHAR16  *Buf,
  IN  BOOLEAN       Hex,
  OUT INT64         *Out
  )
{
  INT64    V;
  BOOLEAN  Neg;
  UINTN    D;

  V   = 0;
  Neg = FALSE;
  if (*Buf == L'-') {
    Neg = TRUE;
    Buf++;
  }

  if (Hex && (Buf[0] == L'0') && ((Buf[1] | 0x20) == L'x')) {
    Buf += 2;
  }

  if (*Buf == 0) {
    return FALSE;
  }

  for ( ; *Buf != 0; Buf++) {
    if ((*Buf >= L'0') && (*Buf <= L'9')) {
      D = *Buf - L'0';
    } else if (Hex && ((*Buf | 0x20) >= L'a') && ((*Buf | 0x20) <= L'f')) {
      D = (*Buf | 0x20) - L'a' + 10;
    } else {
      return FALSE;
    }

    if (V > DivS64x64Remainder (0x7FFFFFFFFFFFFFFFLL - (INT64)D, Hex ? 16 : 10, NULL)) {
      return FALSE;
    }

    V = MultS64x64 (V, Hex ? 16 : 10) + (INT64)D;
  }

  *Out = Neg ? -V : V;
  return TRUE;
}

STATIC
BOOLEAN
EFIAPI
InputHandler (
  IN GUI_WIDGET  *W,
  IN GUI_EVENT   *E,
  IN VOID        *Ctx
  )
{
  INPUT_CTX  *C;
  INT64      V;
  UINTN      Len;

  C = (INPUT_CTX *)Ctx;
  if ((E->Type == GuiEvtKey) && GuiKeyIs (&E->Key, SCAN_NULL, CHAR_CARRIAGE_RETURN)) {
    // Enter = OK
    GUI_EVENT  A;
    ZeroMem (&A, sizeof (A));
    A.Type   = GuiEvtActivate;
    A.Source = W;
    W->Tag   = 1;
    return InputHandler (W, &A, Ctx);
  }

  if (E->Type == GuiEvtCancel) {
    C->St.Result = MAX_UINTN;
    C->St.Done   = TRUE;
    return TRUE;
  }

  if (E->Type != GuiEvtActivate) {
    return FALSE;
  }

  switch (E->Source->Tag) {
    case 0:                                         // Cancel
      C->St.Result = MAX_UINTN;
      C->St.Done   = TRUE;
      return TRUE;
    case 1:                                         // OK
      Len = StrLen (C->Edit->Buf);
      if (C->Step != 0) {
        if (!ParseNum (C->Edit->Buf, C->Hex, &V) || (V < C->Min) || (V > C->Max)) {
          GuiSetText (C->Err, C->S->Str.OutOfRange);
          return TRUE;
        }
      } else if (Len < C->MinLen) {
        GuiSetText (C->Err, C->S->Str.TooShort);
        return TRUE;
      }

      C->St.Result = 1;
      C->St.Done   = TRUE;
      return TRUE;
    case 2:                                         // Backspace
      if (C->Edit->Cursor > 0) {
        EFI_KEY_DATA  K;
        ZeroMem (&K, sizeof (K));
        K.Key.UnicodeChar = CHAR_BACKSPACE;
        EditKey (C->Edit, &K);
      }

      return TRUE;
    case 3:                                         // -step
    case 4:                                         // +step
      if (!ParseNum (C->Edit->Buf, C->Hex, &V)) {
        V = C->Min;
      }

      V = (E->Source->Tag == 4) ? ((V > C->Max - C->Step) ? C->Max : V + C->Step) : ((V < C->Min + C->Step) ? C->Min : V - C->Step);
      UnicodeSPrint (C->Edit->Buf, (C->Edit->Max + 1) * sizeof (CHAR16), C->Hex ? L"%lX" : L"%ld", V);
      C->Edit->Cursor = StrLen (C->Edit->Buf);
      return TRUE;
    default:                                        // keypad character
      if (E->Source->Tag >= 0x20) {
        EFI_KEY_DATA  K;
        ZeroMem (&K, sizeof (K));
        K.Key.UnicodeChar = (CHAR16)E->Source->Tag;
        EditKey (C->Edit, &K);
      }

      return TRUE;
  }
}

BOOLEAN
EFIAPI
GuiInputDialog (
  IN  GUI_SCREEN    *S,
  IN  CONST CHAR16  *Title,
  IN  CONST CHAR16  *Initial,
  IN  UINTN         MinLen,
  IN  UINTN         MaxLen,
  IN  BOOLEAN       Masked,
  OUT CHAR16        **Value
  )
{
  GUI_WIDGET  *Body;
  GUI_WIDGET  *Row;
  CHAR16      *Buf;
  INPUT_CTX   C;
  BOOLEAN     PanelWasVisible;

  *Value = NULL;
  if (MaxLen == 0) {
    MaxLen = 64;
  }

  Buf = AllocateZeroPool ((MaxLen + 2) * sizeof (CHAR16));
  if (Buf == NULL) {
    return FALSE;
  }

  if (Initial != NULL) {
    StrnCpyS (Buf, MaxLen + 2, Initial, MaxLen);
  }

  ZeroMem (&C, sizeof (C));
  C.S      = S;
  C.MinLen = MinLen;
  Body     = DlgBody (Title);
  GuiSetHandler (Body, InputHandler, &C);
  C.Edit = EditNew (Buf, MaxLen, Masked, NULL);
  GuiAppend (Body, &C.Edit->Base);
  C.Err = GuiLabelNew (L"", GuiLabelNormal);
  C.Err->Flags |= GUI_WF_ERROR;
  GuiAppend (Body, C.Err);
  Row = ButtonRow ();
  AddButton (Row, S->Str.Cancel, GuiButtonSecondary, 0);
  AddButton (Row, S->Str.Ok, GuiButtonPrimary, 1);
  GuiAppend (Body, Row);

  // Bring up the on-screen keyboard for text entry.
  PanelWasVisible = (BOOLEAN)((S->Panel != NULL) && S->Panel->IsVisible (S->Panel));
  if ((S->Panel != NULL) && !PanelWasVisible) {
    S->Panel->Show (S->Panel);
  }

  ModalRun (S, Body, GUI_MIN (640, S->W - 64), 0, &C.Edit->Base, &C.St);
  if ((S->Panel != NULL) && !PanelWasVisible) {
    S->Panel->Hide (S->Panel);
    S->FullRedraw = TRUE;
  }

  GuiWidgetFree (Body);
  if (C.St.Result != 1) {
    ZeroMem (Buf, (MaxLen + 2) * sizeof (CHAR16));
    FreePool (Buf);
    return FALSE;
  }

  *Value = Buf;
  return TRUE;
}

BOOLEAN
EFIAPI
GuiNumberDialog (
  IN     GUI_SCREEN    *S,
  IN     CONST CHAR16  *Title,
  IN     INT64         Min,
  IN     INT64         Max,
  IN     INT64         Step,
  IN     BOOLEAN       Hex,
  IN OUT INT64         *Value
  )
{
  STATIC CONST CHAR16  *Keys[4][3] = {
    { L"7", L"8", L"9" }, { L"4", L"5", L"6" }, { L"1", L"2", L"3" }, { L"-", L"0", L"\x232B" }
  };
  GUI_WIDGET  *Body;
  GUI_WIDGET  *Row;
  GUI_WIDGET  *B;
  CHAR16      Buf[24];
  CHAR16      Hint[64];
  CHAR16      StepMinus[24];
  CHAR16      StepPlus[24];
  INPUT_CTX   C;
  UINTN       R;
  UINTN       K;

  UnicodeSPrint (Buf, sizeof (Buf), Hex ? L"%lX" : L"%ld", *Value);
  if (Hex) {
    UnicodeSPrint (Hint, sizeof (Hint), L"0x%lX - 0x%lX", Min, Max);
  } else {
    UnicodeSPrint (Hint, sizeof (Hint), S->Str.RangeFmt, Min, Max);
  }

  ZeroMem (&C, sizeof (C));
  C.S    = S;
  C.Min  = Min;
  C.Max  = Max;
  C.Step = (Step > 0) ? Step : 1;
  C.Hex  = Hex;
  Body   = DlgBody (Title);
  GuiSetHandler (Body, InputHandler, &C);
  C.Edit = EditNew (Buf, ARRAY_SIZE (Buf) - 2, FALSE, Hex ? L"0123456789abcdefABCDEFxX-" : L"0123456789-");
  GuiAppend (Body, &C.Edit->Base);
  GuiAppend (Body, GuiLabelNew (Hint, GuiLabelDim));
  for (R = 0; R < 4; R++) {
    Row        = GuiContainerNew (GuiDirRow, 10, 0, 0);
    Row->PrefH = 52;
    for (K = 0; K < 3; K++) {
      if ((Keys[R][K][0] == L'-') && (Min >= 0)) {
        // No sign key when the range has no negative values.
        GuiAppend (Row, GuiSpacerNew (GUI_SIZE_FILL, 0));
        continue;
      }

      B         = GuiButtonNew (Keys[R][K], GuiButtonSecondary);
      B->PrefW  = GUI_SIZE_FILL;
      B->Tag    = (Keys[R][K][0] == L'\x232B') ? 2 : (UINTN)Keys[R][K][0];
      GuiAppend (Row, B);
    }

    GuiAppend (Body, Row);
  }

  Row        = GuiContainerNew (GuiDirRow, 10, 0, 0);
  Row->PrefH = 52;
  // Step buttons say by how much they change the value.
  UnicodeSPrint (StepMinus, sizeof (StepMinus), Hex ? L"\x2212%lX" : L"\x2212%ld", C.Step);
  UnicodeSPrint (StepPlus, sizeof (StepPlus), Hex ? L"+%lX" : L"+%ld", C.Step);
  B          = GuiButtonNew (StepMinus, GuiButtonSecondary);
  B->PrefW   = GUI_SIZE_FILL;
  B->Tag     = 3;
  GuiAppend (Row, B);
  B          = GuiButtonNew (StepPlus, GuiButtonSecondary);
  B->PrefW   = GUI_SIZE_FILL;
  B->Tag     = 4;
  GuiAppend (Row, B);
  GuiAppend (Body, Row);
  C.Err = GuiLabelNew (L"", GuiLabelNormal);
  C.Err->Flags |= GUI_WF_ERROR;
  GuiAppend (Body, C.Err);
  Row = ButtonRow ();
  AddButton (Row, S->Str.Cancel, GuiButtonSecondary, 0);
  AddButton (Row, S->Str.Ok, GuiButtonPrimary, 1);
  GuiAppend (Body, Row);
  ModalRun (S, Body, GUI_MIN (520, S->W - 64), 0, &C.Edit->Base, &C.St);
  GuiWidgetFree (Body);
  if (C.St.Result != 1) {
    return FALSE;
  }

  return ParseNum (Buf, Hex, Value);
}

typedef struct {
  DLG_STATE     St;
  GUI_WIDGET    *List;
  UINTN         Count;
  UINTN         *Order;
  CONST CHAR16  **Items;
  UINT16        *Val;
  BOOLEAN       IsTime;
  GUI_WIDGET    *Fields[3];
} ORDER_CTX;

STATIC
VOID
RebuildOrderList (
  IN ORDER_CTX  *C,
  IN UINTN      SelIndex
  )
{
  UINTN     I;
  GUI_ROW   *R;
  GUI_LIST  *L;

  GuiRemoveChildren (C->List);
  L      = (GUI_LIST *)C->List;
  L->Sel = NULL;
  for (I = 0; I < C->Count; I++) {
    R           = GuiRowNew (GuiRowLabel, C->Items[C->Order[I]]);
    R->Base.Tag = 0x100 + I;
    GuiAppend (C->List, &R->Base);
    if (I == SelIndex) {
      L->Sel = &R->Base;
    }
  }
}

STATIC
BOOLEAN
EFIAPI
OrderHandler (
  IN GUI_WIDGET  *W,
  IN GUI_EVENT   *E,
  IN VOID        *Ctx
  )
{
  ORDER_CTX   *C;
  GUI_LIST    *L;
  UINTN       Sel;
  UINTN       Tmp;

  C = (ORDER_CTX *)Ctx;
  L = (GUI_LIST *)C->List;
  if (E->Type == GuiEvtCancel) {
    C->St.Result = MAX_UINTN;
    C->St.Done   = TRUE;
    return TRUE;
  }

  if ((E->Type == GuiEvtKey) && GuiKeyIs (&E->Key, SCAN_NULL, CHAR_CARRIAGE_RETURN)) {
    C->St.Result = 1;
    C->St.Done   = TRUE;
    return TRUE;
  }

  Sel = (L->Sel != NULL) ? L->Sel->Tag - 0x100 : 0;
  if (E->Type == GuiEvtKey) {
    CHAR16  Ch = E->Key.Key.UnicodeChar;
    if (((Ch == L'+') || (Ch == L'=')) && (Sel > 0)) {
      goto MoveUp;
    }

    if (((Ch == L'-') || (Ch == L'_')) && (Sel + 1 < C->Count)) {
      goto MoveDown;
    }

    return FALSE;
  }

  if (E->Type != GuiEvtActivate) {
    return FALSE;
  }

  if (E->Source->Tag >= 0x100) {
    return TRUE;          // tapping a row selects it (focus moved)
  }

  switch (E->Source->Tag) {
    case 0:
      C->St.Result = MAX_UINTN;
      C->St.Done   = TRUE;
      return TRUE;
    case 1:
      C->St.Result = 1;
      C->St.Done   = TRUE;
      return TRUE;
    case 2:
      if (Sel == 0) {
        return TRUE;
      }

MoveUp:
      Tmp              = C->Order[Sel - 1];
      C->Order[Sel - 1] = C->Order[Sel];
      C->Order[Sel]     = Tmp;
      RebuildOrderList (C, Sel - 1);
      return TRUE;
    case 3:
      if (Sel + 1 >= C->Count) {
        return TRUE;
      }

MoveDown:
      Tmp              = C->Order[Sel + 1];
      C->Order[Sel + 1] = C->Order[Sel];
      C->Order[Sel]     = Tmp;
      RebuildOrderList (C, Sel + 1);
      return TRUE;
    default:
      return FALSE;
  }
}

BOOLEAN
EFIAPI
GuiOrderDialog (
  IN     GUI_SCREEN    *S,
  IN     CONST CHAR16  *Title,
  IN     UINTN         Count,
  IN     CONST CHAR16  **Items,
  IN OUT UINTN         *Order
  )
{
  GUI_WIDGET  *Body;
  GUI_WIDGET  *Row;
  ORDER_CTX   C;
  UINTN       *Work;

  if (Count == 0) {
    return FALSE;
  }

  Work = AllocateCopyPool (Count * sizeof (UINTN), Order);
  if (Work == NULL) {
    return FALSE;
  }

  ZeroMem (&C, sizeof (C));
  C.Count = Count;
  C.Order = Work;
  C.Items = Items;
  Body    = DlgBody (Title);
  GuiSetHandler (Body, OrderHandler, &C);
  C.List        = GuiListNew ();
  C.List->Flags |= GUI_WF_SELECTED;        // the row the arrows move is always visible
  C.List->PrefH = (INT32)GUI_MIN ((INT32)Count * S->Theme.RowHeight, S->H / 2);
  RebuildOrderList (&C, 0);
  GuiAppend (Body, C.List);
  Row = ButtonRow ();
  AddButton (Row, S->Str.Up, GuiButtonSecondary, 2);
  AddButton (Row, S->Str.Down, GuiButtonSecondary, 3);
  GuiAppend (Body, Row);
  Row = ButtonRow ();
  AddButton (Row, S->Str.Cancel, GuiButtonSecondary, 0);
  AddButton (Row, S->Str.Ok, GuiButtonPrimary, 1);
  GuiAppend (Body, Row);
  ModalRun (S, Body, GUI_MIN (560, S->W - 64), 0, ((GUI_LIST *)C.List)->Sel, &C.St);
  GuiWidgetFree (Body);
  if (C.St.Result == 1) {
    CopyMem (Order, Work, Count * sizeof (UINTN));
  }

  FreePool (Work);
  return (BOOLEAN)(C.St.Result == 1);
}

STATIC
UINT16
DaysIn (
  IN UINT16  Y,
  IN UINT16  M
  )
{
  STATIC CONST UINT8  D[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

  if ((M == 2) && ((((Y % 4) == 0) && ((Y % 100) != 0)) || ((Y % 400) == 0))) {
    return 29;
  }

  return ((M >= 1) && (M <= 12)) ? D[M - 1] : 31;
}

STATIC
VOID
DtRange (
  IN  ORDER_CTX  *C,
  IN  UINTN      I,
  OUT UINT16     *Lo,
  OUT UINT16     *Hi
  )
{
  STATIC CONST UINT16  TMax[3] = { 23, 59, 59 };

  if (C->IsTime) {
    *Lo = 0;
    *Hi = TMax[I];
  } else {
    *Lo = (I == 0) ? 1900 : 1;
    *Hi = (I == 0) ? 2099 : (I == 1) ? 12 : DaysIn (C->Val[0], C->Val[1]);
  }
}

STATIC
VOID
DtLabels (
  IN ORDER_CTX  *C
  )
{
  CHAR16  B[8];
  UINTN   I;

  for (I = 0; I < 3; I++) {
    UnicodeSPrint (B, sizeof (B), (!C->IsTime && I == 0) ? L"%04d" : L"%02d", C->Val[I]);
    GuiSetText (C->Fields[I], B);
  }
}

STATIC
BOOLEAN
EFIAPI
DtHandler (
  IN GUI_WIDGET  *W,
  IN GUI_EVENT   *E,
  IN VOID        *Ctx
  )
{
  ORDER_CTX  *C;
  UINTN      I;
  UINT16     Lo;
  UINT16     Hi;

  C = (ORDER_CTX *)Ctx;
  if (E->Type == GuiEvtCancel) {
    C->St.Result = MAX_UINTN;
    C->St.Done   = TRUE;
    return TRUE;
  }

  if (E->Type != GuiEvtActivate) {
    return FALSE;
  }

  if (E->Source->Tag < 2) {
    C->St.Result = E->Source->Tag;
    C->St.Done   = TRUE;
    return TRUE;
  }

  // 0x10 + i: up, 0x20 + i: down
  I = E->Source->Tag & 0xF;
  DtRange (C, I, &Lo, &Hi);
  if ((E->Source->Tag & 0xF0) == 0x10) {
    C->Val[I] = (C->Val[I] >= Hi) ? Lo : C->Val[I] + 1;
  } else {
    C->Val[I] = (C->Val[I] <= Lo) ? Hi : C->Val[I] - 1;
  }

  if (!C->IsTime) {
    Hi = DaysIn (C->Val[0], C->Val[1]);
    if (C->Val[2] > Hi) {
      C->Val[2] = Hi;
    }
  }

  DtLabels (C);
  return TRUE;
}

BOOLEAN
EFIAPI
GuiDateTimeDialog (
  IN     GUI_SCREEN    *S,
  IN     CONST CHAR16  *Title,
  IN     BOOLEAN       IsTime,
  IN OUT UINT16        *Value3
  )
{
  GUI_WIDGET  *Body;
  GUI_WIDGET  *Cols;
  GUI_WIDGET  *Col;
  GUI_WIDGET  *B;
  GUI_WIDGET  *Row;
  ORDER_CTX   C;
  UINT16      V[3];
  UINTN       I;

  CopyMem (V, Value3, sizeof (V));
  ZeroMem (&C, sizeof (C));
  C.Val    = V;
  C.IsTime = IsTime;
  Body     = DlgBody (Title);
  GuiSetHandler (Body, DtHandler, &C);
  Cols        = GuiContainerNew (GuiDirRow, 16, 0, 0);
  Cols->PrefH = 52 * 3 + 16;
  for (I = 0; I < 3; I++) {
    Col        = GuiContainerNew (GuiDirColumn, 8, 0, 0);
    Col->PrefW = GUI_SIZE_FILL;
    B          = GuiButtonNew (L"\x25B2", GuiButtonSecondary);
    B->Tag     = 0x10 + I;
    GuiAppend (Col, B);
    C.Fields[I]         = GuiLabelNew (L"", GuiLabelTitle);
    C.Fields[I]->PrefH  = 52;
    C.Fields[I]->Flags |= GUI_WF_CENTER;   // under its arrows
    GuiAppend (Col, C.Fields[I]);
    B      = GuiButtonNew (L"\x25BC", GuiButtonSecondary);
    B->Tag = 0x20 + I;
    GuiAppend (Col, B);
    GuiAppend (Cols, Col);
  }

  DtLabels (&C);
  GuiAppend (Body, Cols);
  Row = ButtonRow ();
  AddButton (Row, S->Str.Cancel, GuiButtonSecondary, 0);
  AddButton (Row, S->Str.Ok, GuiButtonPrimary, 1);
  GuiAppend (Body, Row);
  ModalRun (S, Body, GUI_MIN (520, S->W - 64), 0, NULL, &C.St);
  GuiWidgetFree (Body);
  if (C.St.Result != 1) {
    return FALSE;
  }

  CopyMem (Value3, V, sizeof (V));
  return TRUE;
}
