/** @file
  GuiLib core: widget tree, layout, paint, focus, dispatch, hit testing,
  pointer/keyboard input and the run loop.

  Copyright (c) 2026, edk2-gui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "GuiInternal.h"

#define DRAG_THRESHOLD  10

CHAR16 *
GuiStrDup (
  IN CONST CHAR16  *S
  )
{
  return (S == NULL) ? NULL : AllocateCopyPool (StrSize (S), S);
}

CHAR16 **
GuiStrArrayDup (
  IN UINTN         Count,
  IN CONST CHAR16  **Src
  )
{
  CHAR16  **A;
  UINTN   I;

  A = AllocateZeroPool ((Count + 1) * sizeof (CHAR16 *));
  if (A != NULL) {
    for (I = 0; I < Count; I++) {
      A[I] = GuiStrDup ((Src[I] != NULL) ? Src[I] : L"");
    }
  }

  return A;
}

VOID
GuiStrArrayFree (
  IN UINTN   Count,
  IN CHAR16  **Arr
  )
{
  UINTN  I;

  if (Arr == NULL) {
    return;
  }

  for (I = 0; I < Count; I++) {
    if (Arr[I] != NULL) {
      FreePool (Arr[I]);
    }
  }

  FreePool (Arr);
}

GUI_WIDGET *
EFIAPI
GuiWidgetNew (
  IN CONST GUI_WIDGET_CLASS  *Class
  )
{
  GUI_WIDGET  *W;

  W = AllocateZeroPool (GUI_MAX (Class->Size, sizeof (GUI_WIDGET)));
  if (W != NULL) {
    W->Class  = Class;
    W->Weight = 1;
  }

  return W;
}

VOID
EFIAPI
GuiWidgetFree (
  IN GUI_WIDGET  *W
  )
{
  if (W == NULL) {
    return;
  }

  GuiRemoveChildren (W);
  if (W->Class->Destroy != NULL) {
    W->Class->Destroy (W);
  }

  if (W->Text != NULL) {
    FreePool (W->Text);
  }

  if (W->Help != NULL) {
    FreePool (W->Help);
  }

  FreePool (W);
}

VOID
EFIAPI
GuiAppend (
  IN GUI_WIDGET  *Parent,
  IN GUI_WIDGET  *Child
  )
{
  GUI_WIDGET  **L;

  if ((Parent == NULL) || (Child == NULL)) {
    return;
  }

  Child->Parent = Parent;
  Child->Next   = NULL;
  for (L = &Parent->Child; *L != NULL; L = &(*L)->Next) {
  }

  *L = Child;
}

VOID
EFIAPI
GuiRemoveChildren (
  IN GUI_WIDGET  *Parent
  )
{
  GUI_WIDGET  *C;
  GUI_WIDGET  *N;

  for (C = Parent->Child; C != NULL; C = N) {
    N = C->Next;
    GuiWidgetFree (C);
  }

  Parent->Child = NULL;
}

VOID
EFIAPI
GuiSetText (
  IN GUI_WIDGET    *W,
  IN CONST CHAR16  *Text
  )
{
  if (W->Text != NULL) {
    FreePool (W->Text);
  }

  W->Text = GuiStrDup (Text);
}

VOID
EFIAPI
GuiSetHelp (
  IN GUI_WIDGET    *W,
  IN CONST CHAR16  *Help OPTIONAL
  )
{
  if (W->Help != NULL) {
    FreePool (W->Help);
  }

  W->Help = GuiStrDup (Help);
}

VOID
EFIAPI
GuiSetHandler (
  IN GUI_WIDGET   *W,
  IN GUI_HANDLER  Handler,
  IN VOID         *Context
  )
{
  W->Handler = Handler;
  W->Context = Context;
}

VOID
EFIAPI
GuiSetFlag (
  IN GUI_WIDGET  *W,
  IN UINT32      Flag,
  IN BOOLEAN     On
  )
{
  W->Flags = On ? (W->Flags | Flag) : (W->Flags & ~Flag);
}

VOID
EFIAPI
GuiMeasure (
  IN  GUI_WIDGET  *W,
  IN  GUI_SCREEN  *S,
  OUT INT32       *PrefW,
  OUT INT32       *PrefH
  )
{
  INT32  Mw;
  INT32  Mh;

  Mw = 0;
  Mh = 0;
  if (W->Class->Measure != NULL) {
    W->Class->Measure (W, S, &Mw, &Mh);
  }

  *PrefW = (W->PrefW != 0) ? W->PrefW : Mw;
  *PrefH = (W->PrefH != 0) ? W->PrefH : Mh;
}

VOID
EFIAPI
GuiLayoutTree (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S,
  IN GUI_RECT    R
  )
{
  W->Rect = R;
  if (W->Class->Layout != NULL) {
    W->Class->Layout (W, S);
  }
}

VOID
EFIAPI
GuiPaintTree (
  IN GUI_WIDGET  *W,
  IN GUI_SCREEN  *S
  )
{
  GUI_RECT  Saved;

  if ((W == NULL) || ((W->Flags & GUI_WF_HIDDEN) != 0)) {
    return;
  }

  Saved   = S->Clip;
  S->Clip = GuiIntersect (S->Clip, W->Rect);
  if ((S->Clip.W > 0) && (S->Clip.H > 0) && (W->Class->Paint != NULL)) {
    W->Class->Paint (W, S);
  }

  S->Clip = Saved;
}

BOOLEAN
EFIAPI
GuiIsFocusable (
  IN GUI_WIDGET  *W
  )
{
  GUI_WIDGET  *P;

  if ((W == NULL) || ((W->Flags & GUI_WF_FOCUSABLE) == 0)) {
    return FALSE;
  }

  for (P = W; P != NULL; P = P->Parent) {
    if ((P->Flags & GUI_WF_HIDDEN) != 0) {
      return FALSE;
    }
  }

  return TRUE;
}

STATIC
BOOLEAN
CallHandler (
  IN GUI_WIDGET  *W,
  IN GUI_EVENT   *E
  )
{
  return (W->Handler != NULL) ? W->Handler (W, E, W->Context) : FALSE;
}

VOID
EFIAPI
GuiSetFocus (
  IN GUI_SCREEN  *S,
  IN GUI_WIDGET  *W
  )
{
  GUI_EVENT   E;
  GUI_WIDGET  *P;

  if (S->Focus == W) {
    return;
  }

  ZeroMem (&E, sizeof (E));
  if (S->Focus != NULL) {
    E.Type   = GuiEvtBlur;
    E.Source = S->Focus;
    CallHandler (S->Focus, &E);
  }

  S->Focus = W;
  if (W != NULL) {
    for (P = W->Parent; P != NULL; P = P->Parent) {
      if (P->Class == &gGuiListClass) {
        ((GUI_LIST *)P)->Sel = W;
        break;
      }
    }

    E.Type   = GuiEvtFocus;
    E.Source = W;
    for (P = W; P != NULL; P = P->Parent) {
      if (CallHandler (P, &E)) {
        break;
      }
    }
  }
}

BOOLEAN
EFIAPI
GuiDispatch (
  IN GUI_SCREEN  *S,
  IN GUI_WIDGET  *W,
  IN GUI_EVENT   *E
  )
{
  GUI_WIDGET  *P;

  for (P = W; P != NULL; P = P->Parent) {
    if ((P->Class->Event != NULL) && P->Class->Event (P, S, E)) {
      return TRUE;
    }

    if (CallHandler (P, E)) {
      return TRUE;
    }
  }

  return FALSE;
}

BOOLEAN
EFIAPI
GuiEmit (
  IN GUI_SCREEN      *S,
  IN GUI_WIDGET      *W,
  IN GUI_EVENT_TYPE  Type,
  IN INTN            Index
  )
{
  GUI_EVENT   E;
  GUI_WIDGET  *P;

  ZeroMem (&E, sizeof (E));
  E.Type   = Type;
  E.Source = W;
  E.Index  = Index;
  for (P = W; P != NULL; P = P->Parent) {
    if (CallHandler (P, &E)) {
      return TRUE;
    }
  }

  return FALSE;
}

GUI_WIDGET *
EFIAPI
GuiHitTest (
  IN GUI_WIDGET  *Root,
  IN INT32       X,
  IN INT32       Y
  )
{
  GUI_WIDGET  *C;
  GUI_WIDGET  *Hit;

  if ((Root == NULL) || ((Root->Flags & GUI_WF_HIDDEN) != 0) || !GuiInRect (Root->Rect, X, Y)) {
    return NULL;
  }

  for (C = Root->Child; C != NULL; C = C->Next) {
    Hit = GuiHitTest (C, X, Y);
    if (Hit != NULL) {
      return Hit;
    }
  }

  return Root;
}

VOID
GuiPaintBase (
  IN GUI_SCREEN  *S
  )
{
  GUI_RECT  Full;

  Full.X  = 0;
  Full.Y  = 0;
  Full.W  = S->W;
  Full.H  = S->H;
  S->Clip = Full;
  GuiFillRect (S, Full, S->Theme.Color[GuiColBackground]);
  if (S->Root != NULL) {
    GuiLayoutTree (S->Root, S, Full);
    GuiPaintTree (S->Root, S);
  }

  S->Clip = Full;
}

STATIC
VOID
PaintCursor (
  IN GUI_SCREEN  *S
  )
{
  INT32  I;

  if (!S->ShowCursor) {
    return;
  }

  // Simple arrow: black outline, white body.
  for (I = 0; I < 16; I++) {
    GUI_RECT  R;
    R.X = S->PtrX;
    R.Y = S->PtrY + I;
    R.W = GUI_MAX (1, I * 2 / 3);
    R.H = 1;
    GuiFillRect (S, R, GUI_RGB (0xFF, 0xFF, 0xFF));
    GuiFillRect (S, (GUI_RECT) { S->PtrX + R.W, S->PtrY + I, 1, 1 }, GUI_RGB (0, 0, 0));
  }

  GuiLine (S, S->PtrX, S->PtrY, S->PtrX, S->PtrY + 16, GUI_RGB (0, 0, 0));
}

VOID
GuiPanelSync (
  IN GUI_SCREEN  *S
  )
{
  GUI_RECT  P;

  ZeroMem (&S->Blocked, sizeof (S->Blocked));
  if ((S->Panel == NULL) || !S->Panel->IsVisible (S->Panel) || EFI_ERROR (S->Panel->GetRect (S->Panel, &P))) {
    return;
  }

  // Panel rect is physical; the panel lays itself out on the same rotated
  // screen, so in logical coordinates it is at the bottom.
  S->Blocked = GuiPhysicalToLogicalRect (S->Rotation, S->PhysW, S->PhysH, P);
}

STATIC
VOID
LogTree (
  IN GUI_WIDGET  *W,
  IN UINT32      *Sum,
  IN BOOLEAN     Print,
  IN GUI_RECT    Vis
  )
{
  GUI_WIDGET  *C;
  GUI_RECT    In;

  if ((W == NULL) || ((W->Flags & GUI_WF_HIDDEN) != 0)) {
    return;
  }

  // Only what can be touched: fully inside the visible area of its parents.
  In = GuiIntersect (Vis, W->Rect);
  if ((In.W <= 0) || (In.H <= 0)) {
    return;
  }

  if ((GuiIsFocusable (W) || ((W->Flags & GUI_WF_LOG) != 0)) && (In.H == W->Rect.H)) {
    *Sum = *Sum * 31 + (UINT32)W->Rect.X * 7 + (UINT32)W->Rect.Y * 13 + (UINT32)W->Rect.W + (UINT32)W->Rect.H * 3 + (UINT32)(UINTN)W;
    if (W->Text != NULL) {
      CONST CHAR16  *P;
      for (P = W->Text; *P != 0; P++) {
        *Sum = *Sum * 31 + *P;
      }
    }

    if (Print) {
      // Non-ASCII characters are written as \uXXXX (the debug port is ASCII).
      CHAR8         Txt[160];
      UINTN         N;
      CONST CHAR16  *P;

      N = 0;
      for (P = (W->Text != NULL) ? W->Text : L""; *P != 0 && N + 7 < sizeof (Txt); P++) {
        if ((*P >= 0x20) && (*P < 0x7F) && (*P != L'\\')) {
          Txt[N++] = (CHAR8)*P;
        } else {
          AsciiSPrint (&Txt[N], sizeof (Txt) - N, "\\u%04x", *P);
          N += 6;
        }
      }

      Txt[N] = 0;
      DEBUG ((DEBUG_ERROR, "GUILAYOUT %d %d %d %d %d %a\n", W->Rect.X, W->Rect.Y, W->Rect.W, W->Rect.H, (W->Flags & GUI_WF_DISABLED) ? 1 : 0, Txt));
    }
  }

  for (C = W->Child; C != NULL; C = C->Next) {
    LogTree (C, Sum, Print, In);
  }
}

/**
  Test support: when PcdGuiLayoutLog is TRUE, print the rectangles of the
  interactive widgets of Root whenever they change.
**/
VOID
GuiLogLayout (
  IN GUI_SCREEN  *S,
  IN GUI_WIDGET  *Root
  )
{
  STATIC UINT32  Last;
  UINT32         Sum;
  GUI_RECT       Vis;

  if (!FixedPcdGetBool (PcdGuiLayoutLog) || (Root == NULL)) {
    return;
  }

  Sum = 17;
  Vis = Root->Rect;
  if ((S->Blocked.W > 0) && (S->Blocked.H > 0)) {
    Vis.H = GUI_MIN (Vis.H, S->Blocked.Y - Vis.Y);
  }

  LogTree (Root, &Sum, FALSE, Vis);
  Sum = Sum * 31 + (UINT32)(UINTN)S->Focus;
  if (S->Focus != NULL) {
    Sum = Sum * 31 + (UINT32)S->Focus->Rect.X * 7 + (UINT32)S->Focus->Rect.Y * 13;
  }

  if (Sum == Last) {
    return;
  }

  Last = Sum;
  DEBUG ((DEBUG_ERROR, "GUILAYOUT BEGIN %d %d %d\n", S->W, S->H, S->Rotation));
  LogTree (Root, &Sum, TRUE, Vis);
  if (S->Focus != NULL) {
    // Keyboard focus (tests driving the UI with keys only).
    DEBUG ((DEBUG_ERROR, "GUILAYOUT FOCUS %d %d %d %d\n", S->Focus->Rect.X, S->Focus->Rect.Y, S->Focus->Rect.W, S->Focus->Rect.H));
  }

  DEBUG ((DEBUG_ERROR, "GUILAYOUT END\n"));
}

