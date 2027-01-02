// CompressSimple.h : "Add to archive" shows only name, format and password at first

#ifndef SNUGZIP_INC_COMPRESS_SIMPLE_H
#define SNUGZIP_INC_COMPRESS_SIMPLE_H

namespace NSnug {

// call it at the end of OnInit() of the "Add to archive" dialog
void SimpleCompressDialog(HWND dialog);

// "Check the archive afterwards" is ticked
bool IsCheckAfterCompress();

}

#endif
