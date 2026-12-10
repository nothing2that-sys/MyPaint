#pragma once

#include "McpPipe.h"

#include <array>
#include <deque>

namespace paint
{
namespace mcp
{
class LogDialog : public CDialog
{
public:
    void Show(CWnd* parent, bool activate);
    void Add(const Command& command, Status status);

protected:
    BOOL OnInitDialog() override;
    void OnCancel() override;
    void OnOK() override;
    afx_msg void OnClose();
    afx_msg void OnSize(UINT type, int width, int height);
    DECLARE_MESSAGE_MAP()

private:
    using Row = std::array<CString, 5>;
    void Insert(const Row& row);
    void ResizeList();

    CListCtrl m_list;
    std::deque<Row> m_rows;
};
}
}
