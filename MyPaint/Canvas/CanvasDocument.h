#pragma once

#include "../Editing/EditHistory.h"

#include <cstdint>
#include <string>
#include <vector>

namespace paint
{
enum class Shape
{
    Rectangle,
    Ellipse
};

enum class ImageTransform
{
    RotateLeft,
    RotateRight,
    Rotate180,
    FlipHorizontal,
    FlipVertical
};

bool DrawShapeOutline(HDC dc, Shape shape, CPoint from, CPoint to, COLORREF color, int width);

class CanvasDocument
{
public:
    static constexpr int MaxDimension = 4096;

    static bool IsValidSize(CSize size) noexcept;
    static Pixel ToPixel(COLORREF color) noexcept;
    static COLORREF ToColorRef(Pixel pixel) noexcept;

    CSize Size() const noexcept { return m_image.Size(); }
    CRect Bounds() const noexcept { return CRect(CPoint(0, 0), Size()); }
    const Pixel* Pixels() const noexcept { return m_image.Pixels(); }
    const std::wstring& Path() const noexcept { return m_path; }
    bool IsDirty() const noexcept { return m_state != m_savedState; }
    void MarkSaved() noexcept { m_savedState = m_state; }
    void MarkSavedAs(std::wstring path) noexcept;
    bool CanUndo() const noexcept { return m_history.CanUndo(); }
    bool CanRedo() const noexcept { return m_history.CanRedo(); }
    std::size_t HistoryBytes() const noexcept { return m_history.Bytes(); }

    bool BeginNew(CSize size, COLORREF background);
    bool OpenImage(Dib32& decoded, std::wstring path) noexcept;
    bool Clear(COLORREF background);
    COLORREF ColorAt(CPoint point) const noexcept;
    bool CopyPixels(const CRect& area, std::vector<Pixel>& output) const;
    bool CommitPixels(const CRect& area, const std::vector<Pixel>& pixels);
    bool CommitStroke(const std::vector<CPoint>& points, COLORREF color, int width);
    bool CommitShape(Shape shape, CPoint from, CPoint to, COLORREF color, int width);
    bool Fill(CPoint point, COLORREF color);
    bool CommitText(CPoint anchor, const CString& text, const LOGFONT& font, COLORREF color);
    bool CommitSelection(const CRect& source, const CRect& destination,
        const std::vector<Pixel>& pixels, COLORREF background);
    bool ClearRegion(const CRect& selection, COLORREF background);
    bool Crop(const CRect& selection);
    bool Transform(ImageTransform transform);
    bool Resize(CSize size);
    bool Undo() noexcept;
    bool Redo() noexcept;

private:
    bool CommitImage(Dib32& replacement);
    void Apply(EditRecord& record, bool forward) noexcept;

    Dib32 m_image;
    EditHistory m_history;
    std::wstring m_path;
    std::uint64_t m_nextState = 1;
    std::uint64_t m_state = 0;
    std::uint64_t m_savedState = 0;
};
}