VOID
EFIAPI
GuiRefresh (
  IN GUI_SCREEN  *S
  )
{
  GuiPanelSync (S);
  GuiPaintBase (S);
  PaintCursor (S);
  GuiFlush (S);
  GuiLogLayout (S, S->Root);
}

//
// ------------------------------------------------------------------ input
//
STATIC
VOID
PhysToLogical (
  IN  GUI_SCREEN  *S,
  IN  INT32       Px,
  IN  INT32       Py,
  OUT INT32       *Lx,
  OUT INT32       *Ly
  )
{
  switch (S->Rotation) {
    case 90:
      *Lx = Py;
      *Ly = S->PhysW - 1 - Px;
      break;
    case 180:
      *Lx = S->PhysW - 1 - Px;
      *Ly = S->PhysH - 1 - Py;
      break;
    case 270:
      *Lx = S->PhysH - 1 - Py;
      *Ly = Px;
      break;
    default:
      *Lx = Px;
      *Ly = Py;
      break;
  }
}

STATIC
BOOLEAN
PointerTransition (
  IN  GUI_SCREEN  *S,
  IN  INT32       Lx,
  IN  INT32       Ly,
  IN  BOOLEAN     Down,
  OUT GUI_EVENT   *E
  )
{
  BOOLEAN  Moved;

  Moved = (BOOLEAN)((Lx != S->PtrX) || (Ly != S->PtrY));
  ZeroMem (E, sizeof (*E));
  E->X = Lx;
  E->Y = Ly;
  if (Down && !S->PtrDown) {
    E->Type    = GuiEvtPointerDown;
    S->DownX   = Lx;
    S->DownY   = Ly;
  } else if (!Down && S->PtrDown) {
    E->Type = GuiEvtPointerUp;
  } else if (Moved) {
    E->Type = GuiEvtPointerMove;       // drag, or a hover move of the mouse cursor
  } else {
    return FALSE;
  }

  S->PtrDown = Down;
  S->PtrX    = Lx;
  S->PtrY    = Ly;
  return TRUE;
}

