// AppearancePage.cpp

#include "StdAfx.h"

#include "../FileManager/LangUtils.h"

#include "AppearancePage.h"
#include "SizeUnits.h"
#include "SnugSettings.h"
#include "Theme.h"
#include "Words.h"
#include "resource.h"

using namespace NSnug;

static void AddUnits(NWindows::NControl::CComboBox &combo, unsigned cur)
{
  // the order of ESizeUnit
  combo.AddString(LangString(IDS_SNUG_UNIT_BYTES));
  combo.AddString(LangString(IDS_SNUG_UNIT_AUTO));
  static const wchar_t * const kUnits[] = { L"KB", L"MB", L"GB", L"TB" };
  for (unsigned i = 0; i < Z7_ARRAY_SIZE(kUnits); i++)
    combo.AddString(kUnits[i]);
  combo.SetCurSel(cur);
}

bool CAppearancePage::OnInit()
{
  CSnugSettings st;
  st.Load();

  _theme.Attach(GetItem(IDC_SNUG_THEME));
  _size.Attach(GetItem(IDC_SNUG_SIZE));
  _packSize.Attach(GetItem(IDC_SNUG_PACKSIZE));

  // the order of ETheme
  _theme.AddString(LangString(IDS_SNUG_THEME_SYSTEM));
  _theme.AddString(LangString(IDS_SNUG_THEME_LIGHT));
  _theme.AddString(LangString(IDS_SNUG_THEME_DARK));
  _theme.AddString(Tr("Black"));
  _theme.SetCurSel(st.Theme);

  _accent.Attach(GetItem(IDC_SNUG_ACCENT));
  static const char * const kColors[1 + kNumAccents] = { "Default", "Blue", "Green", "Orange", "Purple", "Red", "Pink" };
  for (unsigned i = 0; i <= kNumAccents; i++)
    _accent.AddString(Tr(kColors[i]));
  {
    UString s = Tr("Accent color");
    if (s != L"Accent color") // the English label in the dialog has an Alt key
    {
      s.Add_Colon();
      SetItemText(IDT_SNUG_ACCENT, s);
    }
  }
  _accent.SetCurSel(st.Accent);

  AddUnits(_size, st.SizeUnit);
  AddUnits(_packSize, st.PackSizeUnit);
  CheckButton(IDC_SNUG_UPDATES, st.Updates != 0);
  return CPropertyPage::OnInit();
}

bool CAppearancePage::OnCommand(unsigned code, unsigned itemID, LPARAM param)
{
  if (code == CBN_SELCHANGE || (code == BN_CLICKED && itemID == IDC_SNUG_UPDATES))
  {
    Changed();
    return true;
  }
  return CPropertyPage::OnCommand(code, itemID, param);
}

LONG CAppearancePage::OnApply()
{
  CSnugSettings st;
  st.Theme = (unsigned)_theme.GetCurSel();
  st.SizeUnit = (unsigned)_size.GetCurSel();
  st.PackSizeUnit = (unsigned)_packSize.GetCurSel();
  st.Accent = (unsigned)_accent.GetCurSel();
  st.Updates = IsButtonCheckedBool(IDC_SNUG_UPDATES) ? 1 : 0;
  st.Save();
  UpdateTheme();
  return PSNRET_NOERROR;
}
