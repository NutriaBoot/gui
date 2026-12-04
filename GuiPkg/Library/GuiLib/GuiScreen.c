/** @file
  GuiLib surface: back buffer, anti-aliased primitives, text, rotation and
  differential flush through GOP Blt.

  Copyright (c) 2026, edk2-gui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "GuiInternal.h"

STATIC EFI_GRAPHICS_OUTPUT_BLT_PIXEL  *mFront;

STATIC CONST GUI_STRINGS  mDefaultStrings = {
  L"OK", L"Cancel", L"Yes", L"No", L"Range: %ld - %ld", L"Too short", L"Too long", L"Out of range", L"Up", L"Down"
};

VOID
EFIAPI
GuiThemeDefault (
  OUT GUI_THEME  *T
  )
{
  // Light, Surface-like palette.
  T->Color[GuiColBackground]     = GUI_RGB (0xF3, 0xF3, 0xF3);
  T->Color[GuiColSidebar]        = GUI_RGB (0x1F, 0x1F, 0x1F);
  T->Color[GuiColSidebarText]    = GUI_RGB (0xE6, 0xE6, 0xE6);
  T->Color[GuiColSidebarSel]     = GUI_RGB (0x00, 0x67, 0xC0);
  T->Color[GuiColSidebarSelText] = GUI_RGB (0xFF, 0xFF, 0xFF);
  T->Color[GuiColText]           = GUI_RGB (0x1A, 0x1A, 0x1A);
  T->Color[GuiColTextDim]        = GUI_RGB (0x5F, 0x5F, 0x5F);    // 5.9:1 on the background
  T->Color[GuiColAccent]         = GUI_RGB (0x00, 0x67, 0xC0);
  T->Color[GuiColAccentText]     = GUI_RGB (0xFF, 0xFF, 0xFF);
  T->Color[GuiColRow]            = GUI_RGB (0xFF, 0xFF, 0xFF);
  T->Color[GuiColRowPressed]     = GUI_RGB (0xE0, 0xE0, 0xE0);
  T->Color[GuiColRowFocus]       = GUI_RGB (0xE5, 0xF1, 0xFB);
  T->Color[GuiColDivider]        = GUI_RGB (0xE5, 0xE5, 0xE5);
  T->Color[GuiColToggleOn]       = GUI_RGB (0x00, 0x67, 0xC0);
  T->Color[GuiColToggleOff]      = GUI_RGB (0x80, 0x80, 0x80);    // 3.9:1 on white (control edge)
  T->Color[GuiColKnob]           = GUI_RGB (0xFF, 0xFF, 0xFF);
  T->Color[GuiColDialog]         = GUI_RGB (0xFF, 0xFF, 0xFF);
  T->Color[GuiColOverlay]        = GUI_ARGB (0x80, 0x00, 0x00, 0x00);
  T->Color[GuiColError]          = GUI_RGB (0xC4, 0x2B, 0x1C);
  T->Color[GuiColEdit]           = GUI_RGB (0xF9, 0xF9, 0xF9);
  T->Color[GuiColTitleBar]       = GUI_RGB (0xF3, 0xF3, 0xF3);
  T->Color[GuiColTitleText]      = GUI_RGB (0x1A, 0x1A, 0x1A);
  T->RowHeight                   = 60;
  T->Pad                         = 24;
  T->Radius                      = 8;
  T->SidebarWidth                = 300;
  T->TitleHeight                 = 72;
  T->ButtonHeight                = 52;
}

EFI_STATUS
EFIAPI
GuiScreenInit (
  OUT GUI_SCREEN  *S,
  IN  UINT32      Rotation
  )
{
  EFI_STATUS  Status;
  UINTN       N;

  ZeroMem (S, sizeof (*S));
  Status = gBS->HandleProtocol (gST->ConsoleOutHandle, &gEfiGraphicsOutputProtocolGuid, (VOID **)&S->Gop);
  if (EFI_ERROR (Status)) {
    Status = gBS->LocateProtocol (&gEfiGraphicsOutputProtocolGuid, NULL, (VOID **)&S->Gop);
    if (EFI_ERROR (Status)) {
      return EFI_UNSUPPORTED;
    }
  }

  S->PhysW    = (INT32)S->Gop->Mode->Info->HorizontalResolution;
  S->PhysH    = (INT32)S->Gop->Mode->Info->VerticalResolution;
  S->Rotation = ((Rotation % 360) / 90) * 90;
  if ((S->Rotation == 90) || (S->Rotation == 270)) {
    S->W = S->PhysH;
    S->H = S->PhysW;
  } else {
    S->W = S->PhysW;
    S->H = S->PhysH;
  }

  N       = (UINTN)S->W * (UINTN)S->H;
  S->Back = AllocateZeroPool (N * sizeof (EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
  S->Tmp  = AllocateZeroPool (N * sizeof (EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
  mFront  = AllocateZeroPool (N * sizeof (EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
  if ((S->Back == NULL) || (S->Tmp == NULL) || (mFront == NULL)) {
    GuiScreenFini (S);
    return EFI_OUT_OF_RESOURCES;
  }

  S->In = gST->ConIn;
  gBS->HandleProtocol (gST->ConsoleInHandle, &gEfiSimpleTextInputExProtocolGuid, (VOID **)&S->InEx);
  // ConSplitter aggregates all pointer devices on the console input handle.
  S->Abs = AllocateZeroPool (sizeof (EFI_ABSOLUTE_POINTER_PROTOCOL *));
  S->Ptr = AllocateZeroPool (sizeof (EFI_SIMPLE_POINTER_PROTOCOL *));
  if ((S->Abs != NULL) && !EFI_ERROR (gBS->HandleProtocol (gST->ConsoleInHandle, &gEfiAbsolutePointerProtocolGuid, (VOID **)&S->Abs[0]))) {
    S->AbsCount = 1;
  }

  if ((S->Ptr != NULL) && !EFI_ERROR (gBS->HandleProtocol (gST->ConsoleInHandle, &gEfiSimplePointerProtocolGuid, (VOID **)&S->Ptr[0]))) {
    S->PtrCount = 1;
  }

  if (!EFI_ERROR (gBS->LocateProtocol (&gGuiInputPanelProtocolGuid, NULL, (VOID **)&S->Panel))) {
    S->Panel->Attach (S->Panel, TRUE);
  } else {
    S->Panel = NULL;
  }

  GuiThemeDefault (&S->Theme);
  CopyMem (&S->Str, &mDefaultStrings, sizeof (S->Str));
  S->Clip.W     = S->W;
  S->Clip.H     = S->H;
  S->PtrX       = S->W / 2;
  S->PtrY       = S->H / 2;
  S->FullRedraw = TRUE;
  gST->ConOut->EnableCursor (gST->ConOut, FALSE);
  return EFI_SUCCESS;
}

VOID
EFIAPI
GuiScreenFini (
  IN GUI_SCREEN  *S
  )
{
  GuiStopSampling ();
  if (S->Panel != NULL) {
    S->Panel->Hide (S->Panel);
    S->Panel->Attach (S->Panel, FALSE);
  }

  if (S->Back != NULL) {
    FreePool (S->Back);
  }

  if (S->Tmp != NULL) {
    FreePool (S->Tmp);
  }

  if (mFront != NULL) {
    FreePool (mFront);
    mFront = NULL;
  }

  if (S->Abs != NULL) {
    FreePool (S->Abs);
  }

  if (S->Ptr != NULL) {
    FreePool (S->Ptr);
  }

  ZeroMem (S, sizeof (*S));
  gST->ConOut->SetAttribute (gST->ConOut, EFI_TEXT_ATTR (EFI_LIGHTGRAY, EFI_BLACK));
  gST->ConOut->ClearScreen (gST->ConOut);
}

EFI_STATUS
EFIAPI
GuiSurfaceInit (
  OUT GUI_SCREEN  *S,
  IN  INT32       W,
  IN  INT32       H
  )
{
  ZeroMem (S, sizeof (*S));
  if (EFI_ERROR (gBS->LocateProtocol (&gEfiGraphicsOutputProtocolGuid, NULL, (VOID **)&S->Gop))) {
    return EFI_UNSUPPORTED;
  }

  S->PhysW = (INT32)S->Gop->Mode->Info->HorizontalResolution;
  S->PhysH = (INT32)S->Gop->Mode->Info->VerticalResolution;
  S->W     = W;
  S->H     = H;
  S->Back  = AllocateZeroPool ((UINTN)W * H * sizeof (EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
  if (S->Back == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  GuiThemeDefault (&S->Theme);
  CopyMem (&S->Str, &mDefaultStrings, sizeof (S->Str));
  S->Clip.W = W;
  S->Clip.H = H;
  return EFI_SUCCESS;
}

VOID
EFIAPI
GuiSurfaceFini (
  IN GUI_SCREEN  *S
  )
{
  if (S->Back != NULL) {
    FreePool (S->Back);
  }

  ZeroMem (S, sizeof (*S));
}

VOID
EFIAPI
GuiSurfaceBlt (
  IN GUI_SCREEN  *S,
  IN INT32       X,
  IN INT32       Y
  )
{
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL  *T;
  GUI_RECT                       P;
  INT32                          Lx;
  INT32                          Ly;
  INT32                          Px;
  INT32                          Py;

  if ((S->Gop == NULL) || (S->Back == NULL)) {
    return;
  }

  if (S->Rotation == 0) {
    S->Gop->Blt (S->Gop, S->Back, EfiBltBufferToVideo, 0, 0, X, Y, S->W, S->H, S->W * sizeof (EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
    return;
  }

  // Rotated surface: (X, Y) is a position on the rotated (logical) screen.
  P.X = X;
  P.Y = Y;
  P.W = S->W;
  P.H = S->H;
  P   = GuiLogicalToPhysicalRect (S->Rotation, S->PhysW, S->PhysH, P);
  T   = AllocatePool ((UINTN)P.W * P.H * sizeof (EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
  if (T == NULL) {
    return;
  }

  for (Ly = 0; Ly < S->H; Ly++) {
    for (Lx = 0; Lx < S->W; Lx++) {
      switch (S->Rotation) {
        case 90:
          Px = S->PhysW - 1 - (Y + Ly);
          Py = X + Lx;
          break;
        case 180:
          Px = S->PhysW - 1 - (X + Lx);
          Py = S->PhysH - 1 - (Y + Ly);
          break;
        default:   // 270
          Px = Y + Ly;
          Py = S->PhysH - 1 - (X + Lx);
          break;
      }

      T[(Py - P.Y) * P.W + (Px - P.X)] = S->Back[Ly * S->W + Lx];
    }
  }

  S->Gop->Blt (S->Gop, T, EfiBltBufferToVideo, 0, 0, P.X, P.Y, P.W, P.H, P.W * sizeof (EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
  FreePool (T);
}

GUI_RECT
EFIAPI
GuiLogicalToPhysicalRect (
  IN UINT32    Rotation,
  IN INT32     PhysW,
  IN INT32     PhysH,
  IN GUI_RECT  R
  )
{
  GUI_RECT  P;

  switch (Rotation) {
    case 90:
      P.X = PhysW - (R.Y + R.H);
      P.Y = R.X;
      P.W = R.H;
      P.H = R.W;
      break;
    case 180:
      P.X = PhysW - (R.X + R.W);
      P.Y = PhysH - (R.Y + R.H);
      P.W = R.W;
      P.H = R.H;
      break;
    case 270:
      P.X = R.Y;
      P.Y = PhysH - (R.X + R.W);
      P.W = R.H;
      P.H = R.W;
      break;
    default:
      P = R;
      break;
  }

  return P;
}

GUI_RECT
EFIAPI
GuiPhysicalToLogicalRect (
  IN UINT32    Rotation,
  IN INT32     PhysW,
  IN INT32     PhysH,
  IN GUI_RECT  P
  )
{
  GUI_RECT  R;

  switch (Rotation) {
    case 90:
      R.X = P.Y;
      R.Y = PhysW - (P.X + P.W);
      R.W = P.H;
      R.H = P.W;
      break;
    case 180:
      R.X = PhysW - (P.X + P.W);
      R.Y = PhysH - (P.Y + P.H);
      R.W = P.W;
      R.H = P.H;
      break;
    case 270:
      R.X = PhysH - (P.Y + P.H);
      R.Y = P.X;
      R.W = P.H;
      R.H = P.W;
      break;
    default:
      R = P;
      break;
  }

  return R;
}

VOID
EFIAPI
GuiPhysicalToLogicalPoint (
  IN  UINT32  Rotation,
  IN  INT32   PhysW,
  IN  INT32   PhysH,
  IN  INT32   Px,
  IN  INT32   Py,
  OUT INT32   *Lx,
  OUT INT32   *Ly
  )
{
  switch (Rotation) {
    case 90:
      *Lx = Py;
      *Ly = PhysW - 1 - Px;
      break;
    case 180:
      *Lx = PhysW - 1 - Px;
      *Ly = PhysH - 1 - Py;
      break;
    case 270:
      *Lx = PhysH - 1 - Py;
      *Ly = Px;
      break;
    default:
      *Lx = Px;
      *Ly = Py;
      break;
  }
}

VOID
EFIAPI
GuiInvalidate (
  IN GUI_SCREEN  *S
  )
{
  S->FullRedraw = TRUE;
}

GUI_RECT
GuiIntersect (
  IN GUI_RECT  A,
  IN GUI_RECT  B
  )
{
  GUI_RECT  R;
  INT32     X1;
  INT32     Y1;

  R.X = GUI_MAX (A.X, B.X);
  R.Y = GUI_MAX (A.Y, B.Y);
  X1  = GUI_MIN (A.X + A.W, B.X + B.W);
  Y1  = GUI_MIN (A.Y + A.H, B.Y + B.H);
  R.W = GUI_MAX (0, X1 - R.X);
  R.H = GUI_MAX (0, Y1 - R.Y);
  return R;
}

BOOLEAN
GuiInRect (
  IN GUI_RECT  R,
  IN INT32     X,
  IN INT32     Y
  )
{
  return (BOOLEAN)(X >= R.X && Y >= R.Y && X < R.X + R.W && Y < R.Y + R.H);
}

//
// ------------------------------------------------------------- pixels
//
STATIC
VOID
Blend (
  IN EFI_GRAPHICS_OUTPUT_BLT_PIXEL  *P,
  IN GUI_COLOR                      C,
  IN UINT32                         Alpha       ///< 0..255, multiplied with C's alpha
  )
{
  UINT32  A;

  A = (Alpha * (C >> 24)) / 255;
  if (A >= 255) {
    P->Red   = (UINT8)(C >> 16);
    P->Green = (UINT8)(C >> 8);
    P->Blue  = (UINT8)C;
    return;
  }

  if (A == 0) {
    return;
  }

  P->Red   = (UINT8)((((C >> 16) & 0xFF) * A + P->Red * (255 - A)) / 255);
  P->Green = (UINT8)((((C >> 8) & 0xFF) * A + P->Green * (255 - A)) / 255);
  P->Blue  = (UINT8)(((C & 0xFF) * A + P->Blue * (255 - A)) / 255);
}

STATIC
VOID
Plot (
  IN GUI_SCREEN  *S,
  IN INT32       X,
  IN INT32       Y,
  IN GUI_COLOR   C,
  IN UINT32      Alpha
  )
{
  if (!GuiInRect (S->Clip, X, Y) || (X < 0) || (Y < 0) || (X >= S->W) || (Y >= S->H)) {
    return;
  }

  Blend (&S->Back[Y * S->W + X], C, Alpha);
}

VOID
EFIAPI
GuiFillRect (
  IN GUI_SCREEN  *S,
  IN GUI_RECT    R,
  IN GUI_COLOR   C
  )
{
  GUI_RECT                       Full;
  INT32                          X;
  INT32                          Y;
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL  Px;

  Full.X = 0;
  Full.Y = 0;
  Full.W = S->W;
  Full.H = S->H;
  R      = GuiIntersect (GuiIntersect (R, S->Clip), Full);
  if ((R.W <= 0) || (R.H <= 0)) {
    return;
  }

  if ((C >> 24) == 0xFF) {
    Px.Red      = (UINT8)(C >> 16);
    Px.Green    = (UINT8)(C >> 8);
    Px.Blue     = (UINT8)C;
    Px.Reserved = 0;
    for (Y = R.Y; Y < R.Y + R.H; Y++) {
      for (X = R.X; X < R.X + R.W; X++) {
        S->Back[Y * S->W + X] = Px;
      }
    }

    return;
  }

  for (Y = R.Y; Y < R.Y + R.H; Y++) {
    for (X = R.X; X < R.X + R.W; X++) {
      Blend (&S->Back[Y * S->W + X], C, 255);
    }
  }
}

/**
  Coverage (0..255) of pixel (X,Y) by a rounded rectangle. 4x4 supersampling
  only on the corner squares keeps it cheap.
**/
STATIC
UINT32
RoundCoverage (
  IN GUI_RECT  R,
  IN INT32     Rad,
  IN INT32     X,
  IN INT32     Y
  )
{
  INT32   Cx;
  INT32   Cy;
  INT32   Sx;
  INT32   Sy;
  UINT32  Hit;
  INT32   Dx;
  INT32   Dy;

  if (!GuiInRect (R, X, Y)) {
    return 0;
  }

  if (Rad <= 0) {
    return 255;
  }

  if (X < R.X + Rad) {
    Cx = R.X + Rad;
  } else if (X >= R.X + R.W - Rad) {
    Cx = R.X + R.W - Rad;
  } else {
    return 255;
  }

  if (Y < R.Y + Rad) {
    Cy = R.Y + Rad;
  } else if (Y >= R.Y + R.H - Rad) {
    Cy = R.Y + R.H - Rad;
  } else {
    return 255;
  }

  // Corner: 4x4 supersampling; coordinates in 1/8 pixel, samples at
  // (X + (Sx + 0.5) / 4, Y + (Sy + 0.5) / 4); the arc center lies on a
  // pixel boundary.
  Hit = 0;
  for (Sy = 0; Sy < 4; Sy++) {
    for (Sx = 0; Sx < 4; Sx++) {
      Dx = X * 8 + Sx * 2 + 1 - Cx * 8;
      Dy = Y * 8 + Sy * 2 + 1 - Cy * 8;
      if ((UINT32)(Dx * Dx + Dy * Dy) <= (UINT32)(Rad * 8) * (UINT32)(Rad * 8)) {
        Hit++;
      }
    }
  }

  return Hit * 255 / 16;
}

