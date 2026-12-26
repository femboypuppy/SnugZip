// AboutDialog.h
// Modified for SnugZip, 2026-12-26. See MODIFICATIONS.md
 
#ifndef ZIP7_INC_ABOUT_DIALOG_H
#define ZIP7_INC_ABOUT_DIALOG_H

#include "../../../Windows/Control/Dialog.h"

#include "AboutDialogRes.h"

class CAboutDialog: public NWindows::NControl::CModalDialog
{
  HICON _logo;
public:
  CAboutDialog(): _logo(NULL) {}
  ~CAboutDialog() { if (_logo) ::DestroyIcon(_logo); }
  virtual bool OnInit() Z7_override;
  virtual void OnHelp() Z7_override;
  virtual bool OnButtonClicked(unsigned buttonID, HWND buttonHWND) Z7_override;
  INT_PTR Create(HWND wndParent = NULL) { return CModalDialog::Create(IDD_ABOUT, wndParent); }
};

#endif