//
// Pointer sampling: a 10 ms timer samples the pointer devices and queues
// transitions, so a quick tap is not lost while the application is busy
// painting (pointer protocols only report the current state).
//
#define PTR_QUEUE  64

typedef struct {
  GUI_EVENT_TYPE    Type;
  INT32             X;
  INT32             Y;
  BOOLEAN           Down;
} PTR_SAMPLE;

STATIC GUI_SCREEN  *mSampled;
STATIC EFI_EVENT   mSampleTimer;
STATIC PTR_SAMPLE  mQueue[PTR_QUEUE];
STATIC UINTN       mHead;
STATIC UINTN       mTail;
STATIC BOOLEAN     mLastDown;
STATIC INT32       mLastX;
STATIC INT32       mLastY;
STATIC BOOLEAN     mMouse;
STATIC BOOLEAN     mMouseDown;

STATIC
VOID
QueuePush (
  IN GUI_EVENT_TYPE  Type,
  IN INT32           X,
  IN INT32           Y,
  IN BOOLEAN         Down
  )
{
  UINTN  Next;

  // Coalesce consecutive moves.
  if ((Type == GuiEvtPointerMove) && (mHead != mTail)) {
    UINTN  Prev = (mTail + PTR_QUEUE - 1) % PTR_QUEUE;
    if (mQueue[Prev].Type == GuiEvtPointerMove) {
      mQueue[Prev].X = X;
      mQueue[Prev].Y = Y;
      return;
    }
  }

  Next = (mTail + 1) % PTR_QUEUE;
  if (Next == mHead) {
    return;   // full: drop
  }

  if (FixedPcdGetBool (PcdGuiLayoutLog) && (Type != GuiEvtPointerMove)) {
    DEBUG ((DEBUG_ERROR, "GUIPTR %a %d %d\n", (Type == GuiEvtPointerDown) ? "down" : "up", X, Y));
  }

  mQueue[mTail].Type = Type;
  mQueue[mTail].X    = X;
  mQueue[mTail].Y    = Y;
  mQueue[mTail].Down = Down;
  mTail              = Next;
}

