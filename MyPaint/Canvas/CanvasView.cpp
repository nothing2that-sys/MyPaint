#include "pch.h"
#include "CanvasView.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <imm.h>
#include <new>

#pragma comment(lib, "imm32.lib")

namespace paint
{
namespace
{
constexpr std::array<int, 11> ZoomSteps{{25, 33, 50, 67, 75, 100, 125, 150, 200, 400, 800}};

bool IsOutline(CanvasTool tool) noexcept
{
    return tool == CanvasTool::Rectangle || tool == CanvasTool::Ellipse;
}

bool UsesEndpoints(CanvasTool tool) noexcept
{
    return tool == CanvasTool::Line || IsOutline(tool);
}

Shape OutlineShape(CanvasTool tool) noexcept
{
    return tool == CanvasTool::Ellipse ? Shape::Ellipse : Shape::Rectangle;
}

int Clamp(int value, int low, int high) noexcept
{
    return (std::min)((std::max)(value, low), high);
}

class SelectedObject
{
public:
    SelectedObject(HDC dc, HGDIOBJ object) : m_dc(dc), m_original(::SelectObject(dc, object)) {}
    ~SelectedObject() { if (m_original != nullptr && m_original != HGDI_ERROR) ::SelectObject(m_dc, m_original); }
    SelectedObject(const SelectedObject&) = delete;
    SelectedObject& operator=(const SelectedObject&) = delete;
    bool IsSelected() const noexcept { return m_original != nullptr && m_original != HGDI_ERROR; }

private:
    HDC m_dc;
    HGDIOBJ m_original;
};
}

BEGIN_MESSAGE_MAP(CanvasView, CWnd)
    ON_WM_PAINT()
    ON_MESSAGE(WM_PRINTCLIENT, &CanvasView::OnPrintClient)
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
    ON_WM_HSCROLL()
    ON_WM_VSCROLL()
    ON_WM_MOUSEWHEEL()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
    ON_WM_RBUTTONDOWN()
    ON_WM_RBUTTONUP()
    ON_WM_MOUSEMOVE()
    ON_WM_SETCURSOR()
    ON_WM_KEYDOWN()
    ON_WM_KEYUP()
    ON_MESSAGE(WM_MOUSELEAVE, &CanvasView::OnMouseLeave)
    ON_WM_CAPTURECHANGED()
    ON_WM_CTLCOLOR()
END_MESSAGE_MAP()

BOOL CanvasView::Create(CWnd* parent, UINT id, CanvasDocument& document)
{
    m_document = &document;
    m_textFont.lfHeight = -24;
    m_textFont.lfWeight = FW_NORMAL;
    m_textFont.lfCharSet = DEFAULT_CHARSET;
    wcscpy_s(m_textFont.lfFaceName, L"Malgun Gothic");
    const auto className = AfxRegisterWndClass(CS_DBLCLKS, ::LoadCursor(nullptr, IDC_CROSS), nullptr);
    return CWnd::CreateEx(0, className, L"MyPaint 캔버스",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPCHILDREN, CRect(0, 0, 0, 0), parent, id);
}

void CanvasView::SetTool(CanvasTool tool)
{
    CancelGesture();
    if (m_tool != tool)
        ClearSelection();
    m_tool = tool;
}

void CanvasView::SetColors(COLORREF foreground, COLORREF background) noexcept
{
    m_foreground = foreground;
    m_background = background;
    if (m_textEditor.GetSafeHwnd() != nullptr)
        m_textEditor.Invalidate(FALSE);
}

CSize CanvasView::ScaledSize() const noexcept
{
    if (m_document == nullptr)
        return CSize(0, 0);
    const CSize size = m_document->Size();
    return CSize((size.cx * m_zoom + 99) / 100, (size.cy * m_zoom + 99) / 100);
}

CPoint CanvasView::Origin() const noexcept
{
    CRect client;
    GetClientRect(&client);
    const CSize scaled = ScaledSize();
    return CPoint((std::max)(0L, (client.Width() - scaled.cx) / 2) - m_scroll.x,
        (std::max)(0L, (client.Height() - scaled.cy) / 2) - m_scroll.y);
}

CPoint CanvasView::ImageAt(CPoint clientPoint) const noexcept
{
    const CPoint origin = Origin();
    const CSize scaled = ScaledSize();
    if (scaled.cx == 0 || scaled.cy == 0)
        return CPoint(-1, -1);
    const CSize size = m_document->Size();
    const CSize distance = clientPoint - origin;
    return CPoint(static_cast<LONG>(std::floor(static_cast<double>(distance.cx) * size.cx / scaled.cx)),
        static_cast<LONG>(std::floor(static_cast<double>(distance.cy) * size.cy / scaled.cy)));
}

CPoint CanvasView::ClampedImageAt(CPoint point) const noexcept
{
    const CPoint pixel = ImageAt(point);
    const CSize size = m_document->Size();
    return CPoint(Clamp(pixel.x, 0, size.cx - 1), Clamp(pixel.y, 0, size.cy - 1));
}

CPoint CanvasView::ClientAt(CPoint imagePoint) const noexcept
{
    const CPoint origin = Origin();
    const CSize scaled = ScaledSize();
    const CSize size = m_document->Size();
    return CPoint(origin.x + (2 * imagePoint.x + 1) * scaled.cx / (2 * size.cx),
        origin.y + (2 * imagePoint.y + 1) * scaled.cy / (2 * size.cy));
}

void CanvasView::SetZoom(int percent)
{
    CRect client;
    GetClientRect(&client);
    ZoomAt(percent, client.CenterPoint());
}

void CanvasView::FitToWindow()
{
    if (IsEditing())
        return;
    m_fitToWindow = true;
    m_scroll = CPoint(0, 0);
    RecalculateScroll();
    Notify();
}

void CanvasView::ZoomAt(int percent, CPoint anchor)
{
    if (IsEditing())
        return;
    m_fitToWindow = false;
    percent = Clamp(percent, ZoomSteps.front(), ZoomSteps.back());
    if (percent == m_zoom)
        return;
    const CPoint oldOrigin = Origin();
    const CSize oldScaled = ScaledSize();
    if (oldScaled.cx == 0 || oldScaled.cy == 0)
        return;
    const double xFraction = static_cast<double>(anchor.x - oldOrigin.x) / oldScaled.cx;
    const double yFraction = static_cast<double>(anchor.y - oldOrigin.y) / oldScaled.cy;
    m_zoom = percent;
    RecalculateScroll();
    const CSize scaled = ScaledSize();
    ScrollTo(CPoint(static_cast<int>(std::lround(xFraction * scaled.cx - anchor.x)),
        static_cast<int>(std::lround(yFraction * scaled.cy - anchor.y))));
    Notify();
}

void CanvasView::RecalculateScroll()
{
    if (m_syncing || GetSafeHwnd() == nullptr)
        return;
    m_syncing = true;
    CRect window;
    GetWindowRect(&window);
    const auto dpi = ::GetDpiForWindow(GetSafeHwnd());
    const int barWidth = ::GetSystemMetricsForDpi(SM_CXVSCROLL, dpi);
    const int barHeight = ::GetSystemMetricsForDpi(SM_CYHSCROLL, dpi);
    if (m_fitToWindow && m_document != nullptr && !window.IsRectEmpty())
    {
        const CSize size = m_document->Size();
        if (size.cx > 0 && size.cy > 0)
        {
            m_zoom = Clamp((std::min)(100 * window.Width() / size.cx,
                100 * window.Height() / size.cy), 1, 100);
            m_scroll = CPoint(0, 0);
        }
    }
    const CSize scaled = ScaledSize();
    bool horizontal = scaled.cx > window.Width();
    const bool vertical = scaled.cy > window.Height() - (horizontal ? barHeight : 0);
    horizontal = scaled.cx > window.Width() - (vertical ? barWidth : 0);
    ShowScrollBar(SB_HORZ, horizontal);
    ShowScrollBar(SB_VERT, vertical);
    ScrollTo(m_scroll);
    m_syncing = false;
}

void CanvasView::ScrollTo(CPoint position)
{
    CRect client;
    GetClientRect(&client);
    const CSize scaled = ScaledSize();
    m_scroll.x = Clamp(position.x, 0, (std::max)(0L, scaled.cx - client.Width()));
    m_scroll.y = Clamp(position.y, 0, (std::max)(0L, scaled.cy - client.Height()));
    if (scaled.cx > client.Width())
    {
        SCROLLINFO info{sizeof(SCROLLINFO), SIF_RANGE | SIF_PAGE | SIF_POS};
        info.nMax = scaled.cx - 1;
        info.nPage = client.Width();
        info.nPos = m_scroll.x;
        SetScrollInfo(SB_HORZ, &info, TRUE);
    }
    if (scaled.cy > client.Height())
    {
        SCROLLINFO info{sizeof(SCROLLINFO), SIF_RANGE | SIF_PAGE | SIF_POS};
        info.nMax = scaled.cy - 1;
        info.nPage = client.Height();
        info.nPos = m_scroll.y;
        SetScrollInfo(SB_VERT, &info, TRUE);
    }
    Invalidate(FALSE);
}

void CanvasView::Scroll(int axis, UINT code)
{
    if (IsEditing())
        return;
    CPoint next = m_scroll;
    auto& position = axis == SB_HORZ ? next.x : next.y;
    SCROLLINFO info{sizeof(SCROLLINFO), SIF_PAGE | SIF_RANGE | SIF_TRACKPOS};
    if (!GetScrollInfo(axis, &info, info.fMask))
        return;
    switch (code)
    {
    case SB_LINELEFT: position -= 24; break;
    case SB_LINERIGHT: position += 24; break;
    case SB_PAGELEFT: position -= info.nPage; break;
    case SB_PAGERIGHT: position += info.nPage; break;
    case SB_LEFT: position = 0; break;
    case SB_RIGHT: position = info.nMax; break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION: position = info.nTrackPos; break;
    default: return;
    }
    ScrollTo(next);
}

void CanvasView::OnHScroll(UINT code, UINT, CScrollBar*) { Scroll(SB_HORZ, code); }
void CanvasView::OnVScroll(UINT code, UINT, CScrollBar*) { Scroll(SB_VERT, code); }

BOOL CanvasView::OnMouseWheel(UINT flags, short delta, CPoint point)
{
    if (IsEditing())
        return TRUE;
    if ((flags & MK_CONTROL) != 0)
    {
        m_zoomWheelDelta += delta;
        ScreenToClient(&point);
        while (std::abs(m_zoomWheelDelta) >= WHEEL_DELTA)
        {
            const bool up = m_zoomWheelDelta > 0;
            m_zoomWheelDelta += up ? -WHEEL_DELTA : WHEEL_DELTA;
            if (up)
            {
                const auto next = std::upper_bound(ZoomSteps.begin(), ZoomSteps.end(), m_zoom);
                if (next != ZoomSteps.end()) ZoomAt(*next, point);
            }
            else
            {
                const auto next = std::lower_bound(ZoomSteps.begin(), ZoomSteps.end(), m_zoom);
                if (next != ZoomSteps.begin()) ZoomAt(*(next - 1), point);
            }
        }
    }
    else
    {
        m_wheelDelta += delta;
        const int steps = m_wheelDelta / WHEEL_DELTA;
        m_wheelDelta %= WHEEL_DELTA;
        const CPoint offset((flags & MK_SHIFT) != 0 ? -72 * steps : 0, (flags & MK_SHIFT) == 0 ? -72 * steps : 0);
        ScrollTo(m_scroll + CSize(offset.x, offset.y));
    }
    return TRUE;
}

void CanvasView::OnSize(UINT type, int width, int height)
{
    CWnd::OnSize(type, width, height);
    const int priorZoom = m_zoom;
    RecalculateScroll();
    LayoutTextEditor();
    if (m_zoom != priorZoom)
        Notify();
}

BOOL CanvasView::OnEraseBkgnd(CDC*) { return TRUE; }

void CanvasView::OnPaint()
{
    CPaintDC target(this);
    CRect client;
    GetClientRect(&client);
    if (client.IsRectEmpty())
        return;
    if (m_buffer.Size() != client.Size() && !m_buffer.Allocate(client.Size()))
    {
        Render(target, client);
        return;
    }
    CDC buffer;
    if (!buffer.CreateCompatibleDC(&target))
    {
        Render(target, client);
        return;
    }
    SelectedObject bitmap(buffer.GetSafeHdc(), m_buffer.Handle());
    if (!bitmap.IsSelected())
    {
        Render(target, client);
        return;
    }
    Render(buffer, client);
    target.BitBlt(0, 0, client.Width(), client.Height(), &buffer, 0, 0, SRCCOPY);
}

LRESULT CanvasView::OnPrintClient(WPARAM dc, LPARAM flags)
{
    if (dc == 0 || ((flags & PRF_CHECKVISIBLE) && !IsWindowVisible()))
        return 0;
    CRect client;
    GetClientRect(&client);
    Render(*CDC::FromHandle(reinterpret_cast<HDC>(dc)), client);
    return 0;
}

void CanvasView::Render(CDC& dc, const CRect& client)
{
    dc.FillSolidRect(client, RGB(223, 227, 235));
    if (m_document == nullptr || m_document->Pixels() == nullptr)
        return;
    const CSize size = m_document->Size();
    const CSize scaled = ScaledSize();
    const CPoint origin = Origin();
    const BITMAPINFO info = Dib32::Info(size);
    dc.SetStretchBltMode(COLORONCOLOR);
    ::StretchDIBits(dc.GetSafeHdc(), origin.x, origin.y, scaled.cx, scaled.cy, 0, 0,
        size.cx, size.cy, m_document->Pixels(), &info, DIB_RGB_COLORS, SRCCOPY);
    DrawPreview(dc);
    DrawSelection(dc);
}

void CanvasView::DrawPreview(CDC& dc)
{
    if (m_points.empty())
        return;
    const CPoint origin = Origin();
    const CSize scaled = ScaledSize();
    const int saved = dc.SaveDC();
    if (saved == 0)
        return;
    dc.IntersectClipRect(CRect(origin, scaled));
    {
        const int width = m_tool == CanvasTool::Pencil ? 1 : m_width;
        const int shownWidth = (std::max)(1, MulDiv(width, m_zoom, 100));
        const CPoint start = ClientAt(m_points.front());
        const CPoint end = ClientAt(GestureEndpoint());
        if (IsOutline(m_tool) && start.x != end.x && start.y != end.y)
            DrawShapeOutline(dc.GetSafeHdc(), OutlineShape(m_tool), start, end, m_gestureColor, shownWidth);
        else
        {
            CPen pen;
            if (pen.CreatePen(PS_SOLID, shownWidth, m_gestureColor))
            {
                SelectedObject selected(dc.GetSafeHdc(), pen.GetSafeHandle());
                if (selected.IsSelected())
                {
                    if (m_points.size() == 1 && shownWidth > 1)
                    {
                        CBrush brush(m_gestureColor);
                        SelectedObject selectedBrush(dc.GetSafeHdc(), brush.GetSafeHandle());
                        if (selectedBrush.IsSelected())
                        {
                            const CPoint edge(start.x - shownWidth / 2, start.y - shownWidth / 2);
                            dc.Ellipse(CRect(edge, CSize(shownWidth, shownWidth)));
                        }
                    }
                    else
                    {
                        dc.SetPixelV(start.x, start.y, m_gestureColor);
                        dc.MoveTo(start);
                        for (std::size_t i = 1; i < m_points.size(); ++i)
                            dc.LineTo(i == m_points.size() - 1 ? end : ClientAt(m_points[i]));
                    }
                }
            }
        }
    }
    dc.RestoreDC(saved);
}

void CanvasView::StartGesture(CPoint point, bool secondary, bool shift)
{
    if (m_tool == CanvasTool::Select)
    {
        if (!secondary)
            StartSelection(point);
        return;
    }
    const CPoint pixel = ImageAt(point);
    if (IsEditing() || !m_document->Bounds().PtInRect(pixel))
        return;
    const COLORREF color = secondary ? m_background : m_foreground;
    if (m_tool == CanvasTool::Fill)
    {
        SetFocus();
        if (!m_document->Fill(pixel, color))
            AfxMessageBox(L"색을 채울 수 없습니다.", MB_OK | MB_ICONERROR);
        Invalidate(FALSE);
        Notify();
        return;
    }
    if (m_tool == CanvasTool::Pick)
    {
        SetFocus();
        GetParent()->SendMessage(CanvasColorPicked, secondary, m_document->ColorAt(pixel));
        return;
    }
    if (m_tool == CanvasTool::Text)
    {
        BeginText(pixel, secondary);
        return;
    }
    try { m_points.push_back(pixel); }
    catch (const std::bad_alloc&) { return; }
    m_secondary = secondary;
    m_gestureShift = shift;
    m_gestureColor = m_tool == CanvasTool::Eraser ? m_background : color;
    SetFocus();
    SetCapture();
    Invalidate(FALSE);
}

void CanvasView::UpdateGesture(CPoint point, bool shift)
{
    if (m_selectionDrag != SelectionDrag::None)
    {
        UpdateSelection(point);
        return;
    }
    if (m_points.empty())
        return;
    SetGestureShift(shift);
    const CPoint pixel = ClampedImageAt(point);
    if (pixel == m_points.back())
        return;
    try
    {
        if (UsesEndpoints(m_tool) && m_points.size() == 2)
            m_points.back() = pixel;
        else if (pixel != m_points.back())
            m_points.push_back(pixel);
    }
    catch (const std::bad_alloc&) { CancelGesture(); }
    Invalidate(FALSE);
}

void CanvasView::FinishGesture(CPoint point, bool secondary, bool shift)
{
    if (!secondary && m_selectionDrag != SelectionDrag::None)
    {
        FinishSelection(point);
        return;
    }
    if (m_points.empty() || secondary != m_secondary)
        return;
    UpdateGesture(point, shift);
    if (m_points.empty())
        return;
    m_points.back() = GestureEndpoint();
    const bool committed = IsOutline(m_tool)
        ? m_document->CommitShape(OutlineShape(m_tool), m_points.front(), m_points.back(), m_gestureColor, m_width)
        : m_document->CommitStroke(m_points, m_gestureColor, m_tool == CanvasTool::Pencil ? 1 : m_width);
    CancelGesture();
    if (!committed)
        AfxMessageBox(L"편집을 적용할 수 없습니다.", MB_OK | MB_ICONERROR);
    Notify();
}

void CanvasView::OnMouseMove(UINT flags, CPoint point)
{
    if (!m_tracking)
    {
        TRACKMOUSEEVENT tracking{sizeof(TRACKMOUSEEVENT), TME_LEAVE, GetSafeHwnd(), 0};
        m_tracking = ::TrackMouseEvent(&tracking) != FALSE;
    }
    UpdateGesture(point, (flags & MK_SHIFT) != 0);
    const CPoint pixel = ImageAt(point);
    const CPoint statusPixel = m_document->Bounds().PtInRect(pixel) ? pixel : CPoint(-1, -1);
    if (statusPixel != m_cursorPixel)
    {
        m_cursorPixel = statusPixel;
        Notify();
    }
}

HCURSOR CanvasView::SelectionCursor(CPoint point) const
{
    if (m_selectionDrag == SelectionDrag::Move || m_selectionDrag == SelectionDrag::Paste)
        return ::LoadCursor(nullptr, IDC_SIZEALL);
    const CRect& area = IsPastePending() ? m_floatingRect : m_selection;
    const CPoint pixel = ImageAt(point);
    return ::LoadCursor(nullptr, m_selectionDrag == SelectionDrag::None
        && m_document != nullptr && m_document->Bounds().PtInRect(pixel) && area.PtInRect(pixel)
        ? IDC_SIZEALL : IDC_CROSS);
}

BOOL CanvasView::OnSetCursor(CWnd* window, UINT hitTest, UINT message)
{
    if (window == this && hitTest == HTCLIENT && m_tool == CanvasTool::Select)
    {
        CPoint point;
        if (::GetCursorPos(&point))
        {
            ScreenToClient(&point);
            if (const HCURSOR cursor = SelectionCursor(point))
            {
                ::SetCursor(cursor);
                return TRUE;
            }
        }
    }
    return CWnd::OnSetCursor(window, hitTest, message);
}

void CanvasView::SetGestureShift(bool shift)
{
    if (!m_points.empty() && UsesEndpoints(m_tool) && shift != m_gestureShift)
    {
        m_gestureShift = shift;
        Invalidate(FALSE);
    }
}

CPoint CanvasView::GestureEndpoint() const noexcept
{
    const CPoint end = m_points.back();
    if (!m_gestureShift || !UsesEndpoints(m_tool))
        return end;

    const CPoint start = m_points.front();
    const int dx = end.x - start.x;
    const int dy = end.y - start.y;
    const int width = std::abs(dx);
    const int height = std::abs(dy);
    if (width == 0 && height == 0)
        return end;

    if (m_tool == CanvasTool::Line)
    {
        constexpr double tangent22 = 0.414213562373095;
        if (height <= width * tangent22)
            return CPoint(end.x, start.y);
        if (width <= height * tangent22)
            return CPoint(start.x, end.y);
    }

    const CSize size = m_document->Size();
    const int right = size.cx - 1 - start.x;
    const int bottom = size.cy - 1 - start.y;
    const bool leftward = dx < 0 || (dx == 0 && start.x > right);
    const bool upward = dy < 0 || (dy == 0 && start.y > bottom);
    const int desired = m_tool == CanvasTool::Line ? (width + height + 1) / 2 : (std::max)(width, height);
    const int availableX = leftward ? start.x : right;
    const int availableY = upward ? start.y : bottom;
    const int extent = (std::min)(desired, (std::min)(availableX, availableY));
    return CPoint(start.x + (leftward ? -extent : extent), start.y + (upward ? -extent : extent));
}

void CanvasView::OnKeyDown(UINT key, UINT count, UINT flags)
{
    if (key == VK_SHIFT)
        SetGestureShift(true);
    CWnd::OnKeyDown(key, count, flags);
}

void CanvasView::OnKeyUp(UINT key, UINT count, UINT flags)
{
    if (key == VK_SHIFT)
        SetGestureShift((::GetKeyState(VK_SHIFT) & 0x8000) != 0);
    CWnd::OnKeyUp(key, count, flags);
}

LRESULT CanvasView::OnMouseLeave(WPARAM, LPARAM)
{
    m_tracking = false;
    m_cursorPixel = CPoint(-1, -1);
    Notify();
    return 0;
}

void CanvasView::OnCaptureChanged(CWnd* newOwner)
{
    CWnd::OnCaptureChanged(newOwner);
    if (m_selectionDrag != SelectionDrag::None)
    {
        if (m_selectionDrag == SelectionDrag::Paste)
            m_floatingRect.MoveToXY(m_selectionBase);
        else
            ResetFloatingSelection();
        m_selectionDrag = SelectionDrag::None;
        Invalidate(FALSE);
        Notify();
    }
    if (!m_points.empty())
    {
        m_points.clear();
        Invalidate(FALSE);
        Notify();
    }
}

void CanvasView::OnLButtonDown(UINT flags, CPoint point) { StartGesture(point, false, (flags & MK_SHIFT) != 0); }
void CanvasView::OnLButtonUp(UINT flags, CPoint point) { FinishGesture(point, false, (flags & MK_SHIFT) != 0); }
void CanvasView::OnRButtonDown(UINT flags, CPoint point) { StartGesture(point, true, (flags & MK_SHIFT) != 0); }
void CanvasView::OnRButtonUp(UINT flags, CPoint point) { FinishGesture(point, true, (flags & MK_SHIFT) != 0); }

void CanvasView::CancelGesture()
{
    if (!IsEditing())
        return;
    m_points.clear();
    ResetFloatingSelection();
    m_selectionDrag = SelectionDrag::None;
    if (m_textEditor.GetSafeHwnd() != nullptr)
    {
        const bool focused = ::GetFocus() == m_textEditor.GetSafeHwnd();
        m_textEditor.DestroyWindow();
        if (focused)
            SetFocus();
    }
    if (::GetCapture() == GetSafeHwnd())
        ::ReleaseCapture();
    Invalidate(FALSE);
}

bool CanvasView::IsTextInput(HWND window) const noexcept
{
    return window != nullptr && window == m_textEditor.GetSafeHwnd();
}

BOOL CanvasView::HandleTextKey(const MSG& message)
{
    if (message.message != WM_KEYDOWN || (message.wParam != VK_RETURN && message.wParam != VK_ESCAPE))
        return FALSE;

    const HWND editor = m_textEditor.GetSafeHwnd();
    const HIMC input = ::ImmGetContext(editor);
    if (input != nullptr)
    {
        const LONG composing = ::ImmGetCompositionStringW(input, GCS_COMPSTR, nullptr, 0);
        ::ImmReleaseContext(editor, input);
        if (composing > 0)
            return FALSE;
    }

    if (message.wParam == VK_RETURN)
        FinishText();
    else
    {
        CancelGesture();
        Notify();
    }
    return TRUE;
}

void CanvasView::SetTextFont(const LOGFONT& font)
{
    m_textFont = font;
    UpdateEditorFont();
    LayoutTextEditor();
}

void CanvasView::BeginText(CPoint anchor, bool secondary)
{
    constexpr UINT TextEditorId = 1040;
    m_textAnchor = anchor;
    m_textSecondary = secondary;
    if (!m_textEditor.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
        CRect(0, 0, 0, 0), this, TextEditorId))
    {
        AfxMessageBox(L"텍스트 입력을 시작할 수 없습니다.", MB_OK | MB_ICONERROR);
        return;
    }
    UpdateEditorFont();
    LayoutTextEditor();
    m_textEditor.SetFocus();
}

