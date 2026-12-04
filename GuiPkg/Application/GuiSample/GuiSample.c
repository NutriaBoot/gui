/** @file
  GuiSample - standalone GuiLib demo (Surface-like settings screen) and the
  target of the touch-only acceptance test. Prints the final values on exit.

  Copyright (c) 2026, edk2-gui contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <Library/GuiLib.h>
#include <Library/UefiLib.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/PrintLib.h>
#include <Library/PcdLib.h>

STATIC CONST CHAR16  *mPages[]  = { L"Device", L"Security", L"Boot", L"Exit" };
STATIC CONST CHAR16  *mModes[]  = { L"Auto", L"On", L"Off" };
STATIC CONST CHAR16  *mBoot[]   = { L"USB Storage", L"Internal SSD", L"Network" };

typedef struct {
  GUI_SCREEN    S;
  GUI_WIDGET    *Side[4];
  GUI_WIDGET    *Lists[4];
  GUI_WIDGET    *Title;
  GUI_ROW       *Wifi;
  GUI_ROW       *Mode;
  GUI_ROW       *Bright;
  GUI_ROW       *Name;
  GUI_ROW       *Date;
  GUI_ROW       *Time;
  GUI_ROW       *Pw;
  GUI_ROW       *Order;
  UINTN         Page;
  BOOLEAN       Saved;
  UINTN         Actions;
} SAMPLE;

STATIC SAMPLE  mS;

STATIC
VOID
ShowPage (
  IN UINTN  Page
  )
{
  UINTN  I;

  mS.Page = Page;
  for (I = 0; I < 4; I++) {
    GuiSetFlag (mS.Lists[I], GUI_WF_HIDDEN, (BOOLEAN)(I != Page));
    GuiSetFlag (mS.Side[I], GUI_WF_SELECTED, (BOOLEAN)(I == Page));
  }

  GuiSetText (mS.Title, mPages[Page]);
}

STATIC
BOOLEAN
EFIAPI
OnEvent (
  IN GUI_WIDGET  *W,
  IN GUI_EVENT   *E,
  IN VOID        *Ctx
  )
{
  switch (E->Type) {
    case GuiEvtActivate:
      if ((E->Source->Tag >= 1) && (E->Source->Tag <= 4)) {
        ShowPage (E->Source->Tag - 1);
        return TRUE;
      }

      if (E->Source->Tag == 10) {
        mS.Actions++;
        GuiMessageBox (&mS.S, L"Restart", L"The device would restart now.", GuiMsgOk);
        return TRUE;
      }

      if (E->Source->Tag == 11) {
        if (GuiMessageBox (&mS.S, L"Save and exit", L"Save the settings and exit?", GuiMsgYesNo) == 0) {
          mS.Saved  = TRUE;
          mS.S.Quit = TRUE;
        }

        return TRUE;
      }

      if (E->Source->Tag == 12) {
        mS.S.Quit = TRUE;
        return TRUE;
      }

      return FALSE;
    case GuiEvtCancel:
      mS.S.Quit = TRUE;
      return TRUE;
    case GuiEvtKey:
      if (GuiKeyIs (&E->Key, SCAN_F10, 0)) {
        mS.Saved  = TRUE;
        mS.S.Quit = TRUE;
        return TRUE;
      }

      return FALSE;
    default:
      return FALSE;
  }
}

STATIC
GUI_ROW *
AddRow (
  IN UINTN         Page,
  IN GUI_ROW_KIND  Kind,
  IN CONST CHAR16  *Prompt,
  IN UINTN         Tag
  )
{
  GUI_ROW  *R;

  R           = GuiRowNew (Kind, Prompt);
  R->Base.Tag = Tag;
  GuiAppend (mS.Lists[Page], &R->Base);
  return R;
}

EFI_STATUS
EFIAPI
GuiSampleMain (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;
  GUI_WIDGET  *Root;
  GUI_WIDGET  *Side;
  GUI_WIDGET  *Content;
  GUI_WIDGET  *Head;
  GUI_ROW     *R;
  UINTN       I;

  ZeroMem (&mS, sizeof (mS));
  Status = GuiScreenInit (&mS.S, PcdGet32 (PcdGuiRotation));
  if (EFI_ERROR (Status)) {
    Print (L"GuiSample: no graphics output (%r)\n", Status);
    return Status;
  }

  Root = GuiContainerNew (GuiDirRow, 0, 0, 0);
  GuiSetHandler (Root, OnEvent, NULL);
  Side        = GuiContainerNew (GuiDirColumn, 0, 0, mS.S.Theme.Color[GuiColSidebar]);
  Side->PrefW = mS.S.Theme.SidebarWidth;
  GuiAppend (Root, Side);
  Head           = GuiLabelNew (L"   GuiPkg Sample", GuiLabelTitle);
  Head->PrefH    = 96;
  Head->UserData = (VOID *)(UINTN)GUI_RGB (0xFF, 0xFF, 0xFF);
  GuiAppend (Side, Head);
  for (I = 0; I < 4; I++) {
    mS.Side[I]        = GuiButtonNew (mPages[I], GuiButtonSidebar);
    mS.Side[I]->PrefH = 64;
    mS.Side[I]->Tag   = I + 1;
    GuiAppend (Side, mS.Side[I]);
  }

  Content        = GuiContainerNew (GuiDirColumn, 0, 0, 0);
  Content->PrefW = GUI_SIZE_FILL;
  GuiAppend (Root, Content);
  Head        = GuiContainerNew (GuiDirRow, 0, 0, 0);
  Head->PrefH = 96;
  GuiAppend (Head, GuiSpacerNew (20, 0));
  mS.Title        = GuiLabelNew (L"", GuiLabelTitle);
  mS.Title->PrefW = GUI_SIZE_FILL;
  GuiAppend (Head, mS.Title);
  GuiAppend (Content, Head);
  for (I = 0; I < 4; I++) {
    mS.Lists[I]        = GuiListNew ();
    mS.Lists[I]->PrefH = GUI_SIZE_FILL;
    GuiAppend (Content, mS.Lists[I]);
  }

  // Device
  mS.Wifi       = AddRow (0, GuiRowToggle, L"Wireless", 0);
  mS.Wifi->Bool = TRUE;
  mS.Mode       = AddRow (0, GuiRowChoice, L"Fan mode", 0);
  GuiRowSetChoices (mS.Mode, 3, mModes);
  mS.Bright      = AddRow (0, GuiRowNumeric, L"Brightness", 0);
  mS.Bright->Num = 50;
  mS.Bright->Min = 0;
  mS.Bright->Max = 100;
  mS.Bright->Step = 10;
  mS.Name = AddRow (0, GuiRowText, L"Device name", 0);
  GuiRowSetStr (mS.Name, L"tablet");
  mS.Name->MaxLen = 16;
  mS.Date         = AddRow (0, GuiRowDate, L"Date", 0);
  mS.Date->Date[0] = 2026;
  mS.Date->Date[1] = 12;
  mS.Date->Date[2] = 5;
  mS.Time          = AddRow (0, GuiRowTime, L"Time", 0);
  mS.Time->Date[0] = 12;
  mS.Time->Date[1] = 30;
  mS.Time->Date[2] = 0;
  for (I = 0; I < 12; I++) {
    CHAR16  T[32];
    UnicodeSPrint (T, sizeof (T), L"Option %d", I + 1);
    R = AddRow (0, GuiRowToggle, T, 0);
    R->Bool = (BOOLEAN)(I & 1);
  }

  // Security
  AddRow (1, GuiRowHeading, L"Passwords", 0);
  mS.Pw         = AddRow (1, GuiRowPassword, L"Set password", 0);
  mS.Pw->MinLen = 4;
  mS.Pw->MaxLen = 16;
  R             = AddRow (1, GuiRowToggle, L"Secure Boot (locked)", 0);
  R->Bool       = TRUE;
  R->Base.Flags |= GUI_WF_DISABLED;

  // Boot
  mS.Order = AddRow (2, GuiRowOrdered, L"Boot order", 0);
  GuiRowSetChoices (mS.Order, 3, mBoot);
  AddRow (2, GuiRowAction, L"Restart now", 10);

  // Exit
  AddRow (3, GuiRowAction, L"Save and exit", 11);
  AddRow (3, GuiRowAction, L"Exit without saving", 12);

  mS.S.Root = Root;
  ShowPage (0);
  GuiRun (&mS.S, 0);
  GuiScreenFini (&mS.S);
  Print (
    L"GUISAMPLE RESULT saved=%d wifi=%d mode=%d bright=%ld name=%s pwlen=%d order=%d%d%d date=%04d%02d%02d time=%02d%02d%02d act=%d\n",
    mS.Saved, mS.Wifi->Bool, mS.Mode->ChoiceIndex, mS.Bright->Num, mS.Name->Str, (mS.Pw->Str != NULL) ? StrLen (mS.Pw->Str) : 0,
    mS.Order->Order[0], mS.Order->Order[1], mS.Order->Order[2],
    mS.Date->Date[0], mS.Date->Date[1], mS.Date->Date[2], mS.Time->Date[0], mS.Time->Date[1], mS.Time->Date[2], mS.Actions
    );
  GuiWidgetFree (Root);
  return EFI_SUCCESS;
}
