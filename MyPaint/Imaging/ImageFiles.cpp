#include "pch.h"
#include "Imaging/ImageFiles.h"
#include "Canvas/CanvasDocument.h"

#include <gdiplus.h>
#include <cwchar>
#include <new>
#include <vector>

#pragma comment(lib, "gdiplus.lib")

namespace paint
{
namespace
{
struct ImageFormatInfo
{
    const wchar_t* extension;
    const wchar_t* mimeType;
};

constexpr ImageFormatInfo Formats[] = {
    {L".png", L"image/png"}, {L".bmp", L"image/bmp"}, {L".jpg", L"image/jpeg"}
};

std::size_t ExtensionOffset(const std::wstring& path) noexcept
{
    const auto separator = path.find_last_of(L"\\/");
    const auto start = separator == std::wstring::npos ? 0 : separator + 1;
    const auto dot = path.find_last_of(L'.');
    return dot != std::wstring::npos && dot > start ? dot : path.size();
}

bool FindEncoder(ImageFileFormat format, CLSID& encoder)
{
    UINT count = 0;
    UINT bytes = 0;
    if (Gdiplus::GetImageEncodersSize(&count, &bytes) != Gdiplus::Ok || count == 0 || bytes == 0)
        return false;
    std::vector<BYTE> buffer(bytes);
    auto* encoders = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buffer.data());
    if (Gdiplus::GetImageEncoders(count, bytes, encoders) != Gdiplus::Ok)
        return false;
    const auto* mimeType = Formats[static_cast<unsigned>(format)].mimeType;
    for (UINT i = 0; i < count; ++i)
    {
        if (encoders[i].MimeType != nullptr && std::wcscmp(encoders[i].MimeType, mimeType) == 0)
        {
            encoder = encoders[i].Clsid;
            return true;
        }
    }
    return false;
}

class TemporaryImageFile
{
public:
    TemporaryImageFile() = default;
    ~TemporaryImageFile()
    {
        if (m_owned)
            ::DeleteFileW(m_path);
    }
    TemporaryImageFile(const TemporaryImageFile&) = delete;
    TemporaryImageFile& operator=(const TemporaryImageFile&) = delete;

    bool CreateBeside(const std::wstring& target)
    {
        const auto separator = target.find_last_of(L"\\/");
        const std::wstring folder = separator == std::wstring::npos
            ? L"." : target.substr(0, separator + 1);
        m_owned = ::GetTempFileNameW(folder.c_str(), L"MPT", 0, m_path) != 0;
        return m_owned;
    }

    const wchar_t* Path() const noexcept { return m_path; }

    bool Publish(const std::wstring& target, bool replaceExisting)
    {
        const DWORD flags = MOVEFILE_WRITE_THROUGH | (replaceExisting ? MOVEFILE_REPLACE_EXISTING : 0);
        if (!::MoveFileExW(m_path, target.c_str(), flags))
            return false;
        m_owned = false;
        return true;
    }

private:
    wchar_t m_path[MAX_PATH]{};
    bool m_owned = false;
};
}

ImageCodecSession::ImageCodecSession() noexcept
{
    Gdiplus::GdiplusStartupInput configuration;
    configuration.SuppressExternalCodecs = TRUE;
    if (Gdiplus::GdiplusStartup(&m_token, &configuration, nullptr) != Gdiplus::Ok)
        m_token = 0;
}

ImageCodecSession::~ImageCodecSession()
{
    if (m_token != 0)
        Gdiplus::GdiplusShutdown(m_token);
}

bool ImageFormatFromPath(const std::wstring& path, ImageFileFormat& format) noexcept
{
    const wchar_t* extension = path.c_str() + ExtensionOffset(path);
    for (unsigned i = 0; i < _countof(Formats); ++i)
    {
        if (_wcsicmp(extension, Formats[i].extension) == 0)
        {
            format = static_cast<ImageFileFormat>(i);
            return true;
        }
    }
    if (_wcsicmp(extension, L".jpeg") == 0)
    {
        format = ImageFileFormat::Jpeg;
        return true;
    }
    return false;
}