VOID
EFIAPI
GuiFillRoundRect (
  IN GUI_SCREEN  *S,
  IN GUI_RECT    R,
  IN INT32       Radius,
  IN GUI_COLOR   C
  )
{
  GUI_RECT  Inner;
  INT32     X;
  INT32     Y;
  UINT32    Cov;

  Radius = GUI_MIN (Radius, GUI_MIN (R.W, R.H) / 2);
  if (Radius <= 0) {
    GuiFillRect (S, R, C);
    return;
  }

  // Middle band without corners.
  Inner.X = R.X;
  Inner.Y = R.Y + Radius;
  Inner.W = R.W;
  Inner.H = R.H - 2 * Radius;
  GuiFillRect (S, Inner, C);
  Inner.X = R.X + Radius;
  Inner.Y = R.Y;
  Inner.W = R.W - 2 * Radius;
  Inner.H = Radius;
  GuiFillRect (S, Inner, C);
  Inner.Y = R.Y + R.H - Radius;
  GuiFillRect (S, Inner, C);
  for (Y = 0; Y < Radius; Y++) {
    for (X = 0; X < Radius; X++) {
      Cov = RoundCoverage (R, Radius, R.X + X, R.Y + Y);
      Plot (S, R.X + X, R.Y + Y, C, Cov);
      Cov = RoundCoverage (R, Radius, R.X + R.W - 1 - X, R.Y + Y);
      Plot (S, R.X + R.W - 1 - X, R.Y + Y, C, Cov);
      Cov = RoundCoverage (R, Radius, R.X + X, R.Y + R.H - 1 - Y);
      Plot (S, R.X + X, R.Y + R.H - 1 - Y, C, Cov);
      Cov = RoundCoverage (R, Radius, R.X + R.W - 1 - X, R.Y + R.H - 1 - Y);
      Plot (S, R.X + R.W - 1 - X, R.Y + R.H - 1 - Y, C, Cov);
    }
  }
}

