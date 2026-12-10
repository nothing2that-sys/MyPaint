#include "pch.h"
#include "McpGuide.h"
#include "../Clipboard/DibClipboard.h"
#include "../Resource.h"

#include <vector>

namespace paint
{
namespace mcp
{
namespace
{
constexpr wchar_t MyPaintSkillHeader[] =
    L"---\r\n"
    L"name: mypaint\r\n"
    L"description: Control the open MyPaint Windows canvas via local MCP when asked to inspect it, change its view zoom, or draw a straight line.\r\n"
    L"---\r\n\r\n"
    L"# MyPaint\r\n\r\n";

constexpr wchar_t MyPaintUsage[] =
    L"Use the registered `mypaint` MCP server in a local Windows session. MyPaint must be open with MCP enabled. "
    L"If tools are unavailable, report the problem and ask the user to enable MCP, refresh the client's tools, "
    L"or rerun the setup guide if registration is missing or the EXE moved.\r\n\r\n"
    L"- `get_canvas_state({})` returns canvas width, height, display zoom, and whether the image has unsaved changes.\r\n"
    L"- `set_zoom({percent})` takes an integer from 25 to 800 and changes the display zoom.\r\n"
    L"- `draw_line({x1, y1, x2, y2, color, width})` takes integer endpoints in image pixels, a `#RRGGBB` color, "
    L"and an integer width from 1 to 64 pixels. Coordinates start at (0, 0) at the image's top left. "
    L"Read the canvas size first and ensure both endpoints are inside the image.\r\n\r\n"
    L"Apply zoom and drawing only when requested. Report the actual tool result. "
    L"For unsupported edits or missing tools, tell the user what is available.\r\n";

CString ExecutablePath()
{
    constexpr DWORD maxCapacity = 32768;
    std::vector<wchar_t> path(MAX_PATH);
    for (;;)
    {
        const auto capacity = static_cast<DWORD>(path.size());
        const DWORD length = ::GetModuleFileNameW(nullptr, path.data(), capacity);
        if (length == 0)
            return {};
        if (length < capacity)
            return CString(path.data(), static_cast<int>(length));
        if (capacity == maxCapacity)
            return {};
        path.resize(capacity * 2 < maxCapacity ? capacity * 2 : maxCapacity);
    }
}

CString QuotePowerShellArgument(const CString& value)
{
    CString quoted(L"'");
    for (int index = 0; index < value.GetLength(); ++index)
    {
        const wchar_t ch = value[index];
        // PowerShell recognises typographic single quotes as delimiters too.
        if (ch == L'\'' || ch == L'\u2018' || ch == L'\u2019' || ch == L'\u201a' || ch == L'\u201b')
            quoted += ch;
        quoted += ch;
    }
    quoted += L'\'';
    return quoted;
}

CString BuildRegistration(const CString& path)
{
    const CString powerShellPath = QuotePowerShellArgument(path);
    CString jsonPath(path);
    jsonPath.Replace(L"\\", L"\\\\");
    CString prompt;
    prompt.Format(
        L"서버 이름: mypaint\r\n"
        L"방식: stdio\r\n"
        L"command: %s\r\n"
        L"args: [\"--mcp-stdio\"]\r\n\r\n"
        L"아래 등록 명령 중 현재 클라이언트에 맞는 것을 선택하세요. PowerShell용입니다.\r\n\r\n"
        L"Codex CLI (기존 등록: codex mcp list)\r\n"
        L"codex mcp add mypaint -- %s --mcp-stdio\r\n"
        L"\r\nClaude Code (기존 등록: claude mcp list)\r\n"
        L"claude mcp add --scope user --transport stdio mypaint -- %s --mcp-stdio\r\n"
        L"\r\nAntigravity CLI (기존 등록: agy.exe mcp list)\r\n"
        L"agy.exe mcp add --type stdio mypaint -- %s --mcp-stdio\r\n\r\n"
        L"Antigravity 데스크톱 앱에서도 로컬 세션으로 연결할 수 있습니다. "
        L"Customizations → Installed → MCP Servers에서 Copy Config File Path로 설정 파일을 찾고, "
        L"기존 mcpServers에 추가할 mypaint 항목은 아래와 같습니다.\r\n"
        L"{\r\n"
        L"  \"mcpServers\": {\r\n"
        L"    \"mypaint\": {\r\n"
        L"      \"command\": \"%s\",\r\n"
        L"      \"args\": [\"--mcp-stdio\"]\r\n"
        L"    }\r\n"
        L"  }\r\n"
        L"}\r\n",
        path.GetString(), powerShellPath.GetString(), powerShellPath.GetString(),
        powerShellPath.GetString(), jsonPath.GetString());
    return prompt;
}

CString BuildQuickPrompt(const CString& registration)
{
    CString prompt;
    prompt.Format(
        L"이 채팅에서만 로컬 MyPaint MCP를 사용해 아래 ‘원하는 동작’을 실행해 주세요. "
        L"스킬이나 별도 프로그램을 설치하지 말고 기존 클라이언트 설정을 유지하세요.\r\n\r\n"
        L"같은 Windows 로그인 세션에서 MyPaint를 열고 MCP를 켠 상태여야 합니다. "
        L"이미 도구가 보이면 바로 사용하세요. 서버가 미등록이면 현재 클라이언트의 최초 등록 방법만 안내하고 기다려 주세요. "
        L"제 명시적 승인 없이 등록하거나 설정을 바꾸지 마세요.\r\n\r\n"
        L"%s\r\n%s\r\n원하는 동작:\r\n",
        registration.GetString(), MyPaintUsage);
    return prompt;
}

CString BuildSkillPrompt(const CString& registration)
{
    CString prompt;
    prompt.Format(
        L"다음 채팅에서도 MyPaint를 사용할 수 있도록 이 로컬 클라이언트에 `mypaint` 스킬을 설치하고 MCP를 등록해 주세요.\r\n\r\n"
        L"1. 같은 Windows 로그인 세션에서 MyPaint를 열고 MCP를 켭니다. MyPaint 자체에 서버가 포함되어 있습니다.\r\n\r\n"
        L"2. 아래 SKILL.md 본문을 사용하는 클라이언트의 사용자 스킬 경로에 UTF-8로 저장하고 MCP 등록을 확인하세요. "
        L"이미 올바른 항목은 건너뛰세요. 저장이나 등록 전에 대상 경로와 변경 내용을 알려주고 제 명시적 승인을 기다려 주세요. "
        L"기존 스킬이나 설정을 보존하고, 로컬 파일 저장이 불가능하면 저장할 경로와 본문을 알려주세요.\r\n\r\n"
        L"사용자 스킬 경로 (~는 Windows 사용자 홈 폴더)\r\n"
        L"- Codex CLI: ~/.agents/skills/mypaint/SKILL.md\r\n"
        L"- Claude Code: ~/.claude/skills/mypaint/SKILL.md\r\n"
        L"- Antigravity CLI 및 데스크톱 앱: ~/.gemini/config/skills/mypaint/SKILL.md\r\n\r\n"
        L"%s\r\n"
        L"3. 도구를 다시 불러오거나 새 로컬 채팅을 열어 mypaint 스킬이 보이는지 확인한 뒤, "
        L"`get_canvas_state`를 호출해 연결 결과를 알려주세요. 이후 채팅에는 ‘MyPaint 캔버스 상태 알려줘’처럼 요청하면 됩니다. "
        L"스킬을 직접 부르려면 Codex CLI에서 `$mypaint`, Claude Code와 Antigravity에서 `/mypaint`를 사용하세요.\r\n\r\n"
        L"예제 요청(참고용): 화면을 200%%로 확대하고, 캔버스가 충분히 크면 "
        L"(10, 10)에서 (100, 100)까지 파란색(#0055AA) 4픽셀 직선을 그려줘.\r\n\r\n"
        L"SKILL.md 본문 (코드 블록의 내용만 그대로 저장)\r\n"
        L"```markdown\r\n%s%s```\r\n",
        registration.GetString(), MyPaintSkillHeader, MyPaintUsage);
    return prompt;
}
}

BEGIN_MESSAGE_MAP(GuideDialog, CDialog)
    ON_BN_CLICKED(IDC_MCP_GUIDE_COPY, &GuideDialog::OnCopy)
    ON_BN_CLICKED(IDC_MCP_GUIDE_QUICK, &GuideDialog::ShowPrompt)
    ON_BN_CLICKED(IDC_MCP_GUIDE_SKILL, &GuideDialog::ShowPrompt)
END_MESSAGE_MAP()

GuideDialog::GuideDialog(CWnd* parent) : CDialog(IDD_MCP_GUIDE, parent) {}

BOOL GuideDialog::OnInitDialog()
{
    CDialog::OnInitDialog();
    CheckRadioButton(IDC_MCP_GUIDE_QUICK, IDC_MCP_GUIDE_SKILL, IDC_MCP_GUIDE_QUICK);
    const CString path = ExecutablePath();
    if (path.IsEmpty())
    {
        SetDlgItemText(IDC_MCP_GUIDE_STATUS, L"실행 파일 경로를 확인할 수 없습니다.");
        GetDlgItem(IDC_MCP_GUIDE_COPY)->EnableWindow(FALSE);
        GetDlgItem(IDC_MCP_GUIDE_QUICK)->EnableWindow(FALSE);
        GetDlgItem(IDC_MCP_GUIDE_SKILL)->EnableWindow(FALSE);
        return TRUE;
    }

    const CString registration = BuildRegistration(path);
    m_quickPrompt = BuildQuickPrompt(registration);
    m_skillPrompt = BuildSkillPrompt(registration);
    ShowPrompt();
    GetDlgItem(IDC_MCP_GUIDE_QUICK)->SetFocus();
    return FALSE;
}

const CString& GuideDialog::SelectedPrompt() const
{
    return IsDlgButtonChecked(IDC_MCP_GUIDE_SKILL) == BST_CHECKED ? m_skillPrompt : m_quickPrompt;
}

void GuideDialog::ShowPrompt()
{
    auto* edit = GetDlgItem(IDC_MCP_GUIDE_PROMPT);
    edit->SetWindowText(SelectedPrompt());
    edit->SendMessage(EM_SETSEL, 0, 0);
    edit->SendMessage(EM_SCROLLCARET);
    SetDlgItemText(IDC_MCP_GUIDE_STATUS, L"");
}

void GuideDialog::OnCopy()
{
    const auto& prompt = SelectedPrompt();
    if (prompt.IsEmpty())
        return;
    const bool copied = CopyUnicodeTextToClipboard(GetSafeHwnd(), prompt);
    SetDlgItemText(IDC_MCP_GUIDE_STATUS, copied ? L"지시문을 복사했습니다." : L"복사할 수 없습니다. 다시 시도해 주세요.");
}
}
}
