// PreviewPane.h : the sidebar that shows the selected picture or text next to the list

#ifndef SNUGZIP_INC_PREVIEW_PANE_H
#define SNUGZIP_INC_PREVIEW_PANE_H

#include "../../../Common/MyString.h"

namespace NSnug {

bool IsPreviewOn();
void SetPreviewOn(bool on);

// the part of the main window for the pane, 0 if it is off
int PreviewWidth(int windowWidth);
void MovePreview(HWND parent, int x, int y, int width, int height);

/* "archive" is empty for a file of the disk, and then "path" is its full path.
   Otherwise "path" is the path inside of the archive, or of the last one of "inner":
   archives inside of "archive", each with its path in the one before. An empty "name" shows nothing. */
struct CPreviewItem
{
  UString Name;
  UString Archive;
  UStringVector Inner;
  UString Path;
  UInt64 Size;
  bool Encrypted;

  CPreviewItem(): Size(0), Encrypted(false) {}
};

void ShowPreview(const CPreviewItem &item);

// play or stop the sound that is shown, for the keyboard
void TogglePreviewSound();

}

#endif
