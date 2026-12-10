#include "pch.h"
#include "MyPaint.h"
#include "MyPaintDlg.h"
#include "Imaging/ImageFiles.h"
#include "Mcp/McpPipe.h"

#include <shellapi.h>
#include <cwchar>

#pragma comment(lib, "shell32.lib")

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CMyPaintApp, CWinApp)
END_MESSAGE_MAP()

CMyPaintApp theApp;

CMyPaintApp::CMyPaintApp()
{
}

BOOL CMyPaintApp::InitInstance()
{
    int argc = 0;
    LPWSTR* argv = ::CommandLineToArgvW(::GetCommandLineW(), &argc);
    if (argv != nullptr && argc > 1 && std::wcscmp(argv[1], L"--mcp-stdio") == 0)
    {
        std::wstring modelLabel;
        if (argc == 4 && std::wcscmp(argv[2], L"--model-label") == 0)
            modelLabel = argv[3];
        ::LocalFree(argv);
        // Stdio is a separate process mode and never creates a dialog or starts GDI+.
        ::ExitProcess(static_cast<UINT>(paint::mcp::RunBridge(modelLabel)));
    }
    if (argv != nullptr)
        ::LocalFree(argv);

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    CWinApp::InitInstance();

    paint::ImageCodecSession imageCodecs;
    if (!imageCodecs.IsReady())
    {
        AfxMessageBox(L"이미지 코덱을 초기화할 수 없습니다.", MB_OK | MB_ICONERROR);
        return FALSE;
    }
    CMyPaintDlg dlg;
    m_pMainWnd = &dlg;
    dlg.DoModal();

    return FALSE;
}
