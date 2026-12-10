#pragma once

namespace paint
{
namespace mcp
{
class GuideDialog : public CDialog
{
public:
    explicit GuideDialog(CWnd* parent);

protected:
    BOOL OnInitDialog() override;
    afx_msg void OnCopy();
    afx_msg void ShowPrompt();
    DECLARE_MESSAGE_MAP()

private:
    const CString& SelectedPrompt() const;
    CString m_quickPrompt;
    CString m_skillPrompt;
};
}
}
