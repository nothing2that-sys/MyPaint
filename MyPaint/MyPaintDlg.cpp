#include "pch.h"
#include "MyPaint.h"
#include "MyPaintDlg.h"
#include "RibbonGlyphs.h"
#include "Mcp/McpGuide.h"
#include "Imaging/ImageFiles.h"
#include "Clipboard/DibClipboard.h"

#include <afxdlgs.h>
#include <algorithm>
#include <array>
#include <iterator>

namespace
{
constexpr COLORREF FrameColor = RGB(249, 244, 237);
constexpr COLORREF AccentColor = RGB(139, 56, 106);
constexpr COLORREF AccentPressed = RGB(108, 39, 80);
constexpr COLORREF AccentPale = RGB(243, 225, 235);
constexpr COLORREF EdgeColor = RGB(190, 174, 174);
constexpr COLORREF DividerColor = RGB(214, 199, 192);
constexpr COLORREF TextColor = RGB(37, 32, 41);
constexpr COLORREF DisabledColor = RGB(152, 143, 146);
constexpr int MinimumWidth = 640;
constexpr int MinimumHeight = 400;
constexpr int ToolGap = 3;
constexpr int GroupGap = 10;
constexpr int ToolHeight = 31;
constexpr int SwatchSize = 14;
constexpr int RibbonPadding = 8;
constexpr int McpToggleWidth = 96;
constexpr int McpLogWidth = 31;
constexpr int McpGuideWidth = 28;
constexpr std::array<int, 11> ZoomValues{{25, 33, 50, 67, 75, 100, 125, 150, 200, 400, 800}};
constexpr wchar_t OpenImageFilter[] =
    L"지원하는 그림 (*.png;*.bmp;*.jpg;*.jpeg)|*.png;*.bmp;*.jpg;*.jpeg|모든 파일 (*.*)|*.*||";
constexpr wchar_t SaveImageFilter[] =
    L"PNG 그림 (*.png)|*.png|BMP 그림 (*.bmp)|*.bmp|JPEG 그림 (*.jpg;*.jpeg)|*.jpg;*.jpeg||";

std::size_t NameOffset(const std::wstring& path) noexcept
{
    const auto separator = path.find_last_of(L"\\/");
    return separator == std::wstring::npos ? 0 : separator + 1;
}

constexpr COLORREF Palette[] = {
    RGB(32, 29, 37), RGB(255, 255, 255), RGB(162, 52, 84), RGB(222, 105, 54),
    RGB(249, 190, 73), RGB(36, 163, 138), RGB(0, 85, 170), RGB(134, 78, 153)
};

enum class ToolFace { Glyph, CaptionedGlyph, Text, Ink, Swatch };
enum class RibbonBand { Core, Drawing, Shapes, Color, Image };

struct ToolButton
{
    UINT command;
    const wchar_t* label;
    int width;
    int group;
    RibbonBand band;
    ToolFace face;
};

const ToolButton Buttons[] = {
    {ID_PAINT_UNDO, L"되돌리기", 32, 0, RibbonBand::Core, ToolFace::Glyph},
    {ID_PAINT_REDO, L"재실행", 32, 0, RibbonBand::Core, ToolFace::Glyph},
    {ID_TOOL_SELECT, L"선택", 32, 0, RibbonBand::Core, ToolFace::Glyph},
    {ID_TOOL_PENCIL, L"연필", 32, 1, RibbonBand::Core, ToolFace::Glyph},
    {ID_TOOL_BRUSH, L"브러시", 32, 1, RibbonBand::Core, ToolFace::Glyph},
    {ID_TOOL_ERASER, L"지우개", 32, 1, RibbonBand::Core, ToolFace::Glyph},
    {ID_TOOL_FILL, L"채우기", 32, 1, RibbonBand::Drawing, ToolFace::Glyph},
    {ID_TOOL_PICK, L"색 추출", 32, 1, RibbonBand::Drawing, ToolFace::Glyph},
    {ID_TOOL_TEXT, L"텍스트", 32, 1, RibbonBand::Drawing, ToolFace::Glyph},
    {ID_TOOL_TEXT_FONT, L"글꼴", 44, 1, RibbonBand::Drawing, ToolFace::Text},
    {ID_TOOL_LINE, L"직선", 32, 2, RibbonBand::Core, ToolFace::Glyph},
    {ID_TOOL_RECTANGLE, L"사각형", 32, 2, RibbonBand::Shapes, ToolFace::Glyph},
    {ID_TOOL_ELLIPSE, L"원·타원", 32, 2, RibbonBand::Shapes, ToolFace::Glyph},
    {ID_TOOL_WIDTH, L"4 px", 56, 2, RibbonBand::Drawing, ToolFace::Text},
    {ID_TOOL_ROTATE, L"회전", 39, 3, RibbonBand::Image, ToolFace::CaptionedGlyph},
    {ID_TOOL_FLIP, L"뒤집기", 45, 3, RibbonBand::Image, ToolFace::CaptionedGlyph},
    {ID_TOOL_RESIZE, L"크기 조정", 59, 3, RibbonBand::Image, ToolFace::CaptionedGlyph},
    {ID_IMAGE_CROP, L"자르기", 45, 3, RibbonBand::Image, ToolFace::CaptionedGlyph},
    {ID_TOOL_FOREGROUND, L"전경", 33, 4, RibbonBand::Core, ToolFace::Ink},
    {ID_TOOL_BACKGROUND, L"배경", 33, 4, RibbonBand::Core, ToolFace::Ink},
    {ID_TOOL_COLOR_FIRST, L"검정", SwatchSize, 4, RibbonBand::Color, ToolFace::Swatch},
    {ID_TOOL_COLOR_FIRST + 1, L"흰색", SwatchSize, 4, RibbonBand::Color, ToolFace::Swatch},
    {ID_TOOL_COLOR_FIRST + 2, L"장밋빛", SwatchSize, 4, RibbonBand::Color, ToolFace::Swatch},
    {ID_TOOL_COLOR_FIRST + 3, L"주황", SwatchSize, 4, RibbonBand::Color, ToolFace::Swatch},
    {ID_TOOL_COLOR_FIRST + 4, L"노랑", SwatchSize, 4, RibbonBand::Color, ToolFace::Swatch},
    {ID_TOOL_COLOR_FIRST + 5, L"청록", SwatchSize, 4, RibbonBand::Color, ToolFace::Swatch},
    {ID_TOOL_COLOR_FIRST + 6, L"파랑", SwatchSize, 4, RibbonBand::Color, ToolFace::Swatch},
    {ID_TOOL_COLOR_LAST, L"보라", SwatchSize, 4, RibbonBand::Color, ToolFace::Swatch},
    {ID_TOOL_COLOR_DIALOG, L"색 편집", 57, 4, RibbonBand::Color, ToolFace::Text},
    {ID_TOOL_MORE, L"더보기", 114, 4, RibbonBand::Core, ToolFace::Text}
};
const wchar_t* const GroupNames[] = {L"편집", L"그리기", L"도형", L"이미지", L"색상"};

const ToolButton* RibbonButton(UINT command) noexcept
{
    const auto end = std::end(Buttons);
    const auto button = std::find_if(std::begin(Buttons), end,
        [command](const ToolButton& spec) { return spec.command == command; });
    return button == end ? nullptr : button;
}

UINT ActiveToolCommand(paint::CanvasTool tool) noexcept
{
    using paint::CanvasTool;
    switch (tool)
    {
    case CanvasTool::Select: return ID_TOOL_SELECT;
    case CanvasTool::Pencil: return ID_TOOL_PENCIL;
    case CanvasTool::Brush: return ID_TOOL_BRUSH;
    case CanvasTool::Eraser: return ID_TOOL_ERASER;
    case CanvasTool::Fill: return ID_TOOL_FILL;
    case CanvasTool::Pick: return ID_TOOL_PICK;
    case CanvasTool::Text: return ID_TOOL_TEXT;
    case CanvasTool::Line: return ID_TOOL_LINE;
    case CanvasTool::Rectangle: return ID_TOOL_RECTANGLE;
    case CanvasTool::Ellipse: return ID_TOOL_ELLIPSE;
    }
    return 0;
}

void DrawButtonText(CDC& dc, const CString& label, CRect bounds, CFont& font, COLORREF ink)
{
    CFont* original = font.GetSafeHandle() ? dc.SelectObject(&font) : nullptr;
    const int mode = dc.SetBkMode(TRANSPARENT);
    const COLORREF previousInk = dc.SetTextColor(ink);
    dc.DrawText(label, &bounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    dc.SetTextColor(previousInk);
    dc.SetBkMode(mode);
    if (original)
        dc.SelectObject(original);
}

void AddImageDirections(CMenu& menu, UINT tool)
{
    if (tool == ID_TOOL_ROTATE)
    {
        menu.AppendMenu(MF_STRING, ID_IMAGE_ROTATE_LEFT, L"왼쪽 90° 회전");
        menu.AppendMenu(MF_STRING, ID_IMAGE_ROTATE_RIGHT, L"오른쪽 90° 회전");
        menu.AppendMenu(MF_STRING, ID_IMAGE_ROTATE_180, L"180° 회전");
    }
    else
    {
        menu.AppendMenu(MF_STRING, ID_IMAGE_FLIP_HORIZONTAL, L"가로 뒤집기");
        menu.AppendMenu(MF_STRING, ID_IMAGE_FLIP_VERTICAL, L"세로 뒤집기");
    }
}

paint::ImageTransform ImageDirection(UINT id) noexcept
{
    switch (id)
    {
    case ID_IMAGE_ROTATE_LEFT: return paint::ImageTransform::RotateLeft;
    case ID_IMAGE_ROTATE_RIGHT: return paint::ImageTransform::RotateRight;
    case ID_IMAGE_ROTATE_180: return paint::ImageTransform::Rotate180;
    case ID_IMAGE_FLIP_HORIZONTAL: return paint::ImageTransform::FlipHorizontal;
    default: return paint::ImageTransform::FlipVertical;
    }
}

class CanvasSizeDialog : public CDialog
{
public:
    CanvasSizeDialog(CWnd* parent, CSize size, bool resize = false)
        : CDialog(resize ? IDD_IMAGE_SIZE : IDD_CANVAS_SIZE, parent), m_size(size), m_resize(resize) {}
    CSize Size() const noexcept { return m_size; }

protected:
    BOOL OnInitDialog() override
    {
        CDialog::OnInitDialog();
        SetDlgItemInt(IDC_CANVAS_WIDTH, m_size.cx, FALSE);
        SetDlgItemInt(IDC_CANVAS_HEIGHT, m_size.cy, FALSE);
        if (m_resize)
            CheckDlgButton(IDC_IMAGE_KEEP_RATIO, BST_CHECKED);
        return TRUE;
    }

    void OnOK() override
    {
        BOOL widthValid = FALSE;
        BOOL heightValid = FALSE;
        const UINT width = GetDlgItemInt(IDC_CANVAS_WIDTH, &widthValid, FALSE);
        const UINT height = GetDlgItemInt(IDC_CANVAS_HEIGHT, &heightValid, FALSE);
        if (!widthValid || !heightValid || width > paint::CanvasDocument::MaxDimension
            || height > paint::CanvasDocument::MaxDimension
            || !paint::CanvasDocument::IsValidSize(CSize(static_cast<int>(width), static_cast<int>(height))))
        {
            AfxMessageBox(L"너비와 높이를 각각 1~4096 px로 입력하세요.", MB_OK | MB_ICONWARNING);
            return;
        }
        m_size = CSize(width, height);
        CDialog::OnOK();
    }

    afx_msg void OnWidthChanged() { UpdateRatio(IDC_CANVAS_WIDTH, IDC_CANVAS_HEIGHT, m_size.cx, m_size.cy); }
    afx_msg void OnHeightChanged() { UpdateRatio(IDC_CANVAS_HEIGHT, IDC_CANVAS_WIDTH, m_size.cy, m_size.cx); }
    DECLARE_MESSAGE_MAP()

private:
    void UpdateRatio(int source, int destination, int originalSource, int originalDestination)
    {
        if (!m_resize || m_adjusting || IsDlgButtonChecked(IDC_IMAGE_KEEP_RATIO) != BST_CHECKED)
            return;
        BOOL valid = FALSE;
        const UINT value = GetDlgItemInt(source, &valid, FALSE);
        if (!valid || value == 0 || value > paint::CanvasDocument::MaxDimension)
            return;
        m_adjusting = true;
        SetDlgItemInt(destination, (std::max)(1, MulDiv(value, originalDestination, originalSource)), FALSE);
        m_adjusting = false;
    }

    CSize m_size;
    bool m_resize;
    bool m_adjusting = false;
};

BEGIN_MESSAGE_MAP(CanvasSizeDialog, CDialog)
    ON_EN_CHANGE(IDC_CANVAS_WIDTH, &CanvasSizeDialog::OnWidthChanged)
    ON_EN_CHANGE(IDC_CANVAS_HEIGHT, &CanvasSizeDialog::OnHeightChanged)
    ON_BN_CLICKED(IDC_IMAGE_KEEP_RATIO, &CanvasSizeDialog::OnWidthChanged)
END_MESSAGE_MAP()
}

BEGIN_MESSAGE_MAP(CMyPaintDlg, CDialog)
    ON_WM_CLOSE()
    ON_WM_DESTROY()
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_MESSAGE(WM_DPICHANGED, &CMyPaintDlg::OnDpiChanged)
    ON_MESSAGE(paint::CanvasStateChanged, &CMyPaintDlg::OnCanvasChanged)
    ON_MESSAGE(paint::CanvasColorPicked, &CMyPaintDlg::OnCanvasColorPicked)
    ON_MESSAGE(paint::mcp::IncomingCommand, &CMyPaintDlg::OnMcpCommand)
    ON_BN_CLICKED(ID_MCP_TOGGLE, &CMyPaintDlg::OnMcpToggle)
    ON_BN_CLICKED(ID_MCP_LOG, &CMyPaintDlg::OnMcpLog)
    ON_COMMAND(ID_MCP_GUIDE, &CMyPaintDlg::OnMcpGuide)
    ON_COMMAND_RANGE(ID_PAINT_NEW, ID_IMAGE_FLIP_VERTICAL, &CMyPaintDlg::OnPaintCommand)
    ON_COMMAND_RANGE(ID_IMAGE_CROP, ID_PAINT_DELETE, &CMyPaintDlg::OnPaintCommand)
    ON_WM_DRAWITEM()
    ON_WM_ERASEBKGND()
    ON_WM_HSCROLL()
    ON_WM_CTLCOLOR()
    ON_WM_INITMENUPOPUP()
END_MESSAGE_MAP()

CMyPaintDlg::CMyPaintDlg(CWnd* pParent) : CDialog(IDD_MYPAINT_DIALOG, pParent)
{
    m_hIcon = AfxGetApp()->LoadStandardIcon(IDI_APPLICATION);
}

void CMyPaintDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialog::DoDataExchange(pDX);
}