STATIC
VOID
Sample (
  IN GUI_SCREEN  *S,
  IN INT32       Lx,
  IN INT32       Ly,
  IN BOOLEAN     Down
  )
{
  if (Down && !mLastDown) {
    QueuePush (GuiEvtPointerDown, Lx, Ly, TRUE);
  } else if (!Down && mLastDown) {
    if ((Lx != mLastX) || (Ly != mLastY)) {
      QueuePush (GuiEvtPointerMove, Lx, Ly, TRUE);
    }

    QueuePush (GuiEvtPointerUp, Lx, Ly, FALSE);
  } else if ((Lx != mLastX) || (Ly != mLastY)) {
    QueuePush (GuiEvtPointerMove, Lx, Ly, Down);
  }

  mLastDown = Down;
  mLastX    = Lx;
  mLastY    = Ly;
}

STATIC
VOID
EFIAPI
SampleTimer (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  GUI_SCREEN                  *S;
  EFI_ABSOLUTE_POINTER_STATE  As;
  EFI_SIMPLE_POINTER_STATE    Ss;
  EFI_ABSOLUTE_POINTER_MODE   *M;
  UINTN                       I;
  INT32                       Px;
  INT32                       Py;
  INT32                       Lx;
  INT32                       Ly;
  BOOLEAN                     Down;
  GUI_RECT                    P;

  S = mSampled;
  if (S == NULL) {
    return;
  }

  for (I = 0; I < S->AbsCount; I++) {
    if (EFI_ERROR (S->Abs[I]->GetState (S->Abs[I], &As))) {
      continue;
    }

    M  = S->Abs[I]->Mode;
    Px = (M->AbsoluteMaxX > M->AbsoluteMinX) ?
         (INT32)DivU64x64Remainder (MultU64x32 (As.CurrentX - M->AbsoluteMinX, (UINT32)S->PhysW), M->AbsoluteMaxX - M->AbsoluteMinX + 1, NULL) : 0;
    Py = (M->AbsoluteMaxY > M->AbsoluteMinY) ?
         (INT32)DivU64x64Remainder (MultU64x32 (As.CurrentY - M->AbsoluteMinY, (UINT32)S->PhysH), M->AbsoluteMaxY - M->AbsoluteMinY + 1, NULL) : 0;
    Down   = (BOOLEAN)((As.ActiveButtons & EFI_ABSP_TouchActive) != 0);
    mMouse = FALSE;
    // Touches on the input panel belong to the panel.
    if ((S->Panel != NULL) && !mLastDown && S->Panel->IsVisible (S->Panel) &&
        !EFI_ERROR (S->Panel->GetRect (S->Panel, &P)) && GuiInRect (P, Px, Py))
    {
      S->Panel->PointerEvent (S->Panel, Px, Py, Down);
      continue;
    }

    PhysToLogical (S, Px, Py, &Lx, &Ly);
    Sample (S, Lx, Ly, Down);
  }

  for (I = 0; I < S->PtrCount; I++) {
    if (EFI_ERROR (S->Ptr[I]->GetState (S->Ptr[I], &Ss))) {
      continue;
    }

    // Only real mouse activity counts: an idle mouse must not release a
    // touch that is in progress.
    if ((Ss.RelativeMovementX == 0) && (Ss.RelativeMovementY == 0) && (Ss.LeftButton == mMouseDown)) {
      continue;
    }

    mMouseDown = Ss.LeftButton;
    mMouse     = TRUE;
    Lx         = mLastX + (INT32)((S->Ptr[I]->Mode->ResolutionX != 0) ? Ss.RelativeMovementX * 8 / (INT32)S->Ptr[I]->Mode->ResolutionX : Ss.RelativeMovementX);
    Ly         = mLastY + (INT32)((S->Ptr[I]->Mode->ResolutionY != 0) ? Ss.RelativeMovementY * 8 / (INT32)S->Ptr[I]->Mode->ResolutionY : Ss.RelativeMovementY);
    Lx         = GUI_MAX (0, GUI_MIN (Lx, S->W - 1));
    Ly         = GUI_MAX (0, GUI_MIN (Ly, S->H - 1));
    Sample (S, Lx, Ly, Ss.LeftButton);
  }
}

