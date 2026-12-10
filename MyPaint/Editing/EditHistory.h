#pragma once

#include "../Canvas/Dib32.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <memory>
#include <vector>

namespace paint
{
struct PixelPatch
{
    CRect area;
    std::vector<Pixel> before;
    std::vector<Pixel> after;
};

struct EditRecord
{
    std::uint64_t beforeState = 0;
    std::uint64_t afterState = 0;
    std::vector<PixelPatch> patches;
    // A whole-image edit retains the opposite DIB and swaps it during Undo/Redo.
    std::unique_ptr<Dib32> alternateImage;
    std::size_t bytes = 0;
};

class EditHistory
{
public:
    static constexpr std::size_t ByteLimit = 192u * 1024u * 1024u;

    bool CanUndo() const noexcept { return !m_undo.empty(); }
    bool CanRedo() const noexcept { return !m_redo.empty(); }
    std::size_t Bytes() const noexcept { return m_bytes; }
    EditRecord& UndoRecord() { return m_undo.back(); }
    EditRecord& RedoRecord() { return m_redo.back(); }
    void Push(EditRecord&& record);
    void MoveToRedo() noexcept;
    void MoveToUndo() noexcept;
    void Clear() noexcept;

private:
    std::list<EditRecord> m_undo;
    std::list<EditRecord> m_redo;
    std::size_t m_bytes = 0;
};
}