BOOL CMyPaintDlg::OnInitDialog()
{
    CDialog::OnInitDialog();
    SetIcon(m_hIcon, TRUE);
    SetIcon(m_hIcon, FALSE);
    m_dpi = ::GetDpiForWindow(GetSafeHwnd());
    m_backgroundBrush.CreateSolidBrush(FrameColor);
    if (!m_document.BeginNew(CSize(800, 600), m_background) || !CreateInterface())
    {
        AfxMessageBox(L"그림판을 시작할 수 없습니다.", MB_OK | MB_ICONERROR);
        EndDialog(IDCANCEL);
        return FALSE;
    }
    m_canvas.SetColors(m_foreground, m_background);
    m_ready = true;
    if (!m_mcpHost.Start(GetSafeHwnd()))
    {
        m_mcpToggle.SetWindowText(L"MCP 연결 불가");
        m_mcpToggle.EnableWindow(FALSE);
    }
    UpdateFont();
    LayoutInterface();
    UpdateInterface();
    return TRUE;
}

bool CMyPaintDlg::CreateInterface()
{
    const CRect empty(0, 0, 0, 0);
    const DWORD style = WS_CHILD | WS_TABSTOP | BS_OWNERDRAW;
    const bool hasToolTips = m_toolTips.Create(this, TTS_NOPREFIX) != FALSE;
    m_toolbar.reserve(_countof(Buttons));
    for (const auto& spec : Buttons)
    {
        auto button = std::make_unique<CButton>();
        if (!button->Create(spec.label, style, empty, this, spec.command))
            return false;
        if (hasToolTips)
            m_toolTips.AddTool(button.get(), spec.command == ID_TOOL_WIDTH ? L"선 굵기" : spec.label);
        m_toolbar.push_back(std::move(button));
    }
    for (UINT i = 0; i < _countof(GroupNames); ++i)
    {
        if (!m_groupLabels[i].Create(GroupNames[i], WS_CHILD | SS_LEFT, empty, this, IDC_TOOL_GROUP_BASE + i))
            return false;
    }
    if (!m_canvas.Create(this, IDC_PAINT_CANVAS, m_document)
        || !m_status.Create(L"", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, empty, this, IDC_PAINT_STATUS)
        || !m_zoomText.Create(L"100%", WS_CHILD | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE, empty, this, IDC_PAINT_ZOOM)
        || !m_zoomOut.Create(L"−", style | WS_VISIBLE, empty, this, ID_PAINT_ZOOM_OUT)
        || !m_zoomSlider.Create(WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_NOTICKS, empty, this, IDC_PAINT_ZOOM_SLIDER)
        || !m_zoomIn.Create(L"+", style | WS_VISIBLE, empty, this, ID_PAINT_ZOOM_IN)
        || !m_mcpToggle.Create(L"MCP 꺼짐", style | WS_VISIBLE, empty, this, ID_MCP_TOGGLE)
        || !m_mcpLogButton.Create(L"로그", style | WS_VISIBLE, empty, this, ID_MCP_LOG)
        || !m_mcpGuideButton.Create(L"MCP 연결 안내", style, empty, this, ID_MCP_GUIDE))
        return false;
    if (hasToolTips)
    {
        m_toolTips.AddTool(&m_mcpLogButton, L"MCP 명령 로그");
        m_toolTips.AddTool(&m_mcpGuideButton, L"MCP 연결 안내");
        m_toolTips.Activate(TRUE);
    }
    m_zoomSlider.SetRange(0, static_cast<int>(ZoomValues.size()) - 1, TRUE);
    return true;
}

