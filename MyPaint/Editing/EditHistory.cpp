#include "pch.h"
#include "EditHistory.h"

#include <iterator>
#include <utility>

namespace paint
{
void EditHistory::Push(EditRecord&& record)
{
    m_undo.push_back(std::move(record));
    m_bytes += m_undo.back().bytes;
    for (const auto& old : m_redo)
        m_bytes -= old.bytes;
    m_redo.clear();
    while (m_bytes > ByteLimit && m_undo.size() > 1)
    {
        m_bytes -= m_undo.front().bytes;
        m_undo.pop_front();
    }
}

void EditHistory::MoveToRedo() noexcept
{
    m_redo.splice(m_redo.end(), m_undo, std::prev(m_undo.end()));
}

void EditHistory::MoveToUndo() noexcept
{
    m_undo.splice(m_undo.end(), m_redo, std::prev(m_redo.end()));
}

void EditHistory::Clear() noexcept
{
    m_undo.clear();
    m_redo.clear();
    m_bytes = 0;
}
}
