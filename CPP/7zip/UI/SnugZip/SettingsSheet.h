// SettingsSheet.h : settings window with a navigation list, that hosts the unchanged property pages

#ifndef SNUGZIP_INC_SETTINGS_SHEET_H
#define SNUGZIP_INC_SETTINGS_SHEET_H

#include "../../../Windows/Control/PropertyPage.h"

namespace NSnug {

// It returns the same values as ::PropertySheet(): -1 - error, 0 - nothing was applied.
INT_PTR SettingsSheet(const CObjectVector<NWindows::NControl::CPageInfo> &pages,
    HWND parent, const UString &title, DLGPROC pageProc);

}

#endif