STATIC
VOID
StartSampling (
  IN GUI_SCREEN  *S
  )
{
  if ((mSampled == S) && (mSampleTimer != NULL)) {
    return;
  }

  mSampled  = S;
  mHead     = 0;
  mTail     = 0;
  mLastDown = FALSE;
  mLastX    = S->W / 2;
  mLastY    = S->H / 2;
  if ((mSampleTimer == NULL) && ((S->AbsCount > 0) || (S->PtrCount > 0))) {
    if (!EFI_ERROR (gBS->CreateEvent (EVT_TIMER | EVT_NOTIFY_SIGNAL, TPL_CALLBACK, SampleTimer, NULL, &mSampleTimer))) {
      gBS->SetTimer (mSampleTimer, TimerPeriodic, 10 * 10000);
    }
  }
}

VOID
GuiStopSampling (
  VOID
  )
{
  if (mSampleTimer != NULL) {
    gBS->CloseEvent (mSampleTimer);
    mSampleTimer = NULL;
  }

  mSampled = NULL;
}

BOOLEAN
GuiPollInput (
  IN  GUI_SCREEN  *S,
  OUT GUI_EVENT   *E
  )
{
  EFI_STATUS    Status;
  EFI_KEY_DATA  K;
  EFI_TPL       Old;
  PTR_SAMPLE    Smp;
  BOOLEAN       Have;

  StartSampling (S);

  // Keyboard first.
  ZeroMem (&K, sizeof (K));
  Status = (S->InEx != NULL) ? S->InEx->ReadKeyStrokeEx (S->InEx, &K) : S->In->ReadKeyStroke (S->In, &K.Key);
  if (!EFI_ERROR (Status) && ((K.Key.ScanCode != SCAN_NULL) || (K.Key.UnicodeChar != CHAR_NULL))) {
    ZeroMem (E, sizeof (*E));
    E->Type = GuiEvtKey;
    if (K.Key.UnicodeChar == CHAR_LINEFEED) {
      K.Key.UnicodeChar = CHAR_CARRIAGE_RETURN;
    }

    CopyMem (&E->Key, &K, sizeof (K));
    return TRUE;
  }

  // Queued pointer samples.
  Old  = gBS->RaiseTPL (TPL_NOTIFY);
  Have = (BOOLEAN)(mHead != mTail);
  if (Have) {
    Smp   = mQueue[mHead];
    mHead = (mHead + 1) % PTR_QUEUE;
  }

  S->ShowCursor = mMouse;
  gBS->RestoreTPL (Old);
  if (!Have) {
    return FALSE;
  }

  return PointerTransition (S, Smp.X, Smp.Y, Smp.Down, E);
}