VOID
EFIAPI
GuiStrokeRoundRect (
  IN GUI_SCREEN  *S,
  IN GUI_RECT    R,
  IN INT32       Radius,
  IN INT32       Width,
  IN GUI_COLOR   C
  )
{
  GUI_RECT  In;
  INT32     X;
  INT32     Y;
  UINT32    Co;
  UINT32    Ci;
  INT32     Ri;

  Radius = GUI_MIN (Radius, GUI_MIN (R.W, R.H) / 2);
  In.X   = R.X + Width;
  In.Y   = R.Y + Width;
  In.W   = R.W - 2 * Width;
  In.H   = R.H - 2 * Width;
  Ri     = GUI_MAX (Radius - Width, 0);
  for (Y = R.Y; Y < R.Y + R.H; Y++) {
    // Only edges and corners need work.
    for (X = R.X; X < R.X + R.W; X++) {
      if ((Y >= In.Y + Ri) && (Y < In.Y + In.H - Ri) && (X >= In.X) && (X < In.X + In.W)) {
        X = In.X + In.W - 1;
        continue;
      }

      Co = RoundCoverage (R, Radius, X, Y);
      Ci = ((In.W > 0) && (In.H > 0)) ? RoundCoverage (In, Ri, X, Y) : 0;
      if (Co > Ci) {
        Plot (S, X, Y, C, Co - Ci);
      }
    }
  }
}