void CanvasView::FinishText()
{
    CString text;
    m_textEditor.GetWindowText(text);
    const COLORREF color = m_textSecondary ? m_background : m_foreground;
    if (!m_document->CommitText(m_textAnchor, text, m_textFont, color))
    {
        AfxMessageBox(L"텍스트를 적용할 수 없습니다.", MB_OK | MB_ICONERROR);
        m_textEditor.SetFocus();
        return;
    }
    CancelGesture();
    Notify();
}

void CanvasView::LayoutTextEditor()
{
    if (m_textEditor.GetSafeHwnd() == nullptr)
        return;
    CRect client;
    GetClientRect(&client);
    const CPoint origin = Origin();
    const CSize display = ScaledSize();
    const CSize image = m_document->Size();
    const CPoint anchor(origin.x + MulDiv(m_textAnchor.x, display.cx, image.cx),
        origin.y + MulDiv(m_textAnchor.y, display.cy, image.cy));
    const int width = (std::min)(client.Width(), static_cast<int>((std::max)(100L, client.right - anchor.x - 4)));
    const int height = (std::min)(client.Height(), (std::max)(25, MulDiv(-m_textFont.lfHeight, m_zoom, 100) + 8));
    m_textEditor.MoveWindow(Clamp(anchor.x, 0, client.Width() - width),
        Clamp(anchor.y, 0, client.Height() - height), width, height);
}

