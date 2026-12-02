#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>


#include <algorithm>
#include <cmath>
#include <string>

namespace CampusLostFound::UI {

namespace Colors {
    inline const Gdiplus::Color WindowBg(255, 244, 246, 251);       // #F4F6FB
    inline const Gdiplus::Color Surface(255, 255, 255, 255);        // #FFFFFF
    inline const Gdiplus::Color SurfaceAlt(255, 248, 250, 252);     // #F8FAFC
    inline const Gdiplus::Color Border(255, 229, 233, 242);         // #E5E9F2
    inline const Gdiplus::Color BorderStrong(255, 203, 213, 225);   // #CBD5E1
    inline const Gdiplus::Color Shadow(18, 15, 23, 42);             // subtle shadow

    inline const Gdiplus::Color Primary(255, 37, 99, 235);          // #2563EB
    inline const Gdiplus::Color PrimaryHover(255, 29, 78, 216);     // #1D4ED8
    inline const Gdiplus::Color PrimarySoft(255, 239, 246, 255);    // #EFF6FF
    inline const Gdiplus::Color PrimarySoftBorder(255, 191, 219, 254);

    inline const Gdiplus::Color TextPrimary(255, 15, 23, 42);       // #0F172A
    inline const Gdiplus::Color TextSecondary(255, 100, 116, 139);  // #64748B
    inline const Gdiplus::Color TextMuted(255, 148, 163, 184);      // #94A3B8

    // Semantic badge colors
    inline const Gdiplus::Color LostBg(255, 255, 247, 237);         // #FFF7ED
    inline const Gdiplus::Color LostText(255, 194, 65, 12);         // #C2410C
    inline const Gdiplus::Color LostBorder(255, 254, 215, 170);     // #FED7AA

    inline const Gdiplus::Color FoundBg(255, 239, 246, 255);        // #EFF6FF
    inline const Gdiplus::Color FoundText(255, 29, 78, 216);        // #1D4ED8
    inline const Gdiplus::Color FoundBorder(255, 191, 219, 254);    // #BFDBFE

    inline const Gdiplus::Color ActiveBg(255, 236, 253, 245);       // #ECFDF5
    inline const Gdiplus::Color ActiveText(255, 4, 120, 87);        // #047857
    inline const Gdiplus::Color ActiveBorder(255, 167, 243, 208);   // #A7F3D0

    inline const Gdiplus::Color ResolvedBg(255, 241, 245, 249);     // #F1F5F9
    inline const Gdiplus::Color ResolvedText(255, 71, 85, 105);     // #475569
    inline const Gdiplus::Color ResolvedBorder(255, 203, 213, 225); // #CBD5E1

    inline const Gdiplus::Color AmberBg(255, 255, 251, 235);        // #FFFBEB
    inline const Gdiplus::Color AmberText(255, 180, 83, 9);         // #B45309
    inline const Gdiplus::Color AmberBorder(255, 253, 230, 138);    // #FDE68A

    inline const Gdiplus::Color DangerBg(255, 254, 242, 242);       // #FEF2F2
    inline const Gdiplus::Color DangerText(255, 220, 38, 38);       // #DC2626
    inline const Gdiplus::Color DangerBorder(255, 254, 202, 202);   // #FECACA

    inline const Gdiplus::Color PurpleBg(255, 245, 243, 255);       // #F5F3FF
    inline const Gdiplus::Color PurpleText(255, 109, 40, 217);      // #6D28D9
}

inline std::wstring toWide(const std::string& utf8) {
    if (utf8.empty()) return L"";
    const int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
                                           static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) return L"";
    std::wstring wide(static_cast<std::size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()),
                        &wide[0], needed);
    return wide;
}

inline std::string toUtf8(const std::wstring& wide) {
    if (wide.empty()) return "";
    const int needed = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
                                           static_cast<int>(wide.size()),
                                           nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return "";
    std::string utf8(static_cast<std::size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()),
                        &utf8[0], needed, nullptr, nullptr);
    return utf8;
}

inline UINT getWindowDpi(HWND hwnd) {
    HDC hdc = GetDC(hwnd);
    UINT dpi = 96;
    if (hdc) {
        const int px = GetDeviceCaps(hdc, LOGPIXELSX);
        if (px > 0) dpi = static_cast<UINT>(px);
        ReleaseDC(hwnd, hdc);
    }
    return dpi;
}

inline int scalePx(int px, UINT dpi) {
    return MulDiv(px, static_cast<int>(dpi), 96);
}

inline float scaleF(float px, UINT dpi) {
    return px * (static_cast<float>(dpi) / 96.0f);
}