std::wstring WithImageExtension(std::wstring path, ImageFileFormat format)
{
    ImageFileFormat existing{};
    if (!ImageFormatFromPath(path, existing) || existing != format)
        path.replace(ExtensionOffset(path), std::wstring::npos, Formats[static_cast<unsigned>(format)].extension);
    return path;
}

bool ReadImageFile(const std::wstring& path, COLORREF background, Dib32& output)
{
    Gdiplus::Bitmap source(path.c_str(), FALSE);
    GUID type{};
    if (source.GetLastStatus() != Gdiplus::Ok || source.GetRawFormat(&type) != Gdiplus::Ok
        || (!IsEqualGUID(type, Gdiplus::ImageFormatPNG)
            && !IsEqualGUID(type, Gdiplus::ImageFormatBMP)
            && !IsEqualGUID(type, Gdiplus::ImageFormatJPEG)))
        return false;

    const UINT width = source.GetWidth();
    const UINT height = source.GetHeight();
    if (width == 0 || height == 0 || width > CanvasDocument::MaxDimension || height > CanvasDocument::MaxDimension)
        return false;
    const CSize size(width, height);
    Dib32 decoded;
    if (!decoded.Allocate(size))
        return false;

    {
        Gdiplus::Bitmap surface(size.cx, size.cy, size.cx * sizeof(Pixel), PixelFormat32bppRGB,
            reinterpret_cast<BYTE*>(decoded.Pixels()));
        if (surface.GetLastStatus() != Gdiplus::Ok)
            return false;
        Gdiplus::Graphics graphics(&surface);
        if (graphics.GetLastStatus() != Gdiplus::Ok
            || graphics.SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor) != Gdiplus::Ok
            || graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf) != Gdiplus::Ok
            || graphics.Clear(Gdiplus::Color(GetRValue(background), GetGValue(background), GetBValue(background))) != Gdiplus::Ok
            || graphics.DrawImage(&source, Gdiplus::Rect(0, 0, size.cx, size.cy),
                0, 0, size.cx, size.cy, Gdiplus::UnitPixel) != Gdiplus::Ok)
            return false;
    }
    output.Swap(decoded);
    return true;
}

bool WriteImageFile(const std::wstring& path, ImageFileFormat format,
    CSize size, const Pixel* pixels, bool replaceExisting)
{
    if (path.empty() || pixels == nullptr || !CanvasDocument::IsValidSize(size))
        return false;
    try
    {
        CLSID encoder{};
        if (!FindEncoder(format, encoder))
            return false;
        TemporaryImageFile temporary;
        if (!temporary.CreateBeside(path))
            return false;
        {
            // The GDI+ constructor takes a non-const buffer; this bitmap is only used for encoding.
            auto* bytes = reinterpret_cast<BYTE*>(const_cast<Pixel*>(pixels));
            Gdiplus::Bitmap surface(size.cx, size.cy, size.cx * sizeof(Pixel), PixelFormat32bppRGB, bytes);
            if (surface.GetLastStatus() != Gdiplus::Ok)
                return false;

            ULONG quality = 92;
            Gdiplus::EncoderParameters parameters{};
            parameters.Count = 1;
            parameters.Parameter[0].Guid = Gdiplus::EncoderQuality;
            parameters.Parameter[0].Type = Gdiplus::EncoderParameterValueTypeLong;
            parameters.Parameter[0].NumberOfValues = 1;
            parameters.Parameter[0].Value = &quality;
            if (surface.Save(temporary.Path(), &encoder,
                format == ImageFileFormat::Jpeg ? &parameters : nullptr) != Gdiplus::Ok)
                return false;
        }
        return temporary.Publish(path, replaceExisting);
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }
}
}