void CanvasView::UpdateEditorFont()
{
    if (m_textEditor.GetSafeHwnd() == nullptr)
        return;
    LOGFONT scaled = m_textFont;
    scaled.lfHeight = -(std::max)(8, MulDiv(-scaled.lfHeight, m_zoom, 100));
    scaled.lfWidth = MulDiv(scaled.lfWidth, m_zoom, 100);
    CFont next;
    if (next.CreateFontIndirect(&scaled))
    {
        m_textEditor.SetFont(&next);
        m_editorFont.DeleteObject();
        m_editorFont.Attach(static_cast<HFONT>(next.Detach()));
    }
}

HBRUSH CanvasView::OnCtlColor(CDC* dc, CWnd* window, UINT type)
{
    if (window->GetSafeHwnd() == m_textEditor.GetSafeHwnd() && type == CTLCOLOR_EDIT)
    {
        dc->SetTextColor(m_textSecondary ? m_background : m_foreground);
        dc->SetBkColor(::GetSysColor(COLOR_WINDOW));
        return ::GetSysColorBrush(COLOR_WINDOW);
    }
    return CWnd::OnCtlColor(dc, window, type);
}

void CanvasView::DocumentChanged()
{
    CancelGesture();
    ClearSelection();
    m_cursorPixel = CPoint(-1, -1);
    RecalculateScroll();
    Invalidate(FALSE);
    Notify();
}