VOID
EFIAPI
GuiFillCircle (
  IN GUI_SCREEN  *S,
  IN INT32       Cx,
  IN INT32       Cy,
  IN INT32       Radius,
  IN GUI_COLOR   C
  )
{
  GUI_RECT  R;

  R.X = Cx - Radius;
  R.Y = Cy - Radius;
  R.W = Radius * 2;
  R.H = Radius * 2;
  GuiFillRoundRect (S, R, Radius, C);
}

VOID
EFIAPI
GuiLine (
  IN GUI_SCREEN  *S,
  IN INT32       X0,
  IN INT32       Y0,
  IN INT32       X1,
  IN INT32       Y1,
  IN GUI_COLOR   C
  )
{
  INT32  Dx;
  INT32  Dy;
  INT32  Sx;
  INT32  Sy;
  INT32  Err;
  INT32  E2;

  Dx  = (X1 > X0) ? X1 - X0 : X0 - X1;
  Dy  = (Y1 > Y0) ? Y0 - Y1 : Y1 - Y0;
  Sx  = (X0 < X1) ? 1 : -1;
  Sy  = (Y0 < Y1) ? 1 : -1;
  Err = Dx + Dy;
  for ( ; ;) {
    Plot (S, X0, Y0, C, 255);
    if ((X0 == X1) && (Y0 == Y1)) {
      break;
    }

    E2 = 2 * Err;
    if (E2 >= Dy) {
      Err += Dy;
      X0  += Sx;
    }

    if (E2 <= Dx) {
      Err += Dx;
      Y0  += Sy;
    }
  }
}

