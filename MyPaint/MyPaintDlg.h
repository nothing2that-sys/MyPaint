#pragma once

#include "Canvas/CanvasView.h"
#include "Mcp/McpLog.h"

#include <memory>
#include <vector>

class CMyPaintDlg : public CDialog
{
public:
    explicit CMyPaintDlg(CWnd* pParent = nullptr);

#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_MYPAINT_DIALOG };
#endif

protected:
    void DoDataExchange(CDataExchange* pDX) override;

    BOOL OnInitDialog() override;
    BOOL PreTranslateMessage(MSG* message) override;
    void OnOK() override;
    void OnCancel() override;
    afx_msg void OnClose();
    afx_msg void OnDestroy();
    afx_msg void OnSize(UINT type, int width, int height);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    afx_msg LRESULT OnDpiChanged(WPARAM dpi, LPARAM rectangle);
    afx_msg LRESULT OnCanvasChanged(WPARAM, LPARAM);
    afx_msg LRESULT OnCanvasColorPicked(WPARAM secondary, LPARAM color);
    afx_msg void OnPaintCommand(UINT id);
    afx_msg void OnDrawItem(int id, LPDRAWITEMSTRUCT item);
    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* bar);
    afx_msg HBRUSH OnCtlColor(CDC* dc, CWnd* window, UINT type);
    afx_msg void OnInitMenuPopup(CMenu* menu, UINT index, BOOL systemMenu);
    afx_msg void OnMcpToggle();
    afx_msg void OnMcpLog();
    afx_msg void OnMcpGuide();
    afx_msg LRESULT OnMcpCommand(WPARAM id, LPARAM);

    DECLARE_MESSAGE_MAP()

private:
    bool CreateInterface();
    void LayoutInterface();
    void UpdateInterface();
    void UpdateFont();
    void UpdateMoreLabel();
    bool IsRibbonButtonShown(UINT command) const;
    void ShowMore();
    void ShowImageDirections(UINT tool);
    void ChooseColor(bool background);
    bool ConfirmDocumentChange();
    void OpenDocument();
    bool SaveDocument(bool saveAs);
    paint::mcp::Reply ApplyMcp(const paint::mcp::Command& command, bool current, bool expired);
    int Scale(int dips) const noexcept;
    bool CanExecute(UINT id) const noexcept;

    paint::CanvasDocument m_document;
    paint::CanvasView m_canvas;
    std::vector<std::unique_ptr<CButton>> m_toolbar;
    CToolTipCtrl m_toolTips;
    CStatic m_groupLabels[5];
    int m_ribbonSeparators[5]{};
    int m_ribbonBottom = 0;
    CStatic m_status;
    CStatic m_zoomText;
    CSliderCtrl m_zoomSlider;
    CButton m_zoomOut;
    CButton m_zoomIn;
    CButton m_mcpToggle;
    CButton m_mcpLogButton;
    CButton m_mcpGuideButton;
    paint::mcp::PipeHost m_mcpHost;
    paint::mcp::LogDialog m_mcpLog;
    CFont m_font;
    CFont m_captionFont;
    CFont m_groupFont;
    CBrush m_backgroundBrush;
    HICON m_hIcon = nullptr;
    COLORREF m_foreground = RGB(26, 23, 31);
    COLORREF m_background = RGB(255, 255, 255);
    bool m_backgroundActive = false;
    bool m_ready = false;
    bool m_mcpEnabled = false;
    UINT m_dpi = USER_DEFAULT_SCREEN_DPI;
    int m_width = 4;
};