EFI_STATUS
GuiWaitInput (
  IN GUI_SCREEN  *S,
  IN UINTN       TimeoutMs
  )
{
  EFI_EVENT   Ev[4];
  UINTN       N;
  UINTN       Index;
  EFI_EVENT   Timer;
  EFI_STATUS  Status;

  N       = 0;
  Ev[N++] = (S->InEx != NULL) ? S->InEx->WaitForKeyEx : S->In->WaitForKey;
  if (S->AbsCount > 0) {
    Ev[N++] = S->Abs[0]->WaitForInput;
  }

  if (S->PtrCount > 0) {
    Ev[N++] = S->Ptr[0]->WaitForInput;
  }

  // Poll at least every 30 ms: not every pointer driver signals its event.
  if ((TimeoutMs == 0) || (TimeoutMs > 30)) {
    TimeoutMs = 30;
  }

  Status = gBS->CreateEvent (EVT_TIMER, 0, NULL, NULL, &Timer);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  gBS->SetTimer (Timer, TimerRelative, MultU64x32 (TimeoutMs, 10000));
  Ev[N++] = Timer;
  Status  = gBS->WaitForEvent (N, Ev, &Index);
  gBS->CloseEvent (Timer);
  if (!EFI_ERROR (Status) && (Index == N - 1)) {
    return EFI_TIMEOUT;
  }

  return Status;
}

STATIC
GUI_WIDGET *
FocusableAncestor (
  IN GUI_WIDGET  *W
  )
{
  for ( ; W != NULL; W = W->Parent) {
    if (GuiIsFocusable (W) && ((W->Flags & GUI_WF_DISABLED) == 0 || TRUE)) {
      return W;
    }
  }

  return NULL;
}

STATIC
BOOLEAN
IsAncestor (
  IN GUI_WIDGET  *A,
  IN GUI_WIDGET  *W
  )
{
  for ( ; W != NULL; W = W->Parent) {
    if (W == A) {
      return TRUE;
    }
  }

  return FALSE;
}

//
// Keyboard focus movement for keys no widget handled: Tab / Shift+Tab walk
// the focus stops in tree order, arrows move to the nearest stop in that
// direction. A list is one stop (its selected row): inside it the arrows
// move the selection.
//
#define MAX_STOPS  128

