// UpdateCheck.h : tells once about a newer version of SnugZip. It downloads and installs nothing

#ifndef SNUGZIP_INC_UPDATE_CHECK_H
#define SNUGZIP_INC_UPDATE_CHECK_H

namespace NSnug {

// the window gets this message with the version in wParam
const UINT kNewVersionMessage = WM_APP + 0x3A6;

// asks GitHub in the background, at most once a day, if the setting is on
void StartUpdateCheck(HWND window);

// for kNewVersionMessage
void ShowNewVersion(HWND window, unsigned version);

// asks GitHub now. 0, if there is no answer
unsigned GetLatestVersion();

}

#endif
