#include "pch.h"
#include "DibClipboard.h"
#include "../Canvas/CanvasDocument.h"

#include <cstring>
#include <new>
#include <utility>

namespace paint
{
namespace
{
class ClipboardAccess
{
public:
    explicit ClipboardAccess(HWND owner) noexcept : m_open(::OpenClipboard(owner) != FALSE) {}
    ~ClipboardAccess() { if (m_open) ::CloseClipboard(); }
    explicit operator bool() const noexcept { return m_open; }

private:
    bool m_open;
};

class ClipboardLock
{
public:
    explicit ClipboardLock(HGLOBAL handle) noexcept : m_handle(handle), m_data(::GlobalLock(handle)) {}
    ~ClipboardLock() { if (m_data != nullptr) ::GlobalUnlock(m_handle); }
    void* Data() const noexcept { return m_data; }

private:
    HGLOBAL m_handle;
    void* m_data;
};

bool CopyToClipboard(HWND owner, UINT format, const void* source, std::size_t bytes) noexcept
{
    const HGLOBAL handle = ::GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (handle == nullptr)
        return false;
    bool copied = false;
    {
        const ClipboardLock memory(handle);
        if (memory.Data() != nullptr)
        {
            std::memcpy(memory.Data(), source, bytes);
            copied = true;
        }
    }
    if (copied)
    {
        const ClipboardAccess clipboard(owner);
        if (clipboard && ::EmptyClipboard() && ::SetClipboardData(format, handle) != nullptr)
            return true; // Windows now owns the block.
    }
    ::GlobalFree(handle);
    return false;
}

struct Channel
{
    DWORD mask = 0;
    unsigned shift = 0;
    DWORD maximum = 0;
};

bool ReadChannel(DWORD mask, WORD bits, Channel& channel) noexcept
{
    const DWORD capacity = bits == 32 ? 0xffffffffu : (1u << bits) - 1u;
    if (mask == 0 || (mask & ~capacity) != 0)
        return false;
    channel.mask = mask;
    while ((mask & 1u) == 0)
    {
        mask >>= 1;
        ++channel.shift;
    }
    channel.maximum = mask;
    return (mask & (mask + 1u)) == 0;
}

Pixel ReadChannelValue(Pixel sample, const Channel& channel) noexcept
{
    const Pixel value = (sample & channel.mask) >> channel.shift;
    return static_cast<Pixel>((static_cast<std::uint64_t>(value) * 255 + channel.maximum / 2) / channel.maximum);
}
}

bool EncodeClipboardDib(const ClipboardImage& image, std::vector<BYTE>& output)
{
    if (!CanvasDocument::IsValidSize(image.size))
        return false;
    const std::size_t count = static_cast<std::size_t>(image.size.cx) * image.size.cy;
    if (image.pixels.size() != count)
        return false;

    BITMAPINFOHEADER header = Dib32::Info(image.size).bmiHeader;
    header.biHeight = image.size.cy;
    header.biSizeImage = static_cast<DWORD>(count * sizeof(Pixel));
    try
    {
        std::vector<BYTE> packed(sizeof(header) + header.biSizeImage);
        std::memcpy(packed.data(), &header, sizeof(header));
        BYTE* destination = packed.data() + sizeof(header);
        const auto rowBytes = static_cast<std::size_t>(image.size.cx) * sizeof(Pixel);
        for (LONG row = 0; row < image.size.cy; ++row)
        {
            const Pixel* source = image.pixels.data() + static_cast<std::size_t>(image.size.cy - 1 - row) * image.size.cx;
            for (LONG x = 0; x < image.size.cx; ++x)
            {
                const Pixel rgb = source[x] & 0x00ffffffu;
                std::memcpy(destination + static_cast<std::size_t>(x) * sizeof(rgb), &rgb, sizeof(rgb));
            }
            destination += rowBytes;
        }
        output.swap(packed);
        return true;
    }
    catch (const std::bad_alloc&) { return false; }
}

bool DecodeClipboardDib(const BYTE* data, std::size_t size, ClipboardImage& output)
{
    BITMAPINFOHEADER header{};
    if (data == nullptr || size < sizeof(header))
        return false;
    std::memcpy(&header, data, sizeof(header));
    if (header.biSize < sizeof(header) || header.biSize > size || header.biPlanes != 1
        || header.biHeight < -CanvasDocument::MaxDimension || header.biHeight > CanvasDocument::MaxDimension)
        return false;

    const CSize dimensions(header.biWidth, header.biHeight < 0 ? -header.biHeight : header.biHeight);
    if (!CanvasDocument::IsValidSize(dimensions))
        return false;
    const WORD bits = header.biBitCount;
    const bool indexed = bits == 1 || bits == 4 || bits == 8;
    const bool bitfields = header.biCompression == BI_BITFIELDS;
    if ((!bitfields && header.biCompression != BI_RGB)
        || (bitfields && bits != 16 && bits != 32)
        || (!indexed && bits != 16 && bits != 24 && bits != 32))
        return false;

    std::size_t offset = header.biSize;
    Channel red, green, blue;
    if (bitfields || bits == 16)
    {
        DWORD masks[3]{0x7c00, 0x03e0, 0x001f};
        if (bitfields)
        {
            const std::size_t start = sizeof(BITMAPINFOHEADER);
            if (size - start < sizeof(masks))
                return false;
            std::memcpy(masks, data + start, sizeof(masks));
            if (offset == start)
                offset += sizeof(masks);
            else if (offset < start + sizeof(masks))
                return false;
        }
        if ((masks[0] & masks[1]) != 0 || (masks[0] & masks[2]) != 0 || (masks[1] & masks[2]) != 0
            || !ReadChannel(masks[0], bits, red) || !ReadChannel(masks[1], bits, green)
            || !ReadChannel(masks[2], bits, blue))
            return false;
    }

    const DWORD defaultColors = indexed ? 1u << bits : 0;
    const DWORD colorCount = header.biClrUsed == 0 ? defaultColors : header.biClrUsed;
    if ((indexed && colorCount > defaultColors) || colorCount > (size - offset) / sizeof(RGBQUAD))
        return false;
    const BYTE* palette = data + offset;
    offset += static_cast<std::size_t>(colorCount) * sizeof(RGBQUAD);
    const auto stride = ((static_cast<std::size_t>(dimensions.cx) * bits + 31) / 32) * 4;
    if (static_cast<std::size_t>(dimensions.cy) > (size - offset) / stride)
        return false;

    try
    {
        ClipboardImage result;
        result.size = dimensions;
        result.pixels.resize(static_cast<std::size_t>(dimensions.cx) * dimensions.cy);
        for (LONG y = 0; y < dimensions.cy; ++y)
        {
            const LONG dibY = header.biHeight < 0 ? y : dimensions.cy - 1 - y;
            const BYTE* row = data + offset + static_cast<std::size_t>(dibY) * stride;
            Pixel* destination = result.pixels.data() + static_cast<std::size_t>(y) * dimensions.cx;
            for (LONG x = 0; x < dimensions.cx; ++x)
            {
                if (indexed)
                {
                    const auto bitIndex = static_cast<std::size_t>(x) * bits;
                    const auto index = (row[bitIndex / 8] >> (8 - bits - bitIndex % 8)) & (defaultColors - 1);
                    if (index >= colorCount)
                        return false;
                    std::memcpy(destination + x, palette + index * sizeof(RGBQUAD), sizeof(Pixel));
                    destination[x] &= 0x00ffffffu;
                }
                else if (bitfields || bits == 16)
                {
                    Pixel sample = 0;
                    std::memcpy(&sample, row + static_cast<std::size_t>(x) * (bits / 8), bits / 8);
                    destination[x] = (ReadChannelValue(sample, red) << 16)
                        | (ReadChannelValue(sample, green) << 8) | ReadChannelValue(sample, blue);
                }
                else
                {
                    const BYTE* source = row + static_cast<std::size_t>(x) * (bits / 8);
                    destination[x] = static_cast<Pixel>(source[0]) | (static_cast<Pixel>(source[1]) << 8)
                        | (static_cast<Pixel>(source[2]) << 16);
                }
            }
        }
        output = std::move(result);
        return true;
    }
    catch (const std::bad_alloc&) { return false; }
}

bool CopyImageToClipboard(HWND owner, const ClipboardImage& image)
{
    std::vector<BYTE> data;
    return EncodeClipboardDib(image, data) && CopyToClipboard(owner, CF_DIB, data.data(), data.size());
}

bool CopyUnicodeTextToClipboard(HWND owner, const CString& text) noexcept
{
    const auto bytes = (static_cast<std::size_t>(text.GetLength()) + 1) * sizeof(wchar_t);
    return CopyToClipboard(owner, CF_UNICODETEXT, text.GetString(), bytes);
}

bool PasteImageFromClipboard(HWND owner, ClipboardImage& output)
{
    const ClipboardAccess clipboard(owner);
    if (!clipboard)
        return false;
    for (const UINT format : {CF_DIB, CF_DIBV5})
    {
        const HGLOBAL handle = static_cast<HGLOBAL>(::GetClipboardData(format));
        if (handle == nullptr)
            continue;
        const ClipboardLock memory(handle);
        if (DecodeClipboardDib(static_cast<const BYTE*>(memory.Data()), ::GlobalSize(handle), output))
            return true;
    }
    return false;
}
}