STATIC
VOID
CollectStops (
  IN     GUI_WIDGET  *W,
  IN OUT GUI_WIDGET  **Stops,
  IN OUT UINTN       *Count
  )
{
  GUI_WIDGET  *C;
  GUI_WIDGET  *Rep;

  if ((W == NULL) || ((W->Flags & GUI_WF_HIDDEN) != 0) || (*Count >= MAX_STOPS)) {
    return;
  }

  if (W->Class == &gGuiListClass) {
    Rep = ((GUI_LIST *)W)->Sel;
    if ((Rep == NULL) || !GuiIsFocusable (Rep)) {
      for (Rep = W->Child; Rep != NULL && !GuiIsFocusable (Rep); Rep = Rep->Next) {
      }
    }

    if (Rep != NULL) {
      Stops[(*Count)++] = Rep;
    }

    return;
  }

  if (GuiIsFocusable (W) && ((W->Flags & GUI_WF_DISABLED) == 0) && (W->Rect.W > 0) && (W->Rect.H > 0)) {
    Stops[(*Count)++] = W;
  }

  for (C = W->Child; C != NULL; C = C->Next) {
    CollectStops (C, Stops, Count);
  }
}

STATIC
VOID
FocusStop (
  IN GUI_SCREEN  *S,
  IN GUI_WIDGET  *W
  )
{
  if ((W->Parent != NULL) && (W->Parent->Class == &gGuiListClass)) {
    GuiListSelect (S, W->Parent, W);     // also scrolls it into view
  } else {
    GuiSetFocus (S, W);
  }
}

STATIC
BOOLEAN
MoveFocus (
  IN GUI_SCREEN  *S,
  IN GUI_WIDGET  *Root,
  IN UINT16      Scan,
  IN INTN        TabDir
  )
{
  GUI_WIDGET  **Stops;
  UINTN       Count;
  UINTN       I;
  UINTN       Cur;
  GUI_WIDGET  *Best;
  INT32       Cx;
  INT32       Cy;
  INT32       Dx;
  INT32       Dy;
  INT32       Main;
  INT32       Side;
  INT32       Score;
  INT32       BestScore;

  Stops = AllocatePool (MAX_STOPS * sizeof (GUI_WIDGET *));
  if (Stops == NULL) {
    return FALSE;
  }

  Count = 0;
  CollectStops (Root, Stops, &Count);
  Cur = Count;
  for (I = 0; I < Count; I++) {
    if ((Stops[I] == S->Focus) || ((S->Focus != NULL) && (S->Focus->Parent == Stops[I]->Parent) &&
                                   (Stops[I]->Parent != NULL) && (Stops[I]->Parent->Class == &gGuiListClass)))
    {
      Cur = I;
      break;
    }
  }

  Best = NULL;
  if (Count == 0) {
    // nothing to focus
  } else if (TabDir != 0) {
    if (Cur == Count) {
      Best = Stops[(TabDir > 0) ? 0 : Count - 1];
    } else {
      Best = Stops[(Cur + Count + TabDir) % Count];
    }
  } else if (Cur == Count) {
    Best = Stops[0];
  } else {
    Cx        = Stops[Cur]->Rect.X + Stops[Cur]->Rect.W / 2;
    Cy        = Stops[Cur]->Rect.Y + Stops[Cur]->Rect.H / 2;
    BestScore = MAX_INT32;
    for (I = 0; I < Count; I++) {
      if (I == Cur) {
        continue;
      }

      Dx = Stops[I]->Rect.X + Stops[I]->Rect.W / 2 - Cx;
      Dy = Stops[I]->Rect.Y + Stops[I]->Rect.H / 2 - Cy;
      switch (Scan) {
        case SCAN_UP:    Main = -Dy;
          Side = Dx;
          break;
        case SCAN_DOWN:  Main = Dy;
          Side = Dx;
          break;
        case SCAN_LEFT:  Main = -Dx;
          Side = Dy;
          break;
        default:         Main = Dx;
          Side = Dy;
          break;
      }

      if (Main <= 0) {
        continue;
      }

      Score = Main + 2 * ((Side < 0) ? -Side : Side);
      if (Score < BestScore) {
        BestScore = Score;
        Best      = Stops[I];
      }
    }
  }

  FreePool (Stops);
  if (Best == NULL) {
    return FALSE;
  }

  FocusStop (S, Best);
  return TRUE;
}