void CanvasView::ClearSelection()
{
    if (!m_selection.IsRectEmpty())
    {
        m_selection.SetRectEmpty();
        Invalidate(FALSE);
        Notify();
    }
}

CRect CanvasView::ImageRectToClient(const CRect& rect) const noexcept
{
    const CPoint origin = Origin();
    const CSize scaled = ScaledSize();
    const CSize size = m_document->Size();
    const auto scaleEdge = [](LONG edge, LONG from, LONG to) {
        return static_cast<LONG>(std::ceil(static_cast<double>(edge) * to / from));
    };
    return CRect(origin.x + scaleEdge(rect.left, size.cx, scaled.cx),
        origin.y + scaleEdge(rect.top, size.cy, scaled.cy),
        origin.x + scaleEdge(rect.right, size.cx, scaled.cx),
        origin.y + scaleEdge(rect.bottom, size.cy, scaled.cy));
}

void CanvasView::DrawSelection(CDC& dc)
{
    const CRect selection = m_selectionDrag == SelectionDrag::None && !IsPastePending()
        ? m_selection : m_floatingRect;
    if (selection.IsRectEmpty())
        return;
    const int saved = dc.SaveDC();
    if (saved == 0)
        return;
    const CRect canvas = ImageRectToClient(m_document->Bounds());
    dc.IntersectClipRect(canvas);
    if (!m_selectionSource.IsRectEmpty())
        dc.FillSolidRect(ImageRectToClient(m_selectionSource), m_background);
    const CRect target = ImageRectToClient(selection);
    if (!m_selectionPixels.empty() && !target.IsRectEmpty())
    {
        const CSize size = selection.Size();
        const BITMAPINFO info = Dib32::Info(size);
        ::StretchDIBits(dc.GetSafeHdc(), target.left, target.top, target.Width(), target.Height(),
            0, 0, size.cx, size.cy, m_selectionPixels.data(), &info, DIB_RGB_COLORS, SRCCOPY);
    }
    if (!target.IsRectEmpty())
    {
        CBrush light(RGB(255, 255, 255));
        dc.FrameRect(target, &light);
        CPen dark;
        if (dark.CreatePen(PS_DASH, 1, RGB(0, 0, 0)))
        {
            SelectedObject pen(dc.GetSafeHdc(), dark.GetSafeHandle());
            SelectedObject brush(dc.GetSafeHdc(), ::GetStockObject(NULL_BRUSH));
            if (pen.IsSelected() && brush.IsSelected())
                dc.Rectangle(target);
        }
    }
    dc.RestoreDC(saved);
}

