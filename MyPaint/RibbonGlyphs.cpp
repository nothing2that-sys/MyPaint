#include "pch.h"
#include "RibbonGlyphs.h"
#include "Resource.h"

#include <gdiplus.h>
#include <initializer_list>

namespace
{
using namespace Gdiplus;

Color Ink(COLORREF color)
{
    return Color(255, GetRValue(color), GetGValue(color), GetBValue(color));
}
}

namespace paint
{
void DrawRibbonButton(HDC dc, const CRect& bounds, int radius, COLORREF fill, COLORREF border)
{
    const auto x = static_cast<REAL>(bounds.left) + .5f;
    const auto y = static_cast<REAL>(bounds.top) + .5f;
    const auto right = static_cast<REAL>(bounds.right) - .5f;
    const auto bottom = static_cast<REAL>(bounds.bottom) - .5f;
    const auto diameter = static_cast<REAL>(radius * 2);
    if (right - x <= diameter || bottom - y <= diameter)
        return;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    GraphicsPath shape;
    shape.AddArc(x, y, diameter, diameter, 180.0f, 90.0f);
    shape.AddArc(right - diameter, y, diameter, diameter, 270.0f, 90.0f);
    shape.AddArc(right - diameter, bottom - diameter, diameter, diameter, 0.0f, 90.0f);
    shape.AddArc(x, bottom - diameter, diameter, diameter, 90.0f, 90.0f);
    shape.CloseFigure();
    SolidBrush surface(Ink(fill));
    Pen outline(Ink(border), 1.0f);
    g.FillPath(&surface, &shape);
    g.DrawPath(&outline, &shape);
}

void DrawRibbonGlyph(HDC dc, UINT command, const CRect& bounds, COLORREF color)
{
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    const Matrix mapping(bounds.Width() / 24.0f, 0.0f, 0.0f, bounds.Height() / 24.0f,
        static_cast<REAL>(bounds.left), static_cast<REAL>(bounds.top));
    g.SetTransform(&mapping);
    Pen pen(Ink(color), 1.65f);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
    const auto line = [&g, &pen](std::initializer_list<PointF> points) {
        g.DrawLines(&pen, points.begin(), static_cast<INT>(points.size()));
    };
    const auto outline = [&g, &pen](std::initializer_list<PointF> points) {
        g.DrawPolygon(&pen, points.begin(), static_cast<INT>(points.size()));
    };

    switch (command)
    {
    case ID_PAINT_UNDO:
    case ID_PAINT_REDO:
    {
        const bool redo = command == ID_PAINT_REDO;
        const auto x = [redo](REAL value) { return redo ? 24.0f - value : value; };
        line({{x(9), 4}, {x(4), 9}, {x(9), 14}});
        g.DrawBezier(&pen, x(4), 9.0f, x(17), 8.0f, x(20), 9.0f, x(20), 17.0f);
        break;
    }
    case ID_TOOL_SELECT:
    {
        Pen dashed(Ink(color), 1.65f);
        dashed.SetDashStyle(DashStyleDash);
        g.DrawRectangle(&dashed, 4.0f, 4.0f, 16.0f, 16.0f);
        break;
    }
    case ID_TOOL_PENCIL:
        outline({{3, 21}, {4.5f, 15.5f}, {16, 4}, {20, 8}, {8.5f, 19.5f}});
        line({{4.5f, 15.5f}, {8.5f, 19.5f}});
        line({{13.5f, 6.5f}, {17.5f, 10.5f}});
        break;
    case ID_TOOL_BRUSH:
    {
        outline({{9, 13}, {17.5f, 3.5f}, {20.5f, 3}, {20, 6.5f}, {11, 15}});
        GraphicsPath tip;
        tip.AddBezier(11.0f, 15.0f, 14.0f, 20.0f, 7.0f, 22.0f, 3.0f, 20.5f);
        tip.AddBezier(3.0f, 20.5f, 7.0f, 19.0f, 4.5f, 14.0f, 9.0f, 13.0f);
        tip.CloseFigure();
        g.DrawPath(&pen, &tip);
        break;
    }
    case ID_TOOL_ERASER:
        outline({{3, 14}, {13, 4}, {21, 12}, {13, 20}, {9, 20}});
        line({{7, 10}, {16, 18}});
        line({{13, 20}, {21, 20}});
        break;
    case ID_TOOL_FILL:
    {
        outline({{3, 11}, {10, 4}, {17, 11}, {10, 18}});
        line({{3.5f, 11}, {16.5f, 11}});
        line({{8, 2.5f}, {13, 7.5f}});
        GraphicsPath drop;
        drop.AddBezier(19.5f, 13.5f, 20.5f, 15.5f, 22.0f, 16.5f, 22.0f, 18.0f);
        drop.AddBezier(22.0f, 18.0f, 22.0f, 21.0f, 17.0f, 21.0f, 17.0f, 18.0f);
        drop.AddBezier(17.0f, 18.0f, 17.0f, 16.5f, 18.5f, 15.5f, 19.5f, 13.5f);
        g.DrawPath(&pen, &drop);
        break;
    }
    case ID_TOOL_PICK:
        outline({{4, 17}, {12.5f, 8.5f}, {15.5f, 11.5f}, {7, 20}, {4, 20}});
        line({{10.5f, 6.5f}, {17.5f, 13.5f}});
        line({{12.5f, 8.5f}, {17, 4}, {20, 4}, {20, 7}, {15.5f, 11.5f}});
        break;
    case ID_TOOL_TEXT:
        line({{5, 20}, {12, 4}, {19, 20}});
        line({{7.5f, 14}, {16.5f, 14}});
        break;
    case ID_TOOL_LINE:
        line({{4, 20}, {20, 4}});
        break;
    case ID_TOOL_RECTANGLE:
        g.DrawRectangle(&pen, 3.5f, 5.5f, 17.0f, 13.0f);
        break;
    case ID_TOOL_ELLIPSE:
        g.DrawEllipse(&pen, 3.5f, 5.5f, 17.0f, 13.0f);
        break;
    case ID_TOOL_ROTATE:
        g.DrawArc(&pen, 4.0f, 4.0f, 16.0f, 16.0f, 44.0f, 318.0f);
        line({{20, 7}, {20, 12.5f}, {14.5f, 12.5f}});
        break;
    case ID_TOOL_FLIP:
        outline({{3, 5}, {9, 16}, {3, 16}});
        outline({{21, 5}, {15, 16}, {21, 16}});
        line({{12, 3.5f}, {12, 6.5f}});
        line({{12, 10.5f}, {12, 13.5f}});
        line({{12, 17.5f}, {12, 20.5f}});
        break;
    case ID_TOOL_RESIZE:
        line({{4, 9}, {4, 4}, {9, 4}});
        line({{15, 4}, {20, 4}, {20, 9}});
        line({{20, 15}, {20, 20}, {15, 20}});
        line({{9, 20}, {4, 20}, {4, 15}});
        line({{8, 16}, {16, 8}});
        line({{12.5f, 8}, {16, 8}, {16, 11.5f}});
        break;
    case ID_IMAGE_CROP:
        line({{7, 3}, {7, 17}, {21, 17}});
        line({{3, 7}, {17, 7}, {17, 21}});
        break;
    case ID_MCP_LOG:
        g.DrawRectangle(&pen, 5.0f, 3.5f, 14.0f, 17.0f);
        line({{8, 8}, {16, 8}});
        line({{8, 12}, {16, 12}});
        line({{8, 16}, {14, 16}});
        break;
    case ID_TOOL_MORE:
    case ID_TOOL_WIDTH:
        line({{6, 10}, {12, 16}, {18, 10}});
        break;
    default:
        break;
    }
}

void DrawRibbonSwitch(HDC dc, const CRect& bounds, bool enabled, COLORREF trackColor)
{
    const auto height = static_cast<REAL>(bounds.Height());
    const auto x = static_cast<REAL>(bounds.left);
    const auto y = static_cast<REAL>(bounds.top);
    const auto right = static_cast<REAL>(bounds.right);
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    SolidBrush track(Ink(trackColor));
    GraphicsPath shape;
    shape.AddArc(x, y, height, height, 90.0f, 180.0f);
    shape.AddArc(right - height, y, height, height, 270.0f, 180.0f);
    shape.CloseFigure();
    g.FillPath(&track, &shape);
    SolidBrush thumb(Color(255, 255, 255, 255));
    const auto inset = height * 0.15f;
    const auto size = height - 2.0f * inset;
    g.FillEllipse(&thumb, (enabled ? right - height : x) + inset, y + inset, size, size);
}
}
