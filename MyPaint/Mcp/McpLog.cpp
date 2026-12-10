#include "pch.h"
#include "Resource.h"
#include "McpLog.h"

#include <algorithm>
#include <utility>

namespace paint
{
namespace mcp
{
namespace
{
constexpr std::size_t LogLimit = 180;
constexpr const wchar_t* Columns[] = {L"시간", L"클라이언트", L"모델", L"명령", L"결과"};

CString CommandLabel(const Command& command)
{
    CString label;
    switch (command.tool)
    {
    case Tool::State: return L"캔버스 상태";
    case Tool::Zoom:
        label.Format(L"배율 %d%%", command.percent);
        break;
    case Tool::Line:
        label.Format(L"직선 (%d,%d) → (%d,%d) · #%06X · %d px",
            command.x1, command.y1, command.x2, command.y2, command.color, command.width);
        break;
    default: return L"알 수 없는 명령";
    }
    return label;
}

CString ModelLabel(const Command& command)
{
    if (command.model[0] == L'\0')
        return L"미제공";
    CString label;
    switch (command.modelSource)
    {
    case ModelSource::Client: label.Format(L"%s (클라이언트 제공)", command.model); break;
    case ModelSource::Configured: label.Format(L"%s (설정 표기)", command.model); break;
    default: return L"미제공";
    }
    return label;
}
}

BEGIN_MESSAGE_MAP(LogDialog, CDialog)
    ON_WM_CLOSE()
    ON_WM_SIZE()
END_MESSAGE_MAP()

void LogDialog::Show(CWnd* parent, bool activate)
{
    if (GetSafeHwnd() == nullptr)
    {
        if (!Create(IDD_MCP_LOG, parent))
            return;
        CRect owner, window;
        parent->GetWindowRect(&owner);
        GetWindowRect(&window);
        const int gap = MulDiv(16, ::GetDpiForWindow(parent->GetSafeHwnd()), USER_DEFAULT_SCREEN_DPI);
        const int bottomGap = MulDiv(50, ::GetDpiForWindow(parent->GetSafeHwnd()), USER_DEFAULT_SCREEN_DPI);
        const auto monitor = ::MonitorFromWindow(parent->GetSafeHwnd(), MONITOR_DEFAULTTONEAREST);
        MONITORINFO display{sizeof(display)};
        if (::GetMonitorInfoW(monitor, &display))
        {
            const int x = (std::max)(display.rcWork.left,
                (std::min)(owner.right - gap - window.Width(), display.rcWork.right - window.Width()));
            const int y = (std::max)(display.rcWork.top,
                (std::min)(owner.bottom - bottomGap - window.Height(), display.rcWork.bottom - window.Height()));
            SetWindowPos(nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    ShowWindow(activate ? SW_SHOW : SW_SHOWNOACTIVATE);
    if (activate)
        SetForegroundWindow();
}

BOOL LogDialog::OnInitDialog()
{
    CDialog::OnInitDialog();
    if (!m_list.SubclassDlgItem(IDC_MCP_LOG_LIST, this))
        return TRUE;
    m_list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    for (int i = 0; i < static_cast<int>(_countof(Columns)); ++i)
        m_list.InsertColumn(i, Columns[i], LVCFMT_LEFT, 0);
    ResizeList();
    for (const auto& row : m_rows)
        Insert(row);
    return TRUE;
}

void LogDialog::Add(const Command& command, Status status)
{
    SYSTEMTIME time{};
    ::GetLocalTime(&time);
    Row row;
    row[0].Format(L"%02u:%02u:%02u", static_cast<unsigned>(time.wHour),
        static_cast<unsigned>(time.wMinute), static_cast<unsigned>(time.wSecond));
    row[1] = command.client[0] == L'\0' ? L"미제공" : command.client;
    row[2] = ModelLabel(command);
    row[3] = CommandLabel(command);
    row[4] = StatusText(status);
    m_rows.push_back(std::move(row));
    if (m_rows.size() > LogLimit)
    {
        m_rows.pop_front();
        if (m_list.GetSafeHwnd())
            m_list.DeleteItem(0);
    }
    if (m_list.GetSafeHwnd())
        Insert(m_rows.back());
}

void LogDialog::Insert(const Row& row)
{
    const int index = m_list.InsertItem(m_list.GetItemCount(), row[0]);
    if (index == -1)
        return;
    for (int column = 1; column < static_cast<int>(row.size()); ++column)
        m_list.SetItemText(index, column, row[column]);
    m_list.EnsureVisible(index, FALSE);
}

void LogDialog::ResizeList()
{
    if (m_list.GetSafeHwnd() == nullptr)
        return;
    const UINT dpi = ::GetDpiForWindow(GetSafeHwnd());
    CRect client;
    GetClientRect(&client);
    client.DeflateRect(MulDiv(8, dpi, USER_DEFAULT_SCREEN_DPI), MulDiv(8, dpi, USER_DEFAULT_SCREEN_DPI));
    m_list.MoveWindow(client);
    const int width = (std::max)(static_cast<int>(client.Width()) - ::GetSystemMetricsForDpi(SM_CXVSCROLL, dpi),
        MulDiv(525, dpi, USER_DEFAULT_SCREEN_DPI));
    const int share[] = {12, 16, 17, 38, 17};
    for (int i = 0; i < static_cast<int>(_countof(share)); ++i)
        m_list.SetColumnWidth(i, MulDiv(width, share[i], 100));
}

void LogDialog::OnSize(UINT type, int width, int height)
{
    CDialog::OnSize(type, width, height);
    ResizeList();
}

void LogDialog::OnCancel() { ShowWindow(SW_HIDE); }
void LogDialog::OnOK() {}
void LogDialog::OnClose() { OnCancel(); }
}
}