void CanvasView::StartSelection(CPoint point)
{
    if (m_selectionDrag != SelectionDrag::None)
        return;
    const CPoint pixel = ImageAt(point);
    const bool onImage = m_document->Bounds().PtInRect(pixel);

    if (IsPastePending())
    {
        if (!onImage || !m_floatingRect.PtInRect(pixel))
        {
            if (CommitPaste())
                ClearSelection();
            else
                AfxMessageBox(L"붙여넣기를 적용할 수 없습니다.", MB_OK | MB_ICONERROR);
            return;
        }
        m_selectionDrag = SelectionDrag::Paste;
    }
    else if (!onImage)
    {
        ClearSelection();
        return;
    }
    else if (m_selection.PtInRect(pixel))
    {
        if (!m_document->CopyPixels(m_selection, m_selectionPixels))
        {
            AfxMessageBox(L"선택 영역을 이동할 수 없습니다.", MB_OK | MB_ICONERROR);
            ResetFloatingSelection();
            return;
        }
        m_selectionDrag = SelectionDrag::Move;
        m_selectionSource = m_selection;
        m_floatingRect = m_selection;
    }
    else
    {
        m_selectionDrag = SelectionDrag::Define;
        m_floatingRect = CRect(pixel, CSize(1, 1));
    }
    m_selectionAnchor = pixel;
    m_selectionBase = m_floatingRect.TopLeft();
    SetFocus();
    SetCapture();
    if (const HCURSOR cursor = SelectionCursor(point))
        ::SetCursor(cursor);
    Invalidate(FALSE);
    Notify();
}

