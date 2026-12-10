#pragma once

namespace paint
{
void DrawRibbonButton(HDC dc, const CRect& bounds, int radius, COLORREF fill, COLORREF border);
void DrawRibbonGlyph(HDC dc, UINT command, const CRect& bounds, COLORREF color);
void DrawRibbonSwitch(HDC dc, const CRect& bounds, bool enabled, COLORREF trackColor);
}