int CMyPaintDlg::Scale(int dips) const noexcept { return MulDiv(dips, m_dpi, USER_DEFAULT_SCREEN_DPI); }

void CMyPaintDlg::UpdateFont()
{
    CFont font;
    if (!font.CreateFont(-Scale(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, L"맑은 고딕"))
        return;
    for (const auto& button : m_toolbar)
        button->SetFont(&font, FALSE);
    m_status.SetFont(&font, FALSE);
    m_zoomText.SetFont(&font, FALSE);
    m_zoomOut.SetFont(&font, FALSE);
    m_zoomIn.SetFont(&font, FALSE);
    m_mcpToggle.SetFont(&font, FALSE);
    m_mcpLogButton.SetFont(&font, FALSE);
    m_font.DeleteObject();
    m_font.Attach(static_cast<HFONT>(font.Detach()));

    CFont groupFont;
    if (groupFont.CreateFont(-Scale(13), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, L"맑은 고딕"))
    {
        for (auto& label : m_groupLabels)
            label.SetFont(&groupFont, FALSE);
        m_groupFont.DeleteObject();
        m_groupFont.Attach(static_cast<HFONT>(groupFont.Detach()));
    }
    CFont captionFont;
    if (captionFont.CreateFont(-Scale(12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, L"맑은 고딕"))
    {
        m_captionFont.DeleteObject();
        m_captionFont.Attach(static_cast<HFONT>(captionFont.Detach()));
    }
}

bool CMyPaintDlg::IsRibbonButtonShown(UINT command) const
{
    const auto button = GetDlgItem(command);
    return button && (button->GetStyle() & WS_VISIBLE);
}

void CMyPaintDlg::UpdateMoreLabel()
{
    CWnd* more = GetDlgItem(ID_TOOL_MORE);
    if (!more)
        return;
    const auto active = RibbonButton(ActiveToolCommand(m_canvas.Tool()));
    CString label(L"더보기");
    if (IsRibbonButtonShown(ID_TOOL_MORE) && active && !IsRibbonButtonShown(active->command))
    {
        label += L" · ";
        label += active->label;
    }
    CString prior;
    more->GetWindowText(prior);
    if (prior != label)
        more->SetWindowText(label);
}

void CMyPaintDlg::LayoutInterface()
{
    if (!m_ready)
        return;
    CRect client;
    GetClientRect(&client);
    if (client.IsRectEmpty())
        return;

    constexpr int paletteColumns = _countof(Palette) / 2;
    constexpr int swatchStride = SwatchSize + 3;
    const bool textTool = m_canvas.Tool() == paint::CanvasTool::Text;
    struct Placement
    {
        int right = 0;
        int row = 0;
        std::array<RECT, _countof(Buttons)> buttons{};
        std::array<int, _countof(GroupNames)> labels{};
        std::array<int, _countof(GroupNames) - 1> separators{};
    };
    const auto measure = [&](RibbonBand band) {
        Placement placement;
        const bool captions = band != RibbonBand::Core;
        placement.row = captions ? 20 : 7;
        int x = RibbonPadding;
        int group = -1;
        for (std::size_t index = 0; index < _countof(Buttons); ++index)
        {
            const auto& spec = Buttons[index];
            if (spec.band > band || (spec.command == ID_TOOL_TEXT_FONT && !textTool)
                || (spec.command == ID_TOOL_MORE && band == RibbonBand::Image))
                continue;
            if (spec.group != group)
            {
                if (group >= 0)
                {
                    placement.separators[group] = x + GroupGap / 2;
                    x += GroupGap;
                }
                group = spec.group;
                if (captions)
                    placement.labels[group] = x;
            }
            const int row = placement.row;
            if (spec.face == ToolFace::Swatch)
            {
                const int offset = spec.command - ID_TOOL_COLOR_FIRST;
                const int left = x + offset % paletteColumns * swatchStride;
                const int top = row + offset / paletteColumns * swatchStride;
                placement.buttons[index] = RECT{left, top, left + SwatchSize, top + SwatchSize};
                if (spec.command == ID_TOOL_COLOR_LAST)
                    x += paletteColumns * swatchStride;
                continue;
            }
            const bool caption = spec.face == ToolFace::CaptionedGlyph || spec.face == ToolFace::Ink;
            placement.buttons[index] = RECT{x, row, x + spec.width, row + ToolHeight + (caption ? 13 : 0)};
            x += spec.width + ToolGap;
        }
        placement.right = x - ToolGap;
        return placement;
    };

    auto placement = measure(RibbonBand::Core);
    const int mcpWidth = McpToggleWidth + ToolGap + McpLogWidth;
    const int guideOffset = ToolGap + McpGuideWidth;
    const int expandedMcpLeft = client.right - Scale(RibbonPadding + mcpWidth + guideOffset);
    // The MCP menu keeps the guide available when the compact ribbon uses all of its space.
    const bool guideVisible = Scale(placement.right) + Scale(GroupGap) <= expandedMcpLeft;
    const int mcpLeft = guideVisible ? expandedMcpLeft : client.right - Scale(RibbonPadding + mcpWidth);
    // Test the full layout without the overflow button before packing the intermediate layouts.
    const int availableRight = mcpLeft - Scale(GroupGap);
    for (const auto band : {RibbonBand::Image, RibbonBand::Color, RibbonBand::Shapes, RibbonBand::Drawing})
    {
        const auto candidate = measure(band);
        if (Scale(candidate.right) <= availableRight)
        {
            placement = candidate;
            break;
        }
    }

    const auto focused = GetFocus();
    bool focusedToolHidden = false;
    for (std::size_t i = 0; i < m_toolbar.size(); ++i)
    {
        const auto& button = m_toolbar[i];
        const auto& position = placement.buttons[i];
        if (position.right == 0)
        {
            focusedToolHidden |= focused == button.get();
            if (button->GetStyle() & WS_VISIBLE)
                button->ShowWindow(SW_HIDE);
        }
        else
        {
            button->SetWindowPos(nullptr, Scale(position.left), Scale(position.top),
                Scale(position.right) - Scale(position.left), Scale(position.bottom) - Scale(position.top),
                SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }
    }
    for (std::size_t i = 0; i < _countof(GroupNames); ++i)
    {
        auto& label = m_groupLabels[i];
        const int x = placement.labels[i];
        if (x)
            label.SetWindowPos(nullptr, Scale(x), Scale(3), Scale(47), Scale(16),
                SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        else if (label.GetStyle() & WS_VISIBLE)
            label.ShowWindow(SW_HIDE);
    }
    for (std::size_t i = 0; i < placement.separators.size(); ++i)
        m_ribbonSeparators[i] = Scale(placement.separators[i]);
    m_ribbonSeparators[_countof(GroupNames) - 1] = mcpLeft - Scale(ToolGap);
    const int toolRow = Scale(placement.row);
    const int tileHeight = Scale(placement.row + ToolHeight) - toolRow;
    m_mcpToggle.MoveWindow(mcpLeft, toolRow, Scale(McpToggleWidth), tileHeight);
    const int logLeft = mcpLeft + Scale(McpToggleWidth + ToolGap);
    m_mcpLogButton.MoveWindow(logLeft, toolRow, Scale(McpLogWidth), tileHeight);
    if (guideVisible)
        m_mcpGuideButton.SetWindowPos(nullptr, client.right - Scale(RibbonPadding + McpGuideWidth), toolRow,
            Scale(McpGuideWidth), tileHeight, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    else if (m_mcpGuideButton.GetStyle() & WS_VISIBLE)
    {
        if (focused == &m_mcpGuideButton)
            m_mcpLogButton.SetFocus();
        m_mcpGuideButton.ShowWindow(SW_HIDE);
    }
    if (focusedToolHidden)
    {
        const UINT fallback = IsRibbonButtonShown(ID_TOOL_MORE)
            ? ID_TOOL_MORE : ActiveToolCommand(m_canvas.Tool());
        if (auto button = GetDlgItem(fallback))
            button->SetFocus();
    }
    const int topHeight = Scale(placement.row + ToolHeight + 16);
    m_ribbonBottom = topHeight;
    const int statusHeight = Scale(35);
    const int statusY = (std::max)(topHeight, client.Height() - statusHeight);
    m_canvas.MoveWindow(0, topHeight, client.Width(), statusY - topHeight);
    const int zoomStart = (std::max)(0, client.Width() - Scale(246));
    m_status.MoveWindow(Scale(11), statusY, (std::max)(0, zoomStart - Scale(16)), statusHeight);
    m_zoomOut.MoveWindow(zoomStart, statusY + Scale(4), Scale(31), Scale(27));
    m_zoomSlider.MoveWindow(zoomStart + Scale(36), statusY + Scale(6), Scale(110), Scale(24));
    m_zoomIn.MoveWindow(zoomStart + Scale(150), statusY + Scale(4), Scale(31), Scale(27));
    m_zoomText.MoveWindow(zoomStart + Scale(184), statusY, Scale(54), statusHeight);
    UpdateMoreLabel();
    Invalidate(TRUE);
}

void CMyPaintDlg::OnSize(UINT type, int width, int height)
{
    CDialog::OnSize(type, width, height);
    if (type != SIZE_MINIMIZED)
        LayoutInterface();
}

void CMyPaintDlg::OnGetMinMaxInfo(MINMAXINFO* info)
{
    CDialog::OnGetMinMaxInfo(info);
    RECT minimum{0, 0, Scale(MinimumWidth), Scale(MinimumHeight)};
    ::AdjustWindowRectExForDpi(&minimum, GetStyle(), GetMenu() != nullptr, GetExStyle(), m_dpi);
    info->ptMinTrackSize.x = minimum.right - minimum.left;
    info->ptMinTrackSize.y = minimum.bottom - minimum.top;
}

LRESULT CMyPaintDlg::OnDpiChanged(WPARAM dpi, LPARAM rectangle)
{
    m_dpi = LOWORD(dpi);
    const auto suggested = reinterpret_cast<const RECT*>(rectangle);
    if (m_ready)
        UpdateFont();
    SetWindowPos(nullptr, suggested->left, suggested->top, suggested->right - suggested->left,
        suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
    LayoutInterface();
    return 0;
}

HBRUSH CMyPaintDlg::OnCtlColor(CDC* dc, CWnd* window, UINT type)
{
    if (type == CTLCOLOR_DLG || type == CTLCOLOR_STATIC)
    {
        dc->SetTextColor(TextColor);
        dc->SetBkColor(FrameColor);
        if (m_backgroundBrush.GetSafeHandle() != nullptr)
            return static_cast<HBRUSH>(m_backgroundBrush.GetSafeHandle());
    }
    return CDialog::OnCtlColor(dc, window, type);
}

BOOL CMyPaintDlg::OnEraseBkgnd(CDC* dc)
{
    const BOOL erased = CDialog::OnEraseBkgnd(dc);
    if (!m_ready || !erased)
        return erased;
    CRect client;
    GetClientRect(&client);
    dc->FillSolidRect(0, m_ribbonBottom - 1, client.Width(), 1, DividerColor);
    for (const int x : m_ribbonSeparators)
        if (x > 0)
            dc->FillSolidRect(x, Scale(6), 1, m_ribbonBottom - Scale(12), DividerColor);
    return erased;
}

void CMyPaintDlg::OnDrawItem(int id, LPDRAWITEMSTRUCT item)
{
    if (item->CtlType != ODT_BUTTON)
    {
        CDialog::OnDrawItem(id, item);
        return;
    }
    auto dc = CDC::FromHandle(item->hDC);
    const CRect bounds(item->rcItem);
    const bool disabled = (item->itemState & ODS_DISABLED) != 0;
    const bool pressed = (item->itemState & ODS_SELECTED) != 0;
    const auto command = static_cast<UINT>(id);
    const auto activeCommand = ActiveToolCommand(m_canvas.Tool());
    const bool active = command == activeCommand;
    const bool activeInMore = command == ID_TOOL_MORE && !IsRibbonButtonShown(activeCommand);
    const auto spec = RibbonButton(command);
    const auto face = spec ? spec->face : ToolFace::Text;
    const bool inkSelected = (command == ID_TOOL_FOREGROUND && !m_backgroundActive)
        || (command == ID_TOOL_BACKGROUND && m_backgroundActive);
    const COLORREF neutral = pressed ? AccentPale : RGB(255, 250, 246);
    const COLORREF fill = disabled ? FrameColor : (active ? (pressed ? AccentPressed : AccentColor) : neutral);
    const COLORREF border = disabled ? DividerColor : (active || activeInMore || pressed ? AccentColor : EdgeColor);
    const COLORREF textColor = disabled ? DisabledColor : (active ? RGB(255, 255, 255) : TextColor);

    dc->FillSolidRect(bounds, FrameColor);
    CRect tile(bounds);
    tile.DeflateRect(1, 1);
    if (face == ToolFace::CaptionedGlyph || face == ToolFace::Ink)
        tile.bottom = (std::min)(tile.bottom, bounds.top + Scale(ToolHeight) - 1);
    if (face == ToolFace::Swatch)
    {
        const auto swatch = Palette[id - ID_TOOL_COLOR_FIRST];
        paint::DrawRibbonButton(item->hDC, tile, Scale(3), swatch, border);
    }
    else if (face == ToolFace::Glyph || face == ToolFace::CaptionedGlyph)
    {
        paint::DrawRibbonButton(item->hDC, tile, Scale(5), fill, border);
        const int glyphSize = Scale(23);
        const CPoint center = tile.CenterPoint();
        paint::DrawRibbonGlyph(item->hDC, command,
            CRect(center.x - glyphSize / 2, center.y - glyphSize / 2,
                center.x - glyphSize / 2 + glyphSize, center.y - glyphSize / 2 + glyphSize), textColor);
        if (face == ToolFace::CaptionedGlyph)
            DrawButtonText(*dc, CString(spec->label),
                CRect(bounds.left, tile.bottom + Scale(1), bounds.right, bounds.bottom), m_captionFont, textColor);
    }
    else if (face == ToolFace::Ink)
    {
        tile.DeflateRect(Scale(3), Scale(2));
        const COLORREF swatch = command == ID_TOOL_FOREGROUND ? m_foreground : m_background;
        if (inkSelected)
        {
            paint::DrawRibbonButton(item->hDC, tile, Scale(5), AccentPale, AccentColor);
            tile.DeflateRect(Scale(3), Scale(3));
        }
        paint::DrawRibbonButton(item->hDC, tile, Scale(4), swatch, inkSelected ? AccentColor : EdgeColor);
        DrawButtonText(*dc, CString(spec->label),
            CRect(bounds.left, bounds.top + Scale(ToolHeight), bounds.right, bounds.bottom),
            m_captionFont, inkSelected ? AccentColor : textColor);
    }
    else
    {
        CString label;
        const auto control = GetDlgItem(id);
        if (control) control->GetWindowText(label);
        if (command == ID_MCP_GUIDE)
            label = L"?";
        CRect textRect(bounds);
        paint::DrawRibbonButton(item->hDC, tile, Scale(5), activeInMore && !pressed ? AccentPale : fill, border);
        if (command == ID_TOOL_WIDTH || command == ID_TOOL_MORE)
        {
            const int x = tile.right - Scale(17);
            const int y = tile.CenterPoint().y - Scale(6);
            paint::DrawRibbonGlyph(item->hDC, command, CRect(x, y, x + Scale(12), y + Scale(12)), textColor);
            textRect.right = x;
        }
        if (command == ID_MCP_TOGGLE)
        {
            const int x = tile.left + Scale(5);
            const int y = tile.CenterPoint().y - Scale(6);
            paint::DrawRibbonSwitch(item->hDC, CRect(x, y, x + Scale(19), y + Scale(12)),
                m_mcpEnabled, m_mcpEnabled ? AccentColor : EdgeColor);
            textRect.left = x + Scale(21);
        }
        if (command == ID_MCP_LOG)
        {
            const int x = tile.CenterPoint().x - Scale(8);
            const int y = tile.CenterPoint().y - Scale(8);
            paint::DrawRibbonGlyph(item->hDC, command, CRect(x, y, x + Scale(16), y + Scale(16)), textColor);
        }
        else
            DrawButtonText(*dc, label, textRect, m_font, textColor);
    }
    if ((item->itemState & ODS_FOCUS) != 0)
    {
        CRect focus(bounds);
        focus.DeflateRect(Scale(2), Scale(2));
        dc->DrawFocusRect(focus);
    }
}

bool CMyPaintDlg::CanExecute(UINT id) const noexcept
{
    switch (id)
    {
    case ID_PAINT_COPY: return m_canvas.HasSelection();
    case ID_IMAGE_CROP: return m_canvas.HasSelection();
    case ID_PAINT_DELETE: return m_canvas.IsPastePending() || m_canvas.HasSelection();
    case ID_PAINT_PASTE:
    case ID_PAINT_ZOOM_FIT:
    case ID_TOOL_ROTATE: case ID_TOOL_FLIP: case ID_TOOL_RESIZE:
    case ID_IMAGE_ROTATE_LEFT: case ID_IMAGE_ROTATE_RIGHT: case ID_IMAGE_ROTATE_180:
    case ID_IMAGE_FLIP_HORIZONTAL: case ID_IMAGE_FLIP_VERTICAL: return !m_canvas.IsEditing();
    case ID_TOOL_TEXT_FONT: return m_canvas.Tool() == paint::CanvasTool::Text;
    case ID_PAINT_UNDO: return m_canvas.IsPastePending() || m_document.CanUndo();
    case ID_PAINT_REDO: return !m_canvas.IsPastePending() && m_document.CanRedo();
    case ID_PAINT_ZOOM_IN: return m_canvas.Zoom() < ZoomValues.back();
    case ID_PAINT_ZOOM_OUT: return m_canvas.Zoom() > ZoomValues.front();
    default: return true;
    }
}

void CMyPaintDlg::OnInitMenuPopup(CMenu* menu, UINT index, BOOL systemMenu)
{
    CDialog::OnInitMenuPopup(menu, index, systemMenu);
    if (systemMenu || menu == nullptr)
        return;
    for (int i = 0; i < menu->GetMenuItemCount(); ++i)
    {
        const UINT id = menu->GetMenuItemID(i);
        if (id != 0 && id != static_cast<UINT>(-1))
            menu->EnableMenuItem(id, MF_BYCOMMAND | (CanExecute(id) ? MF_ENABLED : MF_GRAYED));
    }
}

void CMyPaintDlg::UpdateInterface()
{
    if (!m_ready)
        return;
    const CSize size = m_document.Size();
    const CPoint point = m_canvas.CursorPixel();
    CString status;
    if (point.x < 0 || point.y < 0)
        status.Format(L"%ld × %ld px", size.cx, size.cy);
    else
        status.Format(L"%ld × %ld px     (%ld, %ld)", size.cx, size.cy, point.x, point.y);
    m_status.SetWindowText(status);
    CString zoom;
    zoom.Format(L"%d%%", m_canvas.Zoom());
    m_zoomText.SetWindowText(zoom);
    const auto zoomValue = std::lower_bound(ZoomValues.begin(), ZoomValues.end(), m_canvas.Zoom());
    m_zoomSlider.SetPos(static_cast<int>(std::distance(ZoomValues.begin(), zoomValue)));
    const auto& path = m_document.Path();
    CString title(L"MyPaint — ");
    title += path.empty() ? L"제목 없음" : path.c_str() + NameOffset(path);
    if (m_document.IsDirty())
        title += L" *";
    CString current;
    GetWindowText(current);
    if (current != title)
        SetWindowText(title);
    for (std::size_t i = 0; i < m_toolbar.size(); ++i)
    {
        const bool enabled = CanExecute(Buttons[i].command);
        if ((m_toolbar[i]->IsWindowEnabled() != FALSE) != enabled)
            m_toolbar[i]->EnableWindow(enabled);
    }
    m_zoomIn.EnableWindow(CanExecute(ID_PAINT_ZOOM_IN));
    m_zoomOut.EnableWindow(CanExecute(ID_PAINT_ZOOM_OUT));
}

LRESULT CMyPaintDlg::OnCanvasChanged(WPARAM, LPARAM)
{
    UpdateInterface();
    return 0;
}

LRESULT CMyPaintDlg::OnCanvasColorPicked(WPARAM secondary, LPARAM picked)
{
    m_backgroundActive = secondary != FALSE;
    (m_backgroundActive ? m_background : m_foreground) = static_cast<COLORREF>(picked);
    m_canvas.SetColors(m_foreground, m_background);
    GetDlgItem(ID_TOOL_FOREGROUND)->Invalidate(FALSE);
    GetDlgItem(ID_TOOL_BACKGROUND)->Invalidate(FALSE);
    return 0;
}

BOOL CMyPaintDlg::PreTranslateMessage(MSG* message)
{
    if (m_toolTips.GetSafeHwnd())
        m_toolTips.RelayEvent(message);
    if (m_canvas.IsTextInput(message->hwnd))
        return m_canvas.HandleTextKey(*message);
    if (message->message == WM_KEYDOWN)
    {
        if ((::GetKeyState(VK_CONTROL) & 0x8000) != 0)
        {
            switch (message->wParam)
            {
            case 'N': OnPaintCommand(ID_PAINT_NEW); return TRUE;
            case 'O': OnPaintCommand(ID_PAINT_OPEN); return TRUE;
            case 'S':
                OnPaintCommand((::GetKeyState(VK_SHIFT) & 0x8000) != 0 ? ID_PAINT_SAVE_AS : ID_PAINT_SAVE);
                return TRUE;
            case 'Z': OnPaintCommand(ID_PAINT_UNDO); return TRUE;
            case 'Y': OnPaintCommand(ID_PAINT_REDO); return TRUE;
            case 'C': OnPaintCommand(ID_PAINT_COPY); return TRUE;
            case 'V': OnPaintCommand(ID_PAINT_PASTE); return TRUE;
            }
        }
        if (message->wParam == VK_RETURN)
        {
            const auto focus = GetFocus();
            for (const auto& button : m_toolbar)
                if (focus == button.get() && button->IsWindowEnabled() && button->IsWindowVisible())
                {
                    OnPaintCommand(static_cast<UINT>(button->GetDlgCtrlID()));
                    return TRUE;
                }
        }
        if (message->wParam == VK_RETURN && GetFocus() == &m_mcpToggle)
        {
            OnMcpToggle();
            return TRUE;
        }
        if (message->wParam == VK_RETURN && GetFocus() == &m_mcpLogButton)
        {
            OnMcpLog();
            return TRUE;
        }
        if (message->wParam == VK_RETURN && GetFocus() == &m_mcpGuideButton)
        {
            OnMcpGuide();
            return TRUE;
        }
        if (message->wParam == VK_RETURN && m_canvas.IsPastePending()
            && ::GetFocus() == m_canvas.GetSafeHwnd())
        {
            if (!m_canvas.CommitPaste())
                AfxMessageBox(L"붙여넣기를 적용할 수 없습니다.", MB_OK | MB_ICONERROR);
            return TRUE;
        }
        if (message->wParam == VK_ESCAPE && (m_canvas.IsEditing() || m_canvas.HasSelection()))
        {
            m_canvas.CancelGesture();
            m_canvas.ClearSelection();
            return TRUE;
        }
        if (message->wParam == VK_DELETE && CanExecute(ID_PAINT_DELETE))
        {
            OnPaintCommand(ID_PAINT_DELETE);
            return TRUE;
        }
    }
    return CDialog::PreTranslateMessage(message);
}

void CMyPaintDlg::OnOK() {}
void CMyPaintDlg::OnCancel() { m_canvas.CancelGesture(); m_canvas.ClearSelection(); }

bool CMyPaintDlg::ConfirmDocumentChange()
{
    if (!m_document.IsDirty())
        return true;
    const int answer = AfxMessageBox(L"현재 그림의 변경 내용을 저장하시겠습니까?",
        MB_YESNOCANCEL | MB_ICONWARNING | MB_DEFBUTTON3);
    if (answer == IDYES)
        return SaveDocument(false);
    return answer == IDNO;
}

void CMyPaintDlg::OpenDocument()
{
    CFileDialog picker(TRUE, nullptr, nullptr,
        OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY,
        OpenImageFilter, this);
    picker.GetOFN().lpstrTitle = L"그림 열기";
    if (picker.DoModal() != IDOK || !ConfirmDocumentChange())
        return;

    std::wstring path(picker.GetPathName().GetString());
    paint::Dib32 decoded;
    if (!paint::ReadImageFile(path, m_background, decoded)
        || !m_document.OpenImage(decoded, std::move(path)))
    {
        AfxMessageBox(L"그림을 열 수 없습니다. BMP, PNG 또는 JPEG 파일과 이미지 크기를 확인하세요.",
            MB_OK | MB_ICONERROR);
        return;
    }
    m_canvas.DocumentChanged();
}

bool CMyPaintDlg::SaveDocument(bool saveAs)
{
    std::wstring path = m_document.Path();
    auto format = paint::ImageFileFormat::Png;
    const bool knownFormat = paint::ImageFormatFromPath(path, format);
    bool replaceExisting = knownFormat && !saveAs;
    if (!replaceExisting)
    {
        const auto offset = NameOffset(path);
        const std::wstring folder = path.substr(0, offset);
        CFileDialog picker(FALSE, nullptr, path.empty() ? L"제목 없음" : path.c_str() + offset,
            OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY,
            SaveImageFilter, this);
        picker.GetOFN().lpstrTitle = L"다른 이름으로 저장";
        picker.GetOFN().nFilterIndex = static_cast<DWORD>(format) + 1;
        if (!folder.empty())
            picker.GetOFN().lpstrInitialDir = folder.c_str();
        if (picker.DoModal() != IDOK)
            return false;

        UINT filterIndex = picker.GetOFN().nFilterIndex;
        if (auto* dialog = picker.GetIFileSaveDialog())
        {
            UINT selectedIndex = 0;
            if (SUCCEEDED(dialog->GetFileTypeIndex(&selectedIndex)))
                filterIndex = selectedIndex;
            dialog->Release();
        }
        switch (filterIndex)
        {
        case 2: format = paint::ImageFileFormat::Bmp; break;
        case 3: format = paint::ImageFileFormat::Jpeg; break;
        default: format = paint::ImageFileFormat::Png; break;
        }
        path = paint::WithImageExtension(picker.GetPathName().GetString(), format);
        const DWORD attributes = ::GetFileAttributesW(path.c_str());
        replaceExisting = attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
        if (replaceExisting)
        {
            CString message(L"다음 파일을 덮어쓰시겠습니까?\n");
            message += path.c_str();
            if (AfxMessageBox(message, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
                return false;
        }
    }

    if (!paint::WriteImageFile(path, format, m_document.Size(), m_document.Pixels(), replaceExisting))
    {
        AfxMessageBox(L"그림을 저장할 수 없습니다. 저장 경로와 파일의 쓰기 권한을 확인하세요.",
            MB_OK | MB_ICONERROR);
        return false;
    }
    m_document.MarkSavedAs(std::move(path));
    UpdateInterface();
    return true;
}

void CMyPaintDlg::OnClose()
{
    if (ConfirmDocumentChange())
        EndDialog(IDCANCEL);
}

void CMyPaintDlg::OnDestroy()
{
    m_ready = false;
    m_mcpHost.Stop();
    if (m_mcpLog.GetSafeHwnd())
        m_mcpLog.DestroyWindow();
    CDialog::OnDestroy();
}

void CMyPaintDlg::OnMcpToggle()
{
    if (!m_ready || !m_mcpToggle.IsWindowEnabled())
        return;
    m_mcpHost.Invalidate();
    m_mcpEnabled = !m_mcpEnabled;
    m_mcpToggle.SetWindowText(m_mcpEnabled ? L"MCP 켜짐" : L"MCP 꺼짐");
    m_mcpToggle.Invalidate(FALSE);
    if (m_mcpEnabled)
        m_mcpLog.Show(this, false);
}

void CMyPaintDlg::OnMcpLog()
{
    if (m_ready)
        m_mcpLog.Show(this, true);
}

void CMyPaintDlg::OnMcpGuide()
{
    paint::mcp::GuideDialog guide(this);
    guide.DoModal();
}

LRESULT CMyPaintDlg::OnMcpCommand(WPARAM id, LPARAM)
{
    m_mcpHost.Dispatch(id, [this](const paint::mcp::Command& command, bool current, bool expired) {
        const auto reply = ApplyMcp(command, current, expired);
        try { m_mcpLog.Add(command, reply.status); }
        catch (...) {}
        return reply;
    });
    return 0;
}

paint::mcp::Reply CMyPaintDlg::ApplyMcp(const paint::mcp::Command& command, bool current, bool expired)
{
    using namespace paint::mcp;
    Reply response;
    if (expired)
        response.status = Status::Expired;
    else if (!m_ready || !m_mcpEnabled)
        response.status = Status::Disabled;
    else if (!current)
        response.status = Status::Changed;
    else
    {
        GUITHREADINFO gui{sizeof(gui)};
        const bool inMenu = ::GetGUIThreadInfo(::GetCurrentThreadId(), &gui)
            && (gui.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE)) != 0;
        const bool editing = m_canvas.IsEditing() || !IsWindowEnabled() || inMenu;
        if (command.tool != Tool::State && editing)
            response.status = Status::Busy;
        else
        {
            switch (command.tool)
            {
            case Tool::State:
                response.status = Status::Success;
                break;
            case Tool::Zoom:
                if (command.percent < ZoomValues.front() || command.percent > ZoomValues.back())
                    response.status = Status::Invalid;
                else
                {
                    m_canvas.SetZoom(command.percent);
                    response.status = Status::Success;
                }
                break;
            case Tool::Line:
            {
                const CSize size = m_document.Size();
                const auto inside = [size](int x, int y) { return x >= 0 && x < size.cx && y >= 0 && y < size.cy; };
                if (!inside(command.x1, command.y1) || !inside(command.x2, command.y2)
                    || command.width < 1 || command.width > 64 || command.color > 0xffffffu)
                    response.status = Status::Invalid;
                else
                {
                    const COLORREF color = RGB(command.color >> 16u, command.color >> 8u, command.color);
                    const std::vector<CPoint> points{CPoint(command.x1, command.y1), CPoint(command.x2, command.y2)};
                    if (m_document.CommitStroke(points, color, command.width))
                    {
                        m_canvas.DocumentChanged();
                        response.status = Status::Success;
                    }
                }
                break;
            }
            default:
                response.status = Status::Invalid;
                break;
            }
        }
    }
    if (response.status == Status::Success)
    {
        const auto size = m_document.Size();
        response.width = size.cx;
        response.height = size.cy;
        response.zoom = m_canvas.Zoom();
        response.dirty = m_document.IsDirty() ? 1u : 0u;
    }
    return response;
}

void CMyPaintDlg::OnHScroll(UINT code, UINT position, CScrollBar* bar)
{
    if (bar != nullptr && bar->GetSafeHwnd() == m_zoomSlider.GetSafeHwnd())
    {
        m_canvas.SetZoom(ZoomValues[m_zoomSlider.GetPos()]);
        return;
    }
    CDialog::OnHScroll(code, position, bar);
}

void CMyPaintDlg::ShowMore()
{
    CMenu menu;
    if (!menu.CreatePopupMenu())
        return;
    CMenu colors;
    for (const auto& spec : Buttons)
    {
        if (spec.command == ID_TOOL_MORE || IsRibbonButtonShown(spec.command))
            continue;
        if (spec.command == ID_TOOL_TEXT_FONT && !CanExecute(spec.command))
            continue;
        if (spec.face == ToolFace::Swatch)
        {
            if (colors.GetSafeHmenu() || colors.CreatePopupMenu())
                colors.AppendMenu(MF_STRING, spec.command, spec.label);
            continue;
        }
        if (spec.command == ID_TOOL_ROTATE || spec.command == ID_TOOL_FLIP)
        {
            CMenu directions;
            if (!directions.CreatePopupMenu())
                continue;
            AddImageDirections(directions, spec.command);
            if (menu.AppendMenu(MF_POPUP | (CanExecute(spec.command) ? MF_ENABLED : MF_GRAYED),
                reinterpret_cast<UINT_PTR>(directions.GetSafeHmenu()), spec.label))
                directions.Detach();
            continue;
        }
        const wchar_t* label = spec.command == ID_TOOL_WIDTH ? L"선 굵기…" : spec.label;
        menu.AppendMenu(MF_STRING | (CanExecute(spec.command) ? MF_ENABLED : MF_GRAYED)
            | (spec.command == ActiveToolCommand(m_canvas.Tool()) ? MF_CHECKED : MF_UNCHECKED), spec.command, label);
    }
    if (colors.GetSafeHmenu() && menu.AppendMenu(MF_POPUP,
        reinterpret_cast<UINT_PTR>(colors.GetSafeHmenu()), L"색상표"))
        colors.Detach();
    CRect position;
    GetDlgItem(ID_TOOL_MORE)->GetWindowRect(&position);
    const UINT command = ::TrackPopupMenu(menu.GetSafeHmenu(),
        TPM_LEFTALIGN | TPM_LEFTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
        position.left, position.bottom, 0, GetSafeHwnd(), nullptr);
    if (command != 0)
        OnPaintCommand(command);
}

void CMyPaintDlg::ShowImageDirections(UINT tool)
{
    CMenu menu;
    if (!menu.CreatePopupMenu())
        return;
    AddImageDirections(menu, tool);
    CWnd* button = GetDlgItem(tool);
    if (!button->IsWindowVisible())
        button = GetDlgItem(ID_TOOL_MORE);
    CRect position;
    button->GetWindowRect(&position);
    const UINT selected = ::TrackPopupMenu(menu.GetSafeHmenu(), TPM_LEFTALIGN | TPM_LEFTBUTTON
        | TPM_RETURNCMD | TPM_NONOTIFY, position.left, position.bottom, 0, GetSafeHwnd(), nullptr);
    if (selected != 0)
        OnPaintCommand(selected);
}

void CMyPaintDlg::ChooseColor(bool background)
{
    m_backgroundActive = background;
    CColorDialog picker(background ? m_background : m_foreground, CC_FULLOPEN | CC_RGBINIT, this);
    if (picker.DoModal() == IDOK)
        (background ? m_background : m_foreground) = picker.GetColor();
    m_canvas.SetColors(m_foreground, m_background);
}

void CMyPaintDlg::OnPaintCommand(UINT id)
{
    if (!m_ready || !CanExecute(id))
        return;
    const bool wasText = m_canvas.Tool() == paint::CanvasTool::Text;
    switch (id)
    {
    case ID_PAINT_NEW:
    {
        CanvasSizeDialog sizeDialog(this, m_document.Size());
        if (sizeDialog.DoModal() == IDOK && ConfirmDocumentChange())
        {
            if (!m_document.BeginNew(sizeDialog.Size(), m_background))
                AfxMessageBox(L"새 캔버스를 만들 수 없습니다.", MB_OK | MB_ICONERROR);
            else
                m_canvas.DocumentChanged();
        }
        break;
    }
    case ID_PAINT_OPEN: OpenDocument(); break;
    case ID_PAINT_SAVE: SaveDocument(false); break;
    case ID_PAINT_SAVE_AS: SaveDocument(true); break;
    case ID_PAINT_EXIT: OnClose(); return;
    case ID_PAINT_UNDO:
    {
        const bool wasPaste = m_canvas.IsPastePending();
        m_canvas.CancelGesture();
        if (!wasPaste)
        {
            m_document.Undo();
            m_canvas.DocumentChanged();
        }
        break;
    }
    case ID_PAINT_REDO:
        m_canvas.CancelGesture();
        m_document.Redo();
        m_canvas.DocumentChanged();
        break;
    case ID_PAINT_CLEAR:
        m_canvas.CancelGesture();
        if (!m_document.Clear(m_background))
            AfxMessageBox(L"캔버스를 초기화할 수 없습니다.", MB_OK | MB_ICONERROR);
        m_canvas.DocumentChanged();
        break;
    case ID_PAINT_COPY:
    {
        const CRect selection = m_canvas.Selection();
        paint::ClipboardImage image;
        image.size = selection.Size();
        if (!m_document.CopyPixels(selection, image.pixels) || !paint::CopyImageToClipboard(GetSafeHwnd(), image))
            AfxMessageBox(L"선택 영역을 클립보드에 복사할 수 없습니다.", MB_OK | MB_ICONWARNING);
        break;
    }
    case ID_PAINT_PASTE:
    {
        paint::ClipboardImage image;
        if (!paint::PasteImageFromClipboard(GetSafeHwnd(), image)
            || !m_canvas.BeginPaste(image.size, std::move(image.pixels)))
            AfxMessageBox(L"클립보드에 붙여넣을 수 있는 이미지가 없습니다.", MB_OK | MB_ICONINFORMATION);
        break;
    }
    case ID_PAINT_DELETE:
        if (!m_canvas.DeleteSelection())
            AfxMessageBox(L"선택 영역을 삭제할 수 없습니다.", MB_OK | MB_ICONERROR);
        break;
    case ID_IMAGE_CROP:
        if (m_document.Crop(m_canvas.Selection()))
            m_canvas.DocumentChanged();
        else
            AfxMessageBox(L"선택 영역을 자를 수 없습니다.", MB_OK | MB_ICONERROR);
        break;
    case ID_PAINT_ZOOM_OUT:
    {
        const auto current = std::lower_bound(ZoomValues.begin(), ZoomValues.end(), m_canvas.Zoom());
        if (current != ZoomValues.begin()) m_canvas.SetZoom(*std::prev(current));
        break;
    }
    case ID_PAINT_ZOOM_IN:
    {
        const auto next = std::upper_bound(ZoomValues.begin(), ZoomValues.end(), m_canvas.Zoom());
        if (next != ZoomValues.end()) m_canvas.SetZoom(*next);
        break;
    }
    case ID_PAINT_ZOOM_ACTUAL: m_canvas.SetZoom(100); break;
    case ID_PAINT_ZOOM_FIT: m_canvas.FitToWindow(); break;
    case ID_TOOL_SELECT: m_canvas.SetTool(paint::CanvasTool::Select); break;
    case ID_TOOL_PENCIL: m_canvas.SetTool(paint::CanvasTool::Pencil); break;
    case ID_TOOL_BRUSH: m_canvas.SetTool(paint::CanvasTool::Brush); break;
    case ID_TOOL_ERASER: m_canvas.SetTool(paint::CanvasTool::Eraser); break;
    case ID_TOOL_FILL: m_canvas.SetTool(paint::CanvasTool::Fill); break;
    case ID_TOOL_PICK: m_canvas.SetTool(paint::CanvasTool::Pick); break;
    case ID_TOOL_TEXT: m_canvas.SetTool(paint::CanvasTool::Text); break;
    case ID_TOOL_LINE: m_canvas.SetTool(paint::CanvasTool::Line); break;
    case ID_TOOL_RECTANGLE: m_canvas.SetTool(paint::CanvasTool::Rectangle); break;
    case ID_TOOL_ELLIPSE: m_canvas.SetTool(paint::CanvasTool::Ellipse); break;
    case ID_TOOL_ROTATE: case ID_TOOL_FLIP: ShowImageDirections(id); break;
    case ID_IMAGE_ROTATE_LEFT: case ID_IMAGE_ROTATE_RIGHT: case ID_IMAGE_ROTATE_180:
    case ID_IMAGE_FLIP_HORIZONTAL: case ID_IMAGE_FLIP_VERTICAL:
        if (m_document.Transform(ImageDirection(id)))
            m_canvas.DocumentChanged();
        else
            AfxMessageBox(L"이미지 방향을 변경할 수 없습니다.", MB_OK | MB_ICONERROR);
        break;
    case ID_TOOL_RESIZE:
    {
        CanvasSizeDialog sizeDialog(this, m_document.Size(), true);
        if (sizeDialog.DoModal() == IDOK)
        {
            if (m_document.Resize(sizeDialog.Size()))
                m_canvas.DocumentChanged();
            else
                AfxMessageBox(L"이미지 크기를 조정할 수 없습니다.", MB_OK | MB_ICONERROR);
        }
        break;
    }
    case ID_TOOL_TEXT_FONT:
    {
        LOGFONT font = m_canvas.TextFont();
        font.lfHeight = MulDiv(font.lfHeight, m_dpi, USER_DEFAULT_SCREEN_DPI);
        CFontDialog picker(&font, CF_SCREENFONTS | CF_SCALABLEONLY | CF_NOVERTFONTS, nullptr, this);
        if (picker.DoModal() == IDOK)
        {
            picker.GetCurrentFont(&font);
            font.lfHeight = -MulDiv(picker.GetSize(), USER_DEFAULT_SCREEN_DPI, 720);
            if (font.lfHeight < 0)
                m_canvas.SetTextFont(font);
        }
        break;
    }
    case ID_TOOL_FOREGROUND: ChooseColor(false); break;
    case ID_TOOL_BACKGROUND: ChooseColor(true); break;
    case ID_TOOL_COLOR_DIALOG: ChooseColor(m_backgroundActive); break;
    case ID_TOOL_WIDTH:
    {
        const int widths[] = {1, 2, 4, 8, 12, 16, 24, 32, 48, 64};
        CMenu menu;
        if (!menu.CreatePopupMenu())
            break;
        for (int width : widths)
        {
            CString label;
            label.Format(L"%d px", width);
            menu.AppendMenu(MF_STRING | (width == m_width ? MF_CHECKED : 0), width, label);
        }
        auto button = GetDlgItem(ID_TOOL_WIDTH);
        if (!button->IsWindowVisible()) button = GetDlgItem(ID_TOOL_MORE);
        CRect position;
        button->GetWindowRect(&position);
        const int width = ::TrackPopupMenu(menu.GetSafeHmenu(), TPM_LEFTALIGN | TPM_LEFTBUTTON | TPM_RETURNCMD
            | TPM_NONOTIFY, position.left, position.bottom, 0, GetSafeHwnd(), nullptr);
        if (width > 0)
        {
            m_width = width;
            m_canvas.SetWidth(width);
            CString label;
            label.Format(L"%d px", width);
            GetDlgItem(ID_TOOL_WIDTH)->SetWindowText(label);
        }
        break;
    }
    case ID_TOOL_MORE: ShowMore(); break;
    default:
        if (id >= ID_TOOL_COLOR_FIRST && id <= ID_TOOL_COLOR_LAST)
        {
            (m_backgroundActive ? m_background : m_foreground) = Palette[id - ID_TOOL_COLOR_FIRST];
            m_canvas.SetColors(m_foreground, m_background);
        }
        break;
    }
    if (wasText != (m_canvas.Tool() == paint::CanvasTool::Text))
        LayoutInterface();
    UpdateMoreLabel();
    UpdateInterface();
    for (const auto& button : m_toolbar)
        if (button->IsWindowVisible())
            button->Invalidate(FALSE);
}