//
// ------------------------------------------------------------- text
//
STATIC
CONST GUI_GLYPH *
FindGlyph (
  IN CONST GUI_FONT  *F,
  IN CHAR16          Ch
  )
{
  INTN  Lo;
  INTN  Hi;
  INTN  Mid;

  Lo = 0;
  Hi = (INTN)F->Count - 1;
  while (Lo <= Hi) {
    Mid = (Lo + Hi) / 2;
    if (F->Glyphs[Mid].Code == Ch) {
      return &F->Glyphs[Mid];
    }

    if (F->Glyphs[Mid].Code < Ch) {
      Lo = Mid + 1;
    } else {
      Hi = Mid - 1;
    }
  }

  return NULL;
}

STATIC
CONST GUI_GLYPH *
GlyphOrFallback (
  IN CONST GUI_FONT  *F,
  IN CHAR16          Ch
  )
{
  CONST GUI_GLYPH  *G;

  G = FindGlyph (F, Ch);
  if (G == NULL) {
    G = FindGlyph (F, L'?');
  }

  return G;
}

INT32
EFIAPI
GuiTextHeight (
  IN GUI_FONT_ID  Font
  )
{
  return GuiFontGet (Font)->Height;
}

INT32
EFIAPI
GuiTextWidth (
  IN GUI_FONT_ID   Font,
  IN CONST CHAR16  *Str
  )
{
  CONST GUI_FONT   *F;
  CONST GUI_GLYPH  *G;
  INT32            W;

  F = GuiFontGet (Font);
  W = 0;
  for ( ; Str != NULL && *Str != 0 && *Str != L'\n'; Str++) {
    G = GlyphOrFallback (F, *Str);
    if (G != NULL) {
      W += G->Advance;
    }
  }

  return W;
}