void CanvasView::UpdateSelection(CPoint point)
{
    if (m_selectionDrag == SelectionDrag::Define)
    {
        const CPoint pixel = ClampedImageAt(point);
        m_floatingRect = CRect((std::min)(m_selectionAnchor.x, pixel.x),
            (std::min)(m_selectionAnchor.y, pixel.y), (std::max)(m_selectionAnchor.x, pixel.x) + 1,
            (std::max)(m_selectionAnchor.y, pixel.y) + 1);
    }
    else
    {
        const CPoint next = m_selectionBase + (ImageAt(point) - m_selectionAnchor);
        const CSize size = m_document->Size();
        m_floatingRect.MoveToXY(Clamp(next.x, 1 - m_floatingRect.Width(), size.cx - 1),
            Clamp(next.y, 1 - m_floatingRect.Height(), size.cy - 1));
    }
    Invalidate(FALSE);
}

void CanvasView::FinishSelection(CPoint point)
{
    UpdateSelection(point);
    const auto completed = m_selectionDrag;
    m_selectionDrag = SelectionDrag::None;
    if (::GetCapture() == GetSafeHwnd())
        ::ReleaseCapture();

    if (completed == SelectionDrag::Define)
    {
        m_selection = m_floatingRect;
        ResetFloatingSelection();
    }
    else if (completed == SelectionDrag::Move)
    {
        if (!CommitFloatingSelection())
        {
            ResetFloatingSelection();
            AfxMessageBox(L"선택 영역을 이동할 수 없습니다.", MB_OK | MB_ICONERROR);
        }
    }
    if (const HCURSOR cursor = SelectionCursor(point))
        ::SetCursor(cursor);
    Invalidate(FALSE);
    Notify();
}