inline void addRoundRectPath(Gdiplus::GraphicsPath& path,
                               const Gdiplus::RectF& rect,
                               float radius) {
    const float d = std::min(radius * 2.0f, std::min(rect.Width, rect.Height));
    if (d <= 0.5f) {
        path.AddRectangle(rect);
        return;
    }
    path.AddArc(rect.X, rect.Y, d, d, 180.0f, 90.0f);
    path.AddArc(rect.X + rect.Width - d, rect.Y, d, d, 270.0f, 90.0f);
    path.AddArc(rect.X + rect.Width - d, rect.Y + rect.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(rect.X, rect.Y + rect.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

inline void fillRoundRect(Gdiplus::Graphics& g,
                          const Gdiplus::RectF& rect,
                          float radius,
                          const Gdiplus::Color& fill) {
    Gdiplus::GraphicsPath path;
    addRoundRectPath(path, rect, radius);
    Gdiplus::SolidBrush brush(fill);
    g.FillPath(&brush, &path);
}

inline void strokeRoundRect(Gdiplus::Graphics& g,
                            const Gdiplus::RectF& rect,
                            float radius,
                            const Gdiplus::Color& stroke,
                            float width = 1.0f) {
    Gdiplus::GraphicsPath path;
    addRoundRectPath(path, rect, radius);
    Gdiplus::Pen pen(stroke, width);
    g.DrawPath(&pen, &path);
}

inline void drawCard(Gdiplus::Graphics& g,
                     const Gdiplus::RectF& rect,
                     float radius,
                     const Gdiplus::Color& fill = Colors::Surface,
                     const Gdiplus::Color& border = Colors::Border) {
    Gdiplus::RectF shadowRect(rect.X, rect.Y + 2.0f, rect.Width, rect.Height);
    fillRoundRect(g, shadowRect, radius, Colors::Shadow);
    fillRoundRect(g, rect, radius, fill);
    strokeRoundRect(g, rect, radius, border, 1.0f);
}

inline void drawPill(Gdiplus::Graphics& g,
                     const Gdiplus::RectF& rect,
                     const std::wstring& text,
                     const Gdiplus::Font& font,
                     const Gdiplus::Color& bg,
                     const Gdiplus::Color& fg,
                     const Gdiplus::Color& border) {
    const float r = rect.Height * 0.5f;
    fillRoundRect(g, rect, r, bg);
    strokeRoundRect(g, rect, r, border, 1.0f);

    Gdiplus::StringFormat sf;
    sf.SetAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    Gdiplus::SolidBrush textBrush(fg);
    g.DrawString(text.c_str(), -1, &font, rect, &sf, &textBrush);
}

inline void drawImageFit(Gdiplus::Graphics& g,
                         Gdiplus::Image* img,
                         const Gdiplus::RectF& box,
                         float radius,
                         const Gdiplus::Color& bg = Colors::SurfaceAlt,
                         const Gdiplus::Color& border = Colors::Border) {
    fillRoundRect(g, box, radius, bg);
    if (img && img->GetLastStatus() == Gdiplus::Ok &&
        img->GetWidth() > 0 && img->GetHeight() > 0) {
        Gdiplus::GraphicsPath clipPath;
        addRoundRectPath(clipPath, box, radius);
        Gdiplus::GraphicsState state = g.Save();
        g.SetClip(&clipPath, Gdiplus::CombineModeIntersect);

        const float iw = static_cast<float>(img->GetWidth());
        const float ih = static_cast<float>(img->GetHeight());
        const float scale = std::min(box.Width / iw, box.Height / ih);
        const float dw = iw * scale;
        const float dh = ih * scale;
        const float dx = box.X + (box.Width - dw) * 0.5f;
        const float dy = box.Y + (box.Height - dh) * 0.5f;
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.DrawImage(img, dx, dy, dw, dh);
        g.Restore(state);
    }
    strokeRoundRect(g, box, radius, border, 1.0f);
}

enum class IconKind {
    Brand,
    Dashboard,
    AllReports,
    Lost,
    Found,
    Matching,
    Claims,
    About,
    Exit,
    Plus,
    Undo,
    Redo,
    Search,
    Check,
    Eye,
    Edit,
    Trash,
    Image
};

inline void drawIcon(Gdiplus::Graphics& g,
                     IconKind kind,
                     float x,
                     float y,
                     float size,
                     const Gdiplus::Color& color) {
    Gdiplus::Pen pen(color, std::max(1.5f, size * 0.11f));
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    Gdiplus::SolidBrush brush(color);

    const float u = size / 16.0f;
    switch (kind) {
        case IconKind::Brand: {
            // Compass/shield mark
            Gdiplus::PointF pts[4] = {
                {x + 8 * u, y + 1.5f * u},
                {x + 14.5f * u, y + 8 * u},
                {x + 8 * u, y + 14.5f * u},
                {x + 1.5f * u, y + 8 * u}
            };
            g.FillPolygon(&brush, pts, 4);
            Gdiplus::SolidBrush inner(Colors::Surface);
            g.FillEllipse(&inner, x + 5.6f * u, y + 5.6f * u, 4.8f * u, 4.8f * u);
            break;
        }
        case IconKind::Dashboard: {
            const float gsz = 5.4f * u;
            g.DrawRectangle(&pen, x + 2 * u, y + 2 * u, gsz, gsz);
            g.DrawRectangle(&pen, x + 8.6f * u, y + 2 * u, gsz, gsz);
            g.DrawRectangle(&pen, x + 2 * u, y + 8.6f * u, gsz, gsz);
            g.DrawRectangle(&pen, x + 8.6f * u, y + 8.6f * u, gsz, gsz);
            break;
        }
        case IconKind::AllReports: {
            g.DrawRectangle(&pen, x + 2.5f * u, y + 2 * u, 11 * u, 12 * u);
            g.DrawLine(&pen, x + 5 * u, y + 5.5f * u, x + 11 * u, y + 5.5f * u);
            g.DrawLine(&pen, x + 5 * u, y + 8.5f * u, x + 11 * u, y + 8.5f * u);
            g.DrawLine(&pen, x + 5 * u, y + 11.5f * u, x + 9 * u, y + 11.5f * u);
            break;
        }
        case IconKind::Lost: {
            g.DrawEllipse(&pen, x + 2 * u, y + 2 * u, 12 * u, 12 * u);
            g.DrawLine(&pen, x + 8 * u, y + 5 * u, x + 8 * u, y + 8.8f * u);
            g.FillEllipse(&brush, x + 7.1f * u, y + 10.4f * u, 1.8f * u, 1.8f * u);
            break;
        }
        case IconKind::Found: {
            g.DrawEllipse(&pen, x + 2 * u, y + 2 * u, 12 * u, 12 * u);
            g.DrawLine(&pen, x + 5 * u, y + 8.3f * u, x + 7.2f * u, y + 10.5f * u);
            g.DrawLine(&pen, x + 7.2f * u, y + 10.5f * u, x + 11.2f * u, y + 5.8f * u);
            break;
        }
        case IconKind::Matching: {
            // Two linked circles / sparkle
            g.DrawEllipse(&pen, x + 2 * u, y + 4 * u, 7 * u, 7 * u);
            g.DrawEllipse(&pen, x + 7 * u, y + 5 * u, 7 * u, 7 * u);
            break;
        }
        case IconKind::Claims: {
            // Inbox tray
            g.DrawRectangle(&pen, x + 2 * u, y + 3 * u, 12 * u, 10 * u);
            g.DrawLine(&pen, x + 2 * u, y + 9 * u, x + 5.5f * u, y + 9 * u);
            g.DrawLine(&pen, x + 5.5f * u, y + 9 * u, x + 6.8f * u, y + 11 * u);
            g.DrawLine(&pen, x + 6.8f * u, y + 11 * u, x + 9.2f * u, y + 11 * u);
            g.DrawLine(&pen, x + 9.2f * u, y + 11 * u, x + 10.5f * u, y + 9 * u);
            g.DrawLine(&pen, x + 10.5f * u, y + 9 * u, x + 14 * u, y + 9 * u);
            break;
        }
        case IconKind::About: {
            g.DrawEllipse(&pen, x + 2 * u, y + 2 * u, 12 * u, 12 * u);
            g.FillEllipse(&brush, x + 7.1f * u, y + 4.4f * u, 1.8f * u, 1.8f * u);
            g.DrawLine(&pen, x + 8 * u, y + 7.4f * u, x + 8 * u, y + 11.4f * u);
            break;
        }
        case IconKind::Exit: {
            g.DrawLine(&pen, x + 6 * u, y + 2.5f * u, x + 2.8f * u, y + 2.5f * u);
            g.DrawLine(&pen, x + 2.8f * u, y + 2.5f * u, x + 2.8f * u, y + 13.5f * u);
            g.DrawLine(&pen, x + 2.8f * u, y + 13.5f * u, x + 6 * u, y + 13.5f * u);
            g.DrawLine(&pen, x + 7 * u, y + 8 * u, x + 13.5f * u, y + 8 * u);
            g.DrawLine(&pen, x + 10.8f * u, y + 5.3f * u, x + 13.5f * u, y + 8 * u);
            g.DrawLine(&pen, x + 10.8f * u, y + 10.7f * u, x + 13.5f * u, y + 8 * u);
            break;
        }
        case IconKind::Plus: {
            g.DrawLine(&pen, x + 8 * u, y + 3 * u, x + 8 * u, y + 13 * u);
            g.DrawLine(&pen, x + 3 * u, y + 8 * u, x + 13 * u, y + 8 * u);
            break;
        }
        case IconKind::Undo: {
            g.DrawArc(&pen, x + 3 * u, y + 5 * u, 10 * u, 8 * u, 210.0f, 160.0f);
            g.DrawLine(&pen, x + 3 * u, y + 3.5f * u, x + 3 * u, y + 7.5f * u);
            g.DrawLine(&pen, x + 3 * u, y + 7.5f * u, x + 7 * u, y + 7.5f * u);
            break;
        }
        case IconKind::Redo: {
            g.DrawArc(&pen, x + 3 * u, y + 5 * u, 10 * u, 8 * u, 170.0f, 160.0f);
            g.DrawLine(&pen, x + 13 * u, y + 3.5f * u, x + 13 * u, y + 7.5f * u);
            g.DrawLine(&pen, x + 9 * u, y + 7.5f * u, x + 13 * u, y + 7.5f * u);
            break;
        }
        case IconKind::Search: {
            g.DrawEllipse(&pen, x + 2.5f * u, y + 2.5f * u, 8.5f * u, 8.5f * u);
            g.DrawLine(&pen, x + 9.8f * u, y + 9.8f * u, x + 13.5f * u, y + 13.5f * u);
            break;
        }
        case IconKind::Check: {
            g.DrawLine(&pen, x + 3 * u, y + 8.5f * u, x + 6.5f * u, y + 12 * u);
            g.DrawLine(&pen, x + 6.5f * u, y + 12 * u, x + 13 * u, y + 4.5f * u);
            break;
        }
        case IconKind::Eye: {
            g.DrawArc(&pen, x + 2 * u, y + 4.5f * u, 12 * u, 7 * u, 180.0f, 180.0f);
            g.DrawArc(&pen, x + 2 * u, y + 4.5f * u, 12 * u, 7 * u, 0.0f, 180.0f);
            g.FillEllipse(&brush, x + 6.5f * u, y + 6.5f * u, 3 * u, 3 * u);
            break;
        }
        case IconKind::Edit: {
            g.DrawLine(&pen, x + 3 * u, y + 13 * u, x + 6 * u, y + 12.2f * u);
            g.DrawLine(&pen, x + 3 * u, y + 13 * u, x + 3.8f * u, y + 10 * u);
            g.DrawLine(&pen, x + 3.8f * u, y + 10 * u, x + 11 * u, y + 2.8f * u);
            g.DrawLine(&pen, x + 6 * u, y + 12.2f * u, x + 13.2f * u, y + 5 * u);
            g.DrawLine(&pen, x + 11 * u, y + 2.8f * u, x + 13.2f * u, y + 5 * u);
            break;
        }
        case IconKind::Trash: {
            g.DrawLine(&pen, x + 3 * u, y + 4.5f * u, x + 13 * u, y + 4.5f * u);
            g.DrawLine(&pen, x + 6 * u, y + 2.5f * u, x + 10 * u, y + 2.5f * u);
            g.DrawRectangle(&pen, x + 4.2f * u, y + 4.5f * u, 7.6f * u, 9 * u);
            g.DrawLine(&pen, x + 6.8f * u, y + 7 * u, x + 6.8f * u, y + 11 * u);
            g.DrawLine(&pen, x + 9.2f * u, y + 7 * u, x + 9.2f * u, y + 11 * u);
            break;
        }
        case IconKind::Image: {
            g.DrawRectangle(&pen, x + 2 * u, y + 3 * u, 12 * u, 10 * u);
            g.FillEllipse(&brush, x + 4.2f * u, y + 5 * u, 2.2f * u, 2.2f * u);
            g.DrawLine(&pen, x + 3 * u, y + 11.5f * u, x + 6.5f * u, y + 8 * u);
            g.DrawLine(&pen, x + 6.5f * u, y + 8 * u, x + 9 * u, y + 10.5f * u);
            g.DrawLine(&pen, x + 9 * u, y + 10.5f * u, x + 11 * u, y + 8.5f * u);
            g.DrawLine(&pen, x + 11 * u, y + 8.5f * u, x + 13.5f * u, y + 11.5f * u);
            break;
        }
    }
}

}  // namespace CampusLostFound::UI