STATIC
VOID
DrawGlyph (
  IN GUI_SCREEN       *S,
  IN CONST GUI_FONT   *F,
  IN CONST GUI_GLYPH  *G,
  IN INT32            X,
  IN INT32            Y,
  IN GUI_COLOR        C
  )
{
  INT32        Gx;
  INT32        Gy;
  UINTN        Stride;
  CONST UINT8  *Row;
  UINT32       A;

  Stride = ((UINTN)G->W + 1) / 2;
  for (Gy = 0; Gy < G->H; Gy++) {
    Row = F->Bits + G->Offset + Gy * Stride;
    for (Gx = 0; Gx < G->W; Gx++) {
      A = ((Gx & 1) == 0) ? (Row[Gx / 2] >> 4) : (Row[Gx / 2] & 0xF);
      if (A != 0) {
        Plot (S, X + G->OffX + Gx, Y + G->OffY + Gy, C, A * 17);
      }
    }
  }
}

INT32
EFIAPI
GuiDrawText (
  IN GUI_SCREEN    *S,
  IN INT32         X,
  IN INT32         Y,
  IN INT32         MaxW,
  IN GUI_FONT_ID   Font,
  IN CONST CHAR16  *Str,
  IN GUI_COLOR     C
  )
{
  CONST GUI_FONT   *F;
  CONST GUI_GLYPH  *G;
  CONST GUI_GLYPH  *Dot;
  INT32            Used;
  INT32            DotW;
  CONST CHAR16     *P;

  F = GuiFontGet (Font);
  if (Str == NULL) {
    return 0;
  }

  Dot  = FindGlyph (F, L'.');
  DotW = (Dot != NULL) ? Dot->Advance * 3 : 0;
  Used = 0;
  // Truncate with an ellipsis when the whole string does not fit.
  if ((MaxW > 0) && (GuiTextWidth (Font, Str) > MaxW)) {
    for (P = Str; *P != 0 && *P != L'\n'; P++) {
      G = GlyphOrFallback (F, *P);
      if (G == NULL) {
        continue;
      }

      if (Used + G->Advance + DotW > MaxW) {
        break;
      }

      DrawGlyph (S, F, G, X + Used, Y, C);
      Used += G->Advance;
    }

    if ((Dot != NULL) && (Used + DotW <= MaxW)) {
      DrawGlyph (S, F, Dot, X + Used, Y, C);
      DrawGlyph (S, F, Dot, X + Used + Dot->Advance, Y, C);
      DrawGlyph (S, F, Dot, X + Used + 2 * Dot->Advance, Y, C);
      Used += DotW;
    }

    return Used;
  }

  for (P = Str; *P != 0 && *P != L'\n'; P++) {
    G = GlyphOrFallback (F, *P);
    if (G == NULL) {
      continue;
    }

    DrawGlyph (S, F, G, X + Used, Y, C);
    Used += G->Advance;
  }

  return Used;
}

