// AppearancePage.h

#ifndef SNUGZIP_INC_APPEARANCE_PAGE_H
#define SNUGZIP_INC_APPEARANCE_PAGE_H

#include "../../../Windows/Control/ComboBox.h"
#include "../../../Windows/Control/PropertyPage.h"

class CAppearancePage Z7_final: public NWindows::NControl::CPropertyPage
{
  NWindows::NControl::CComboBox _theme;
  NWindows::NControl::CComboBox _size;
  NWindows::NControl::CComboBox _packSize;
  NWindows::NControl::CComboBox _accent;

  virtual bool OnInit() Z7_override;
  virtual bool OnCommand(unsigned code, unsigned itemID, LPARAM param) Z7_override;
  virtual LONG OnApply() Z7_override;
};

#endif
