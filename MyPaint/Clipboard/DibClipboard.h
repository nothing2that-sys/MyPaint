#pragma once

#include "../Canvas/Dib32.h"

#include <cstddef>
#include <vector>

namespace paint
{
struct ClipboardImage
{
    CSize size{0, 0};
    std::vector<Pixel> pixels;
};

bool EncodeClipboardDib(const ClipboardImage& image, std::vector<BYTE>& output);
bool DecodeClipboardDib(const BYTE* data, std::size_t size, ClipboardImage& output);
bool CopyImageToClipboard(HWND owner, const ClipboardImage& image);
bool PasteImageFromClipboard(HWND owner, ClipboardImage& output);
bool CopyUnicodeTextToClipboard(HWND owner, const CString& text) noexcept;
}