UINTN
EFIAPI
GuiDrawWrapped (
  IN GUI_SCREEN    *S,
  IN GUI_RECT      R,
  IN GUI_FONT_ID   Font,
  IN CONST CHAR16  *Str,
  IN GUI_COLOR     C,
  IN BOOLEAN       Draw
  )
{
  CONST GUI_FONT   *F;
  CONST GUI_GLYPH  *G;
  UINTN            Lines;
  CONST CHAR16     *Line;
  CONST CHAR16     *P;
  CONST CHAR16     *Space;
  INT32            W;
  CHAR16           *Buf;
  UINTN            N;

  if ((Str == NULL) || (R.W <= 0)) {
    return 0;
  }

  F     = GuiFontGet (Font);
  Lines = 0;
  Line  = Str;
  Buf   = AllocatePool ((StrLen (Str) + 1) * sizeof (CHAR16));
  if (Buf == NULL) {
    return 0;
  }

  while (*Line != 0) {
    W     = 0;
    Space = NULL;
    for (P = Line; *P != 0 && *P != L'\n'; P++) {
      G = GlyphOrFallback (F, *P);
      if ((G != NULL) && (W + G->Advance > R.W) && (P != Line)) {
        break;
      }

      if (*P == L' ') {
        Space = P;
      }

      W += (G != NULL) ? G->Advance : 0;
    }

    if ((*P != 0) && (*P != L'\n') && (Space != NULL) && (Space > Line)) {
      P = Space;     // break at the last space (CJK text breaks anywhere)
    }

    N = P - Line;
    if (Draw && ((INT32)((Lines + 1) * F->Height) <= R.H)) {
      CopyMem (Buf, Line, N * sizeof (CHAR16));
      Buf[N] = 0;
      GuiDrawText (S, R.X, R.Y + (INT32)Lines * F->Height, R.W, Font, Buf, C);
    }

    Lines++;
    Line = P;
    if ((*Line == L' ') || (*Line == L'\n')) {
      Line++;
    }
  }

  FreePool (Buf);
  return Lines;
}

