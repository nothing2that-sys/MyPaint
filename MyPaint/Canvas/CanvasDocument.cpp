#include "pch.h"
#include "CanvasDocument.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <new>
#include <utility>

namespace paint
{
namespace
{
constexpr LONG TileSize = 64;
constexpr Pixel ColorMask = 0x00ffffffu;

std::size_t PixelCount(const CRect& area) noexcept
{
    return static_cast<std::size_t>(area.Width()) * area.Height();
}

void Stamp(Pixel* pixels, const CRect& area, CPoint point, int width, Pixel color) noexcept
{
    const int first = -(width / 2);
    const int last = first + width - 1;
    for (int y = first; y <= last; ++y)
    {
        const int py = point.y + y;
        if (py < area.top || py >= area.bottom)
            continue;
        for (int x = first; x <= last; ++x)
        {
            const int px = point.x + x;
            if (px < area.left || px >= area.right)
                continue;
            const int dx = 2 * x + (width % 2 == 0 ? 1 : 0);
            const int dy = 2 * y + (width % 2 == 0 ? 1 : 0);
            if (dx * dx + dy * dy <= width * width)
                pixels[static_cast<std::size_t>(py - area.top) * area.Width() + px - area.left] = color;
        }
    }
}

void RasterLine(Pixel* pixels, const CRect& area, CPoint a, CPoint b, int width, Pixel color) noexcept
{
    const int dx = std::abs(b.x - a.x);
    const int dy = -std::abs(b.y - a.y);
    const int sx = a.x < b.x ? 1 : -1;
    const int sy = a.y < b.y ? 1 : -1;
    int error = dx + dy;
    for (;;)
    {
        Stamp(pixels, area, a, width, color);
        if (a == b)
            break;
        const int twice = 2 * error;
        if (twice >= dy) { error += dy; a.x += sx; }
        if (twice <= dx) { error += dx; a.y += sy; }
    }
}

CRect ShapeBounds(CPoint from, CPoint to) noexcept
{
    return CRect((std::min)(from.x, to.x), (std::min)(from.y, to.y),
        (std::max)(from.x, to.x) + 1, (std::max)(from.y, to.y) + 1);
}

struct AxisSample
{
    LONG first;
    LONG second;
    float amount;
};

AxisSample SampleAxis(LONG position, LONG sourceLength, LONG outputLength) noexcept
{
    const float center = (static_cast<float>(position) + 0.5f) * sourceLength / outputLength - 0.5f;
    const float sample = (std::min)((std::max)(0.0f, center), static_cast<float>(sourceLength - 1));
    const LONG first = static_cast<LONG>(sample);
    return {first, (std::min)(first + 1, sourceLength - 1), sample - first};
}

Pixel Blend(Pixel topLeft, Pixel topRight, Pixel bottomLeft, Pixel bottomRight, float x, float y) noexcept
{
    Pixel result = 0;
    for (int channel = 0; channel < 24; channel += 8)
    {
        const float top = static_cast<float>((topLeft >> channel) & 255) * (1.0f - x)
            + static_cast<float>((topRight >> channel) & 255) * x;
        const float bottom = static_cast<float>((bottomLeft >> channel) & 255) * (1.0f - x)
            + static_cast<float>((bottomRight >> channel) & 255) * x;
        result |= static_cast<Pixel>(top * (1.0f - y) + bottom * y + 0.5f) << channel;
    }
    return result;
}

template <class Draw>
bool CommitGdiPatch(CanvasDocument& document, const CRect& area, Draw draw)
{
    if (area.IsRectEmpty())
        return true;

    std::vector<Pixel> pixels;
    Dib32 patch;
    CDC dc;
    if (!document.CopyPixels(area, pixels) || !patch.Allocate(area.Size()) || !dc.CreateCompatibleDC(nullptr))
        return false;

    std::copy(pixels.begin(), pixels.end(), patch.Pixels());
    const HDC target = dc.GetSafeHdc();
    const HGDIOBJ original = ::SelectObject(target, patch.Handle());
    if (original == nullptr || original == HGDI_ERROR)
        return false;

    const bool drawn = draw(target, area.TopLeft());
    ::GdiFlush();
    ::SelectObject(target, original);
    if (!drawn)
        return false;

    std::copy_n(patch.Pixels(), pixels.size(), pixels.data());
    return document.CommitPixels(area, pixels);
}
}

bool DrawShapeOutline(HDC dc, Shape shape, CPoint from, CPoint to, COLORREF color, int width)
{
    CPen pen;
    if (!pen.CreatePen(PS_SOLID, width, color))
        return false;
    const int saved = ::SaveDC(dc);
    if (saved == 0)
        return false;

    const bool selected = ::SelectObject(dc, pen.GetSafeHandle()) != nullptr
        && ::SelectObject(dc, ::GetStockObject(NULL_BRUSH)) != nullptr;
    const CRect bounds = ShapeBounds(from, to);
    const bool drawn = selected && (shape == Shape::Rectangle
        ? ::Rectangle(dc, bounds.left, bounds.top, bounds.right, bounds.bottom)
        : ::Ellipse(dc, bounds.left, bounds.top, bounds.right, bounds.bottom));
    ::RestoreDC(dc, saved);
    return drawn;
}

Dib32::~Dib32()
{
    if (m_bitmap != nullptr)
        ::DeleteObject(m_bitmap);
}

BITMAPINFO Dib32::Info(CSize size) noexcept
{
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = size.cx;
    info.bmiHeader.biHeight = -size.cy;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    return info;
}

bool Dib32::Allocate(CSize size)
{
    if (size.cx <= 0 || size.cy <= 0)
        return false;
    BITMAPINFO info = Info(size);
    void* pixels = nullptr;
    Dib32 next;
    next.m_bitmap = ::CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (next.m_bitmap == nullptr || pixels == nullptr)
        return false;
    next.m_pixels = static_cast<Pixel*>(pixels);
    next.m_size = size;
    Swap(next);
    return true;
}

void Dib32::Swap(Dib32& other) noexcept
{
    std::swap(m_bitmap, other.m_bitmap);
    std::swap(m_pixels, other.m_pixels);
    std::swap(m_size, other.m_size);
}

bool CanvasDocument::IsValidSize(CSize size) noexcept
{
    return size.cx > 0 && size.cy > 0 && size.cx <= MaxDimension && size.cy <= MaxDimension;
}

Pixel CanvasDocument::ToPixel(COLORREF color) noexcept
{
    return static_cast<Pixel>(GetRValue(color)) << 16
        | static_cast<Pixel>(GetGValue(color)) << 8 | GetBValue(color);
}

COLORREF CanvasDocument::ToColorRef(Pixel pixel) noexcept
{
    return RGB((pixel >> 16) & 0xff, (pixel >> 8) & 0xff, pixel & 0xff);
}

bool CanvasDocument::BeginNew(CSize size, COLORREF background)
{
    if (!IsValidSize(size))
        return false;
    Dib32 next;
    if (!next.Allocate(size))
        return false;
    std::fill_n(next.Pixels(), static_cast<std::size_t>(size.cx) * size.cy, ToPixel(background));
    m_image.Swap(next);
    m_history.Clear();
    m_state = m_nextState++;
    m_path.clear();
    MarkSaved();
    return true;
}

bool CanvasDocument::OpenImage(Dib32& decoded, std::wstring path) noexcept
{
    if (decoded.Pixels() == nullptr || !IsValidSize(decoded.Size()) || path.empty())
        return false;
    m_image.Swap(decoded);
    m_history.Clear();
    m_state = m_nextState++;
    MarkSavedAs(std::move(path));
    return true;
}

void CanvasDocument::MarkSavedAs(std::wstring path) noexcept
{
    m_path.swap(path);
    MarkSaved();
}

bool CanvasDocument::Clear(COLORREF background)
{
    const CRect area = Bounds();
    try
    {
        const std::vector<Pixel> pixels(PixelCount(area), ToPixel(background));
        return CommitPixels(area, pixels);
    }
    catch (const std::bad_alloc&) { return false; }
}

COLORREF CanvasDocument::ColorAt(CPoint point) const noexcept
{
    return Bounds().PtInRect(point)
        ? ToColorRef(Pixels()[static_cast<std::size_t>(point.y) * Size().cx + point.x])
        : CLR_INVALID;
}

bool CanvasDocument::CopyPixels(const CRect& area, std::vector<Pixel>& output) const
{
    const CSize size = Size();
    if (area.IsRectEmpty() || area.left < 0 || area.top < 0 || area.right > size.cx || area.bottom > size.cy)
        return false;
    try
    {
        output.resize(PixelCount(area));
        for (int y = 0; y < area.Height(); ++y)
        {
            const Pixel* row = Pixels() + static_cast<std::size_t>(area.top + y) * size.cx + area.left;
            std::copy_n(row, area.Width(), output.data() + static_cast<std::size_t>(y) * area.Width());
        }
        return true;
    }
    catch (const std::bad_alloc&) { return false; }
}

bool CanvasDocument::CommitPixels(const CRect& area, const std::vector<Pixel>& pixels)
{
    const CSize size = Size();
    if (area.IsRectEmpty() || area.left < 0 || area.top < 0 || area.right > size.cx || area.bottom > size.cy
        || pixels.size() != PixelCount(area))
        return false;

    try
    {
        EditRecord record;
        record.beforeState = m_state;
        record.afterState = m_nextState;
        // Tiling keeps empty blocks out of history for changes such as long diagonals.
        for (LONG y = area.top; y < area.bottom; y += TileSize)
        {
            for (LONG x = area.left; x < area.right; x += TileSize)
            {
                const CRect tile(x, y, (std::min)(x + TileSize, area.right), (std::min)(y + TileSize, area.bottom));
                CRect changed(tile.right, tile.bottom, tile.left, tile.top);
                for (LONG py = tile.top; py < tile.bottom; ++py)
                {
                    const auto oldRow = Pixels() + static_cast<std::size_t>(py) * size.cx;
                    const auto newRow = pixels.data() + static_cast<std::size_t>(py - area.top) * area.Width();
                    for (LONG px = tile.left; px < tile.right; ++px)
                    {
                        if (((oldRow[px] ^ newRow[px - area.left]) & ColorMask) == 0)
                            continue;
                        changed.left = (std::min)(changed.left, px);
                        changed.top = (std::min)(changed.top, py);
                        changed.right = (std::max)(changed.right, px + 1);
                        changed.bottom = (std::max)(changed.bottom, py + 1);
                    }
                }
                if (changed.IsRectEmpty())
                    continue;
                PixelPatch patch;
                patch.area = changed;
                if (!CopyPixels(changed, patch.before))
                    return false;
                patch.after.resize(patch.before.size());
                for (int py = 0; py < changed.Height(); ++py)
                {
                    const auto sourceOffset = static_cast<std::size_t>(changed.top + py - area.top) * area.Width()
                        + changed.left - area.left;
                    std::copy_n(pixels.data() + sourceOffset, changed.Width(),
                        patch.after.data() + static_cast<std::size_t>(py) * changed.Width());
                }
                record.bytes += (patch.before.size() + patch.after.size()) * sizeof(Pixel);
                record.patches.push_back(std::move(patch));
            }
        }
        if (record.patches.empty())
            return true;
        m_history.Push(std::move(record));
        Apply(m_history.UndoRecord(), true);
        ++m_nextState;
        return true;
    }
    catch (const std::bad_alloc&) { return false; }
}

bool CanvasDocument::CommitStroke(const std::vector<CPoint>& points, COLORREF color, int width)
{
    if (points.empty() || width < 1 || width > 64)
        return false;
    const CRect bounds = Bounds();
    CRect area(points.front(), CSize(1, 1));
    for (const auto& point : points)
    {
        if (!bounds.PtInRect(point))
            return false;
        area.UnionRect(area, CRect(point, CSize(1, 1)));
    }
    area.InflateRect(width / 2, width / 2);
    area.IntersectRect(area, bounds);
    std::vector<Pixel> pixels;
    if (!CopyPixels(area, pixels))
        return false;
    const Pixel value = ToPixel(color);
    Stamp(pixels.data(), area, points.front(), width, value);
    for (std::size_t i = 1; i < points.size(); ++i)
        RasterLine(pixels.data(), area, points[i - 1], points[i], width, value);
    return CommitPixels(area, pixels);
}

bool CanvasDocument::CommitShape(Shape shape, CPoint from, CPoint to, COLORREF color, int width)
{
    const CRect bounds = Bounds();
    if (!bounds.PtInRect(from) || !bounds.PtInRect(to) || width < 1 || width > 64)
        return false;
    if (from.x == to.x || from.y == to.y)
    {
        try { return CommitStroke({from, to}, color, width); }
        catch (const std::bad_alloc&) { return false; }
    }

    CRect area = ShapeBounds(from, to);
    area.InflateRect(width, width);
    area.IntersectRect(area, bounds);
    return CommitGdiPatch(*this, area, [&](HDC dc, CPoint offset) {
        const CSize relative(-offset.x, -offset.y);
        return DrawShapeOutline(dc, shape, from + relative, to + relative, color, width);
    });
}

bool CanvasDocument::Fill(CPoint point, COLORREF color)
{
    const CRect area = Bounds();
    if (!area.PtInRect(point))
        return false;

    const Pixel target = Pixels()[static_cast<std::size_t>(point.y) * area.Width() + point.x] & ColorMask;
    const Pixel replacement = ToPixel(color);
    if (target == replacement)
        return true;

    struct Span { int y, left, right; };
    try
    {
        std::vector<Pixel> pixels;
        if (!CopyPixels(area, pixels))
            return false;

        std::vector<Span> pending;
        const int width = area.Width();
        const auto fillSpan = [&](int x, int y) {
            Pixel* row = pixels.data() + static_cast<std::size_t>(y) * width;
            int left = x;
            int right = x + 1;
            while (left > 0 && (row[left - 1] & ColorMask) == target)
                --left;
            while (right < width && (row[right] & ColorMask) == target)
                ++right;
            std::fill(row + left, row + right, replacement);
            pending.push_back({y, left, right});
            return right;
        };

        fillSpan(point.x, point.y);
        while (!pending.empty())
        {
            const Span span = pending.back();
            pending.pop_back();
            for (int row : {span.y - 1, span.y + 1})
            {
                if (row < 0 || row >= area.Height())
                    continue;
                const Pixel* neighbors = pixels.data() + static_cast<std::size_t>(row) * width;
                for (int x = span.left; x < span.right;)
                    x = (neighbors[x] & ColorMask) == target ? fillSpan(x, row) : x + 1;
            }
        }
        return CommitPixels(area, pixels);
    }
    catch (const std::bad_alloc&) { return false; }
}

bool CanvasDocument::CommitText(CPoint anchor, const CString& text, const LOGFONT& font, COLORREF color)
{
    if (text.IsEmpty())
        return true;
    const CRect bounds = Bounds();
    if (!bounds.PtInRect(anchor))
        return false;

    CFont glyphs;
    CDC measure;
    if (!glyphs.CreateFontIndirect(&font) || !measure.CreateCompatibleDC(nullptr))
        return false;
    const HDC measuring = measure.GetSafeHdc();
    const HGDIOBJ previousFont = ::SelectObject(measuring, glyphs.GetSafeHandle());
    if (previousFont == nullptr || previousFont == HGDI_ERROR)
        return false;
    SIZE size{};
    TEXTMETRIC metrics{};
    const bool measured = ::GetTextExtentPoint32W(measuring, text.GetString(), text.GetLength(), &size)
        && ::GetTextMetricsW(measuring, &metrics);
    ::SelectObject(measuring, previousFont);
    if (!measured)
        return false;

    const LONG overhang = (std::max)(metrics.tmOverhang, metrics.tmMaxCharWidth / 2);
    CRect area(anchor.x - overhang, anchor.y,
        anchor.x + size.cx + overhang, anchor.y + (std::max)(size.cy, metrics.tmHeight));
    area.IntersectRect(area, bounds);
    return CommitGdiPatch(*this, area, [&](HDC dc, CPoint offset) {
        const int saved = ::SaveDC(dc);
        if (saved == 0)
            return false;
        const bool selected = ::SelectObject(dc, glyphs.GetSafeHandle()) != nullptr;
        ::SetBkMode(dc, TRANSPARENT);
        ::SetTextColor(dc, color);
        const bool drawn = selected && ::TextOutW(dc, anchor.x - offset.x, anchor.y - offset.y,
            text.GetString(), text.GetLength());
        ::RestoreDC(dc, saved);
        return drawn;
    });
}

bool CanvasDocument::CommitSelection(const CRect& source, const CRect& destination,
    const std::vector<Pixel>& pixels, COLORREF background)
{
    const CRect bounds = Bounds();
    if (destination.left >= destination.right || destination.top >= destination.bottom
        || destination.left < -MaxDimension || destination.top < -MaxDimension
        || destination.right > 2 * MaxDimension || destination.bottom > 2 * MaxDimension
        || !IsValidSize(destination.Size()) || pixels.size() != PixelCount(destination))
        return false;

    const bool moving = !source.IsRectEmpty();
    if (moving && (source.left < 0 || source.top < 0 || source.right > bounds.right
        || source.bottom > bounds.bottom || source.Size() != destination.Size()))
        return false;

    CRect visible;
    visible.IntersectRect(bounds, destination);
    CRect area = visible;
    if (moving)
        area.UnionRect(source, visible);
    if (area.IsRectEmpty())
        return true;

    std::vector<Pixel> result;
    if (!CopyPixels(area, result))
        return false;
    if (moving)
    {
        const Pixel color = ToPixel(background);
        for (LONG y = source.top; y < source.bottom; ++y)
            std::fill_n(result.data() + static_cast<std::size_t>(y - area.top) * area.Width()
                + source.left - area.left, source.Width(), color);
    }
    for (LONG y = visible.top; y < visible.bottom; ++y)
    {
        std::copy_n(pixels.data() + static_cast<std::size_t>(y - destination.top) * destination.Width()
            + visible.left - destination.left, visible.Width(), result.data()
            + static_cast<std::size_t>(y - area.top) * area.Width() + visible.left - area.left);
    }
    return CommitPixels(area, result);
}

bool CanvasDocument::ClearRegion(const CRect& selection, COLORREF background)
{
    CRect area;
    if (!area.IntersectRect(Bounds(), selection))
        return false;
    try
    {
        const std::vector<Pixel> replacement(PixelCount(area), ToPixel(background));
        return CommitPixels(area, replacement);
    }
    catch (const std::bad_alloc&) { return false; }
}

bool CanvasDocument::Crop(const CRect& selection)
{
    CRect area;
    if (!area.IntersectRect(Bounds(), selection))
        return false;
    if (area == Bounds())
        return true;

    Dib32 replacement;
    if (!replacement.Allocate(area.Size()))
        return false;
    const LONG width = Size().cx;
    for (LONG y = 0; y < area.Height(); ++y)
    {
        std::copy_n(Pixels() + static_cast<std::size_t>(area.top + y) * width + area.left,
            area.Width(), replacement.Pixels() + static_cast<std::size_t>(y) * area.Width());
    }
    return CommitImage(replacement);
}

bool CanvasDocument::Transform(ImageTransform transform)
{
    const CSize original = Size();
    const bool quarterTurn = transform == ImageTransform::RotateLeft || transform == ImageTransform::RotateRight;
    const CSize output = quarterTurn ? CSize(original.cy, original.cx) : original;
    Dib32 replacement;
    if (!replacement.Allocate(output))
        return false;

    for (LONG y = 0; y < original.cy; ++y)
    {
        for (LONG x = 0; x < original.cx; ++x)
        {
            CPoint point(x, y);
            switch (transform)
            {
            case ImageTransform::RotateLeft: point = CPoint(y, original.cx - 1 - x); break;
            case ImageTransform::RotateRight: point = CPoint(original.cy - 1 - y, x); break;
            case ImageTransform::Rotate180: point = CPoint(original.cx - 1 - x, original.cy - 1 - y); break;
            case ImageTransform::FlipHorizontal: point.x = original.cx - 1 - x; break;
            case ImageTransform::FlipVertical: point.y = original.cy - 1 - y; break;
            }
            replacement.Pixels()[static_cast<std::size_t>(point.y) * output.cx + point.x]
                = Pixels()[static_cast<std::size_t>(y) * original.cx + x];
        }
    }
    return CommitImage(replacement);
}

bool CanvasDocument::Resize(CSize size)
{
    if (!IsValidSize(size))
        return false;
    const CSize original = Size();
    if (original == size)
        return true;
    if (!IsValidSize(original))
        return false;

    Dib32 replacement;
    if (!replacement.Allocate(size))
        return false;

    std::array<AxisSample, MaxDimension> xSamples;
    for (LONG x = 0; x < size.cx; ++x)
        xSamples[x] = SampleAxis(x, original.cx, size.cx);
    for (LONG y = 0; y < size.cy; ++y)
    {
        const AxisSample sy = SampleAxis(y, original.cy, size.cy);
        const Pixel* top = Pixels() + static_cast<std::size_t>(sy.first) * original.cx;
        const Pixel* bottom = Pixels() + static_cast<std::size_t>(sy.second) * original.cx;
        Pixel* row = replacement.Pixels() + static_cast<std::size_t>(y) * size.cx;
        for (LONG x = 0; x < size.cx; ++x)
        {
            const AxisSample sx = xSamples[x];
            row[x] = Blend(top[sx.first], top[sx.second], bottom[sx.first], bottom[sx.second], sx.amount, sy.amount);
        }
    }
    return CommitImage(replacement);
}

bool CanvasDocument::CommitImage(Dib32& replacement)
{
    const CSize current = Size();
    const CSize next = replacement.Size();
    const std::size_t currentCount = static_cast<std::size_t>(current.cx) * current.cy;
    const std::size_t nextCount = static_cast<std::size_t>(next.cx) * next.cy;
    if (current == next && std::equal(Pixels(), Pixels() + currentCount, replacement.Pixels(),
        [](Pixel a, Pixel b) { return ((a ^ b) & ColorMask) == 0; }))
        return true;

    try
    {
        EditRecord record;
        record.beforeState = m_state;
        record.afterState = m_nextState;
        // Charge both states against the limit even though one of them is the active DIB.
        record.bytes = (currentCount + nextCount) * sizeof(Pixel);
        record.alternateImage = std::make_unique<Dib32>();
        record.alternateImage->Swap(replacement);
        m_history.Push(std::move(record));
        Apply(m_history.UndoRecord(), true);
        ++m_nextState;
        return true;
    }
    catch (const std::bad_alloc&) { return false; }
}

void CanvasDocument::Apply(EditRecord& record, bool forward) noexcept
{
    if (record.alternateImage)
        m_image.Swap(*record.alternateImage);
    const CSize size = Size();
    for (const auto& patch : record.patches)
    {
        const auto& source = forward ? patch.after : patch.before;
        for (int y = 0; y < patch.area.Height(); ++y)
        {
            Pixel* row = m_image.Pixels() + static_cast<std::size_t>(patch.area.top + y) * size.cx + patch.area.left;
            std::copy_n(source.data() + static_cast<std::size_t>(y) * patch.area.Width(), patch.area.Width(), row);
        }
    }
    m_state = forward ? record.afterState : record.beforeState;
}

bool CanvasDocument::Undo() noexcept
{
    if (!CanUndo())
        return false;
    Apply(m_history.UndoRecord(), false);
    m_history.MoveToRedo();
    return true;
}

bool CanvasDocument::Redo() noexcept
{
    if (!CanRedo())
        return false;
    Apply(m_history.RedoRecord(), true);
    m_history.MoveToUndo();
    return true;
}
}
