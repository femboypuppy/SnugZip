// PreviewPdf.h : the first page of a PDF file as a picture, drawn by Windows

#ifndef SNUGZIP_INC_PREVIEW_PDF_H
#define SNUGZIP_INC_PREVIEW_PDF_H

namespace NSnug {

// returns a PNG stream, or NULL if Windows cannot show the file
IStream *RenderPdfPage(const wchar_t *path);

}

#endif