VOID
GuiDeliver (
  IN GUI_SCREEN  *S,
  IN GUI_WIDGET  *Root,
  IN GUI_EVENT   *E
  )
{
  GUI_WIDGET  *Hit;
  GUI_WIDGET  *Tap;
  GUI_EVENT   A;

  if (E->Type == GuiEvtKey) {
    S->KeyboardMode = TRUE;
  } else if ((E->Type == GuiEvtPointerDown) || (E->Type == GuiEvtPointerUp)) {
    S->KeyboardMode = FALSE;
  }

  switch (E->Type) {
    case GuiEvtPointerDown:
      S->Dragging = FALSE;
      Hit         = GuiHitTest (Root, E->X, E->Y);
      S->Pressed  = Hit;
      if (Hit != NULL) {
        GuiDispatch (S, Hit, E);
      }

      break;

    case GuiEvtPointerMove:
      if ((S->Pressed != NULL) &&
          ((E->Y - S->DownY > DRAG_THRESHOLD) || (S->DownY - E->Y > DRAG_THRESHOLD) ||
           (E->X - S->DownX > DRAG_THRESHOLD) || (S->DownX - E->X > DRAG_THRESHOLD)))
      {
        S->Dragging = TRUE;
      }

      if (S->Pressed != NULL) {
        GuiDispatch (S, S->Pressed, E);
      }

      break;

    case GuiEvtPointerUp:
      Hit = S->Pressed;
      if (Hit != NULL) {
        GuiDispatch (S, Hit, E);
      }

      S->Pressed = NULL;
      if ((Hit != NULL) && !S->Dragging) {
        Tap = FocusableAncestor (Hit);
        if ((Tap != NULL) && IsAncestor (Root, Tap) && GuiInRect (Tap->Rect, E->X, E->Y)) {
          GuiSetFocus (S, Tap);
          ZeroMem (&A, sizeof (A));
          A.Type   = GuiEvtActivate;
          A.Source = Tap;
          GuiDispatch (S, Tap, &A);
        }
      }

      S->Dragging = FALSE;
      break;

    case GuiEvtKey:
      Hit = ((S->Focus != NULL) && IsAncestor (Root, S->Focus)) ? S->Focus : Root;
      if (GuiDispatch (S, Hit, E)) {
        break;
      }

      if (GuiKeyIs (&E->Key, SCAN_ESC, 0)) {
        GuiEmit (S, Root, GuiEvtCancel, 0);
      } else if (GuiKeyIs (&E->Key, SCAN_NULL, CHAR_TAB)) {
        MoveFocus (
          S,
          Root,
          SCAN_NULL,
          (((E->Key.KeyState.KeyShiftState & EFI_SHIFT_STATE_VALID) != 0) &&
           ((E->Key.KeyState.KeyShiftState & (EFI_LEFT_SHIFT_PRESSED | EFI_RIGHT_SHIFT_PRESSED)) != 0)) ? -1 : 1
          );
      } else if ((E->Key.Key.ScanCode == SCAN_UP) || (E->Key.Key.ScanCode == SCAN_DOWN) ||
                 (E->Key.Key.ScanCode == SCAN_LEFT) || (E->Key.Key.ScanCode == SCAN_RIGHT))
      {
        MoveFocus (S, Root, E->Key.Key.ScanCode, 0);
      }

      break;

    default:
      GuiDispatch (S, Root, E);
      break;
  }
}

STATIC
GUI_WIDGET *
FirstFocusable (
  IN GUI_WIDGET  *W
  )
{
  GUI_WIDGET  *C;
  GUI_WIDGET  *F;

  if (W == NULL) {
    return NULL;
  }

  if (GuiIsFocusable (W)) {
    return W;
  }

  for (C = W->Child; C != NULL; C = C->Next) {
    F = FirstFocusable (C);
    if (F != NULL) {
      return F;
    }
  }

  return NULL;
}

UINTN
EFIAPI
GuiRun (
  IN GUI_SCREEN  *S,
  IN UINTN       TimerMs
  )
{
  GUI_EVENT  E;
  UINTN      Idle;

  S->Quit = FALSE;
  if ((S->Focus == NULL) && (S->Root != NULL)) {
    GuiSetFocus (S, FirstFocusable (S->Root));
  }

  Idle = 0;
  GuiRefresh (S);
  while (!S->Quit) {
    if (!GuiPollInput (S, &E)) {
      if (GuiWaitInput (S, 30) == EFI_TIMEOUT) {
        Idle += 30;
        if ((TimerMs > 0) && (Idle >= TimerMs)) {
          Idle = 0;
          ZeroMem (&E, sizeof (E));
          E.Type = GuiEvtTimer;
          GuiDispatch (S, S->Root, &E);
          GuiRefresh (S);
        }
      }

      continue;
    }

    Idle = 0;
    GuiDeliver (S, S->Root, &E);
    GuiRefresh (S);
  }

  return S->ExitCode;
}

BOOLEAN
EFIAPI
GuiKeyIs (
  IN CONST EFI_KEY_DATA  *K,
  IN UINT16              Scan,
  IN CHAR16              Ch
  )
{
  if (Scan != SCAN_NULL) {
    return (BOOLEAN)(K->Key.ScanCode == Scan);
  }

  return (BOOLEAN)(K->Key.ScanCode == SCAN_NULL && K->Key.UnicodeChar == Ch);
}
