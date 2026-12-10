#pragma once

#include "Canvas/Dib32.h"

#include <string>

namespace paint
{
enum class ImageFileFormat { Png, Bmp, Jpeg };

class ImageCodecSession
{
public:
    ImageCodecSession() noexcept;
    ~ImageCodecSession();
    ImageCodecSession(const ImageCodecSession&) = delete;
    ImageCodecSession& operator=(const ImageCodecSession&) = delete;
    bool IsReady() const noexcept { return m_token != 0; }

private:
    ULONG_PTR m_token = 0;
};

bool ImageFormatFromPath(const std::wstring& path, ImageFileFormat& format) noexcept;
std::wstring WithImageExtension(std::wstring path, ImageFileFormat format);
bool ReadImageFile(const std::wstring& path, COLORREF background, Dib32& output);
bool WriteImageFile(const std::wstring& path, ImageFileFormat format,
    CSize size, const Pixel* pixels, bool replaceExisting);
}