bool CanvasView::BeginPaste(CSize size, std::vector<Pixel>&& pixels)
{
    if (IsEditing() || !CanvasDocument::IsValidSize(size)
        || pixels.size() != static_cast<std::size_t>(size.cx) * size.cy)
        return false;
    SetTool(CanvasTool::Select);
    ClearSelection();
    m_floatingRect = CRect(ClampedImageAt(CPoint(0, 0)), size);
    m_selectionPixels.swap(pixels);
    SetFocus();
    Invalidate(FALSE);
    Notify();
    return true;
}

bool CanvasView::CommitPaste()
{
    return IsPastePending() && m_selectionDrag == SelectionDrag::None && CommitFloatingSelection();
}

bool CanvasView::DeleteSelection()
{
    if (IsPastePending())
    {
        CancelGesture();
        return true;
    }
    if (!HasSelection() || !m_document->ClearRegion(m_selection, m_background))
        return false;
    ClearSelection();
    return true;
}

bool CanvasView::CommitFloatingSelection()
{
    if (!m_document->CommitSelection(m_selectionSource, m_floatingRect, m_selectionPixels, m_background))
        return false;
    m_selection.IntersectRect(m_document->Bounds(), m_floatingRect);
    ResetFloatingSelection();
    Invalidate(FALSE);
    Notify();
    return true;
}

void CanvasView::ResetFloatingSelection() noexcept
{
    std::vector<Pixel>().swap(m_selectionPixels);
    m_selectionSource.SetRectEmpty();
    m_floatingRect.SetRectEmpty();
}

void CanvasView::Notify() const
{
    if (const auto parent = GetParent())
        parent->SendMessage(CanvasStateChanged);
}
}
