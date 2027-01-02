// PreviewPdf.cpp

#include "StdAfx.h"

// the headers of Windows Runtime raise it, and every warning stops the build
#ifdef _MSC_VER
#pragma warning(disable : 4265 5204 5256)
#endif

// the build asks for the API of old Windows, where shcore.h hides these two stream functions
#undef NTDDI_VERSION
#define NTDDI_VERSION 0x0A000000

#include <roapi.h>
#include <shcore.h>
#include <windows.data.pdf.h>
#include <winstring.h>
#include <wrl/client.h>

#include "PreviewPdf.h"

using Microsoft::WRL::ComPtr;
namespace AWF = ABI::Windows::Foundation;
namespace Pdf = ABI::Windows::Data::Pdf;
namespace Streams = ABI::Windows::Storage::Streams;

namespace NSnug {

static bool Wait(IUnknown *operation)
{
  ComPtr<IAsyncInfo> info;
  if (!operation || FAILED(operation->QueryInterface(IID_PPV_ARGS(&info))))
    return false;
  for (unsigned i = 0; i < 1000; i++) // 10 seconds at most
  {
    AsyncStatus status;
    if (FAILED(info->get_Status(&status)) || status != AsyncStatus::Started)
      return status == AsyncStatus::Completed;
    ::Sleep(10);
  }
  info->Cancel();
  return false;
}

struct CRender
{
  const wchar_t *Path;
  IStream *Result;
};

static void Render(CRender &render)
{
  ComPtr<Streams::IRandomAccessStream> file, output;
  ComPtr<Pdf::IPdfDocumentStatics> documents;
  ComPtr<AWF::IAsyncOperation<Pdf::PdfDocument *> > load;
  ComPtr<Pdf::IPdfDocument> document;
  ComPtr<Pdf::IPdfPage> page;
  ComPtr<AWF::IAsyncAction> draw;
  ComPtr<IStream> memory;
  HSTRING_HEADER header;
  HSTRING name = NULL;
  const wchar_t *className = RuntimeClass_Windows_Data_Pdf_PdfDocument;
  if (FAILED(::WindowsCreateStringReference(className, (UINT32)wcslen(className), &header, &name))
      || FAILED(::CreateRandomAccessStreamOnFile(render.Path, 0 /* read */, IID_PPV_ARGS(&file)))
      || FAILED(::RoGetActivationFactory(name, IID_PPV_ARGS(&documents)))
      || FAILED(documents->LoadFromStreamAsync(file.Get(), &load))
      || !Wait(load.Get())
      || FAILED(load->GetResults(&document)) || !document
      || FAILED(document->GetPage(0, &page)) || !page
      || FAILED(::CreateStreamOnHGlobal(NULL, TRUE, &memory))
      || FAILED(::CreateRandomAccessStreamOverStream(memory.Get(), BSOS_DEFAULT, IID_PPV_ARGS(&output)))
      || FAILED(page->RenderToStreamAsync(output.Get(), &draw))
      || !Wait(draw.Get())
      || FAILED(draw->GetResults()))
    return;
  const LARGE_INTEGER start = {};
  memory->Seek(start, STREAM_SEEK_SET, NULL);
  render.Result = memory.Detach();
}

static DWORD WINAPI RenderThread(void *param)
{
  if (SUCCEEDED(::RoInitialize(RO_INIT_MULTITHREADED)))
  {
    Render(*(CRender *)param);
    ::RoUninitialize();
  }
  return 0;
}

IStream *RenderPdfPage(const wchar_t *path)
{
  CRender render = { path, NULL };
  // a thread of its own: the window thread must not wait for itself
  // shortcut: the window waits for the first page, draw it in the background if big files feel slow
  const HANDLE thread = ::CreateThread(NULL, 0, RenderThread, &render, 0, NULL);
  if (!thread)
    return NULL;
  ::WaitForSingleObject(thread, INFINITE);
  ::CloseHandle(thread);
  return render.Result;
}

}
