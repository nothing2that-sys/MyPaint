#pragma once

#include "CanvasDocument.h"

namespace paint
{
constexpr UINT CanvasStateChanged = WM_APP + 20;
constexpr UINT CanvasColorPicked = WM_APP + 21;

enum class CanvasTool
{
    Pencil,
    Brush,
    Eraser,
    Line,
    Rectangle,
    Ellipse,
    Fill,
    Pick,
    Text,
    Select
};

class CanvasView : public CWnd
{
public:
    BOOL Create(CWnd* parent, UINT id, CanvasDocument& document);
    void SetTool(CanvasTool tool);
    CanvasTool Tool() const noexcept { return m_tool; }
    void SetColors(COLORREF foreground, COLORREF background) noexcept;
    void SetWidth(int width) noexcept { m_width = width; }
    int Zoom() const noexcept { return m_zoom; }
    void SetZoom(int percent);
    void FitToWindow();
    bool IsEditing() const noexcept
    {
        return !m_points.empty() || m_textEditor.GetSafeHwnd() != nullptr
            || m_selectionDrag != SelectionDrag::None || IsPastePending();
    }
    bool HasSelection() const noexcept { return !IsEditing() && !m_selection.IsRectEmpty(); }
    CRect Selection() const noexcept { return m_selection; }
    bool IsPastePending() const noexcept { return !m_selectionPixels.empty() && m_selectionSource.IsRectEmpty(); }
    bool BeginPaste(CSize size, std::vector<Pixel>&& pixels);
    bool CommitPaste();
    bool DeleteSelection();
    void ClearSelection();
    bool IsTextInput(HWND window) const noexcept;
    BOOL HandleTextKey(const MSG& message);
    LOGFONT TextFont() const noexcept { return m_textFont; }
    void SetTextFont(const LOGFONT& font);
    void CancelGesture();
    void DocumentChanged();
    CPoint CursorPixel() const noexcept { return m_cursorPixel; }
    CPoint ImageAt(CPoint clientPoint) const noexcept;
    CPoint ClientAt(CPoint imagePoint) const noexcept;

protected:
    afx_msg void OnPaint();
    afx_msg LRESULT OnPrintClient(WPARAM dc, LPARAM flags);
    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    afx_msg void OnSize(UINT type, int width, int height);
    afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* bar);
    afx_msg void OnVScroll(UINT code, UINT position, CScrollBar* bar);
    afx_msg BOOL OnMouseWheel(UINT flags, short delta, CPoint point);
    afx_msg void OnLButtonDown(UINT flags, CPoint point);
    afx_msg void OnLButtonUp(UINT flags, CPoint point);
    afx_msg void OnRButtonDown(UINT flags, CPoint point);
    afx_msg void OnRButtonUp(UINT flags, CPoint point);
    afx_msg void OnMouseMove(UINT flags, CPoint point);
    afx_msg BOOL OnSetCursor(CWnd* window, UINT hitTest, UINT message);
    afx_msg void OnKeyDown(UINT key, UINT count, UINT flags);
    afx_msg void OnKeyUp(UINT key, UINT count, UINT flags);
    afx_msg LRESULT OnMouseLeave(WPARAM, LPARAM);
    afx_msg void OnCaptureChanged(CWnd* newOwner);
    afx_msg HBRUSH OnCtlColor(CDC* dc, CWnd* window, UINT type);
    DECLARE_MESSAGE_MAP()

private:
    enum class SelectionDrag { None, Define, Move, Paste };

    CSize ScaledSize() const noexcept;
    CPoint Origin() const noexcept;
    CPoint ClampedImageAt(CPoint point) const noexcept;
    void RecalculateScroll();
    void Scroll(int axis, UINT code);
    void ScrollTo(CPoint position);
    void ZoomAt(int percent, CPoint anchor);
    void StartGesture(CPoint point, bool secondary, bool shift);
    void UpdateGesture(CPoint point, bool shift);
    void FinishGesture(CPoint point, bool secondary, bool shift);
    CPoint GestureEndpoint() const noexcept;
    void SetGestureShift(bool shift);
    void Notify() const;
    void Render(CDC& dc, const CRect& client);
    void DrawPreview(CDC& dc);
    void DrawSelection(CDC& dc);
    CRect ImageRectToClient(const CRect& rect) const noexcept;
    void StartSelection(CPoint point);
    void UpdateSelection(CPoint point);
    void FinishSelection(CPoint point);
    HCURSOR SelectionCursor(CPoint point) const;
    bool CommitFloatingSelection();
    void ResetFloatingSelection() noexcept;
    void BeginText(CPoint anchor, bool secondary);
    void FinishText();
    void LayoutTextEditor();
    void UpdateEditorFont();

    CanvasDocument* m_document = nullptr;
    Dib32 m_buffer;
    CPoint m_scroll{0, 0};
    CPoint m_cursorPixel{-1, -1};
    CanvasTool m_tool = CanvasTool::Pencil;
    COLORREF m_foreground = RGB(0, 0, 0);
    COLORREF m_background = RGB(255, 255, 255);
    COLORREF m_gestureColor = RGB(0, 0, 0);
    int m_width = 4;
    int m_zoom = 100;
    bool m_fitToWindow = false;
    bool m_gestureShift = false;
    int m_wheelDelta = 0;
    int m_zoomWheelDelta = 0;
    bool m_secondary = false;
    bool m_tracking = false;
    bool m_syncing = false;
    std::vector<CPoint> m_points;
    CFont m_editorFont;
    CEdit m_textEditor;
    LOGFONT m_textFont{};
    CPoint m_textAnchor{0, 0};
    bool m_textSecondary = false;
    CRect m_selection{0, 0, 0, 0};
    CRect m_selectionSource{0, 0, 0, 0};
    CRect m_floatingRect{0, 0, 0, 0};
    CPoint m_selectionAnchor{0, 0};
    CPoint m_selectionBase{0, 0};
    SelectionDrag m_selectionDrag = SelectionDrag::None;
    std::vector<Pixel> m_selectionPixels;
};
}