//
// ------------------------------------------------------------- flush
//
STATIC
VOID
BltLogical (
  IN GUI_SCREEN  *S,
  IN GUI_RECT    R
  )
{
  INT32                          Lx;
  INT32                          Ly;
  INT32                          Px;
  INT32                          Py;
  INT32                          Pw;
  INT32                          Ph;
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL  *T;

  if ((R.W <= 0) || (R.H <= 0)) {
    return;
  }

  if (S->Rotation == 0) {
    S->Gop->Blt (S->Gop, S->Back, EfiBltBufferToVideo, R.X, R.Y, R.X, R.Y, R.W, R.H, S->W * sizeof (EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
    return;
  }

  T = S->Tmp;
  switch (S->Rotation) {
    case 90:
      Px = S->PhysW - (R.Y + R.H);
      Py = R.X;
      Pw = R.H;
      Ph = R.W;
      for (Ly = R.Y; Ly < R.Y + R.H; Ly++) {
        for (Lx = R.X; Lx < R.X + R.W; Lx++) {
          T[(Lx - R.X) * Pw + (R.Y + R.H - 1 - Ly)] = S->Back[Ly * S->W + Lx];
        }
      }

      break;
    case 180:
      Px = S->PhysW - (R.X + R.W);
      Py = S->PhysH - (R.Y + R.H);
      Pw = R.W;
      Ph = R.H;
      for (Ly = R.Y; Ly < R.Y + R.H; Ly++) {
        for (Lx = R.X; Lx < R.X + R.W; Lx++) {
          T[(R.Y + R.H - 1 - Ly) * Pw + (R.X + R.W - 1 - Lx)] = S->Back[Ly * S->W + Lx];
        }
      }

      break;
    default:   // 270
      Px = R.Y;
      Py = S->PhysH - (R.X + R.W);
      Pw = R.H;
      Ph = R.W;
      for (Ly = R.Y; Ly < R.Y + R.H; Ly++) {
        for (Lx = R.X; Lx < R.X + R.W; Lx++) {
          T[(R.X + R.W - 1 - Lx) * Pw + (Ly - R.Y)] = S->Back[Ly * S->W + Lx];
        }
      }

      break;
  }

  S->Gop->Blt (S->Gop, T, EfiBltBufferToVideo, 0, 0, Px, Py, Pw, Ph, Pw * sizeof (EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
}

VOID
EFIAPI
GuiFlush (
  IN GUI_SCREEN  *S
  )
{
  GUI_RECT  R;
  INT32     Y;
  INT32     X;
  INT32     MinX;
  INT32     MaxX;
  INT32     MinY;
  INT32     MaxY;
  UINT32    *B;
  UINT32    *F;
  INT32     Limit;

  Limit = S->H;
  if ((S->Blocked.W > 0) && (S->Blocked.H > 0)) {
    Limit = S->Blocked.Y;     // the panel owns the bottom area
  }

  if (S->FullRedraw) {
    R.X = 0;
    R.Y = 0;
    R.W = S->W;
    R.H = Limit;
    BltLogical (S, R);
    CopyMem (mFront, S->Back, (UINTN)S->W * Limit * sizeof (UINT32));
    S->FullRedraw = FALSE;
    return;
  }

  MinX = S->W;
  MaxX = -1;
  MinY = -1;
  MaxY = -1;
  for (Y = 0; Y < Limit; Y++) {
    B = (UINT32 *)&S->Back[Y * S->W];
    F = (UINT32 *)&mFront[Y * S->W];
    if (CompareMem (B, F, S->W * sizeof (UINT32)) == 0) {
      continue;
    }

    if (MinY < 0) {
      MinY = Y;
    }

    MaxY = Y;
    for (X = 0; X < MinX; X++) {
      if (B[X] != F[X]) {
        MinX = X;
        break;
      }
    }

    for (X = S->W - 1; X > MaxX; X--) {
      if (B[X] != F[X]) {
        MaxX = X;
        break;
      }
    }
  }

  if (MinY < 0) {
    return;
  }

  R.X = MinX;
  R.Y = MinY;
  R.W = MaxX - MinX + 1;
  R.H = MaxY - MinY + 1;
  BltLogical (S, R);
  for (Y = R.Y; Y < R.Y + R.H; Y++) {
    CopyMem (&mFront[Y * S->W + R.X], &S->Back[Y * S->W + R.X], R.W * sizeof (UINT32));
  }
}
