#pragma once

#include <cstdint>

namespace paint
{
using Pixel = std::uint32_t;

class Dib32
{
public:
    Dib32() = default;
    ~Dib32();
    Dib32(const Dib32&) = delete;
    Dib32& operator=(const Dib32&) = delete;

    bool Allocate(CSize size);
    void Swap(Dib32& other) noexcept;
    const Pixel* Pixels() const noexcept { return m_pixels; }
    Pixel* Pixels() noexcept { return m_pixels; }
    HBITMAP Handle() const noexcept { return m_bitmap; }
    CSize Size() const noexcept { return m_size; }
    static BITMAPINFO Info(CSize size) noexcept;

private:
    CSize m_size{0, 0};
    HBITMAP m_bitmap = nullptr;
    Pixel* m_pixels = nullptr;
};
}
