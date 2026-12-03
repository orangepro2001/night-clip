#include "moonpassword/ui/icons.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <utility>

#include <wx/dcmemory.h>
#include <wx/graphics.h>
#include <wx/image.h>

#include "moonpassword/ui/brand_mark_data.hpp"
#include "moonpassword/ui/theme.hpp"

namespace moonpassword::ui::icons {

namespace {

std::string_view svg_body_for(std::string_view name) {
    if (name == "login" || name == "globe") {
        return "<circle cx='12' cy='12' r='9'/><path d='M3 12h18'/>"
               "<path d='M12 3a14 14 0 0 1 0 18a14 14 0 0 1 0-18'/>";
    }
    if (name == "password" || name == "key") {
        return "<circle cx='7.5' cy='15.5' r='4.5'/><path d='m21 2-9.6 9.6'/>"
               "<path d='m15.5 7.5 3 3L22 7l-3-3'/>";
    }
    if (name == "note") {
        return "<path d='M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z'/>"
               "<polyline points='14 2 14 8 20 8'/><line x1='8' y1='13' x2='16' y2='13'/>"
               "<line x1='8' y1='17' x2='13' y2='17'/>";
    }
    if (name == "card") {
        return "<rect x='2' y='5' width='20' height='14' rx='2'/>"
               "<line x1='2' y1='10' x2='22' y2='10'/>";
    }
    if (name == "identity") {
        return "<circle cx='12' cy='8' r='4'/>"
               "<path d='M4 20c0-3.5 3.6-6 8-6s8 2.5 8 6'/>";
    }
    if (name == "bank") {
        return "<line x1='3' y1='21' x2='21' y2='21'/>"
               "<line x1='3' y1='10' x2='21' y2='10'/>"
               "<polyline points='5 10 12 3 19 10'/>"
               "<line x1='6' y1='10' x2='6' y2='21'/><line x1='10' y1='10' x2='10' y2='21'/>"
               "<line x1='14' y1='10' x2='14' y2='21'/><line x1='18' y1='10' x2='18' y2='21'/>";
    }
    if (name == "apikey") {
        return "<polyline points='16 18 22 12 16 6'/>"
               "<polyline points='8 6 2 12 8 18'/>"
               "<line x1='14' y1='4' x2='10' y2='20'/>";
    }
    if (name == "ssh") {
        return "<rect x='3' y='4' width='18' height='16' rx='2'/>"
               "<polyline points='7 9 10 12 7 15'/>"
               "<line x1='12' y1='15' x2='17' y2='15'/>";
    }
    if (name == "license") {
        return "<circle cx='12' cy='9' r='5'/>"
               "<polyline points='9 14 7 21 12 18 17 21 15 14'/>";
    }
    if (name == "wifi") {
        return "<path d='M5 12.5a10 10 0 0 1 14 0'/>"
               "<path d='M8.5 16a5 5 0 0 1 7 0'/>"
               "<path d='M2 9a15 15 0 0 1 20 0'/>"
               "<circle cx='12' cy='19' r='1'/>";
    }
    if (name == "database") {
        return "<ellipse cx='12' cy='5' rx='8' ry='3'/>"
               "<path d='M4 5v14c0 1.66 3.58 3 8 3s8-1.34 8-3V5'/>"
               "<path d='M4 12c0 1.66 3.58 3 8 3s8-1.34 8-3'/>";
    }
    if (name == "server") {
        return "<rect x='3' y='3' width='18' height='8' rx='2'/>"
               "<rect x='3' y='13' width='18' height='8' rx='2'/>"
               "<circle cx='7' cy='7' r='1'/><circle cx='7' cy='17' r='1'/>";
    }
    if (name == "vault" || name == "shield") {
        return "<path d='M12 22s8-4 8-10V5l-8-3-8 3v7c0 6 8 10 8 10z'/>";
    }
    if (name == "settings") {
        return "<circle cx='12' cy='12' r='3'/>"
               "<path d='M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1-2.83 2.83l-.06-.06"
               "a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-4 0v-.09"
               "a1.65 1.65 0 0 0-1-1.51 1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83-2.83l.06-.06"
               "a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1 0-4h.09"
               "a1.65 1.65 0 0 0 1.51-1 1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 "
               "2.83-2.83l.06.06"
               "a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 4 0v.09"
               "a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 "
               "2.83l-.06.06"
               "a1.65 1.65 0 0 0-.33 1.82V9c.26.6.82 1 1.51 1H21a2 2 0 0 1 0 4h-.09"
               "a1.65 1.65 0 0 0-1.51 1z'/>";
    }
    if (name == "diagnostics") {
        return "<polyline points='22 12 18 12 15 21 9 3 6 12 2 12'/>";
    }
    if (name == "lock") {
        return "<rect x='4' y='11' width='16' height='10' rx='2'/>"
               "<path d='M8 11V7a4 4 0 0 1 8 0v4'/>";
    }
    if (name == "unlock") {
        return "<rect x='4' y='11' width='16' height='10' rx='2'/>"
               "<path d='M8 11V7a4 4 0 0 1 7.6-1.7'/>";
    }
    if (name == "plus") {
        return "<line x1='12' y1='5' x2='12' y2='19'/>"
               "<line x1='5' y1='12' x2='19' y2='12'/>";
    }
    if (name == "search") {
        return "<circle cx='11' cy='11' r='7'/><line x1='21' y1='21' x2='16.65' y2='16.65'/>";
    }
    if (name == "star") {
        return "<polygon points='12 2 15.09 8.26 22 9.27 17 14.14 18.18 21.02 12 17.77 "
               "5.82 21.02 7 14.14 2 9.27 8.91 8.26 12 2'/>";
    }
    if (name == "star-filled") {
        return "<polygon fill='FILLCOLOR' points='12 2 15.09 8.26 22 9.27 17 14.14 18.18 21.02 "
               "12 17.77 5.82 21.02 7 14.14 2 9.27 8.91 8.26 12 2'/>";
    }
    if (name == "copy") {
        return "<rect x='9' y='9' width='12' height='12' rx='2'/>"
               "<path d='M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1'/>";
    }
    if (name == "eye") {
        return "<path d='M2 12s3.5-7 10-7 10 7 10 7-3.5 7-10 7-10-7-10-7z'/>"
               "<circle cx='12' cy='12' r='3'/>";
    }
    if (name == "eye-off") {
        return "<path d='M17.94 17.94A10.9 10.9 0 0 1 12 19c-6.5 0-10-7-10-7a18.5 18.5 0 0 1 "
               "5.06-5.94'/>"
               "<path d='M9.9 4.24A9.1 9.1 0 0 1 12 4c6.5 0 10 7 10 7a18.5 18.5 0 0 1-2.16 3.19'/>"
               "<line x1='2' y1='2' x2='22' y2='22'/>";
    }
    if (name == "edit") {
        return "<path d='M12 20h9'/>"
               "<path d='M16.5 3.5a2.12 2.12 0 0 1 3 3L7 19l-4 1 1-4Z'/>";
    }
    if (name == "trash") {
        return "<polyline points='3 6 5 6 21 6'/>"
               "<path d='M19 6l-1 14a2 2 0 0 1-2 2H8a2 2 0 0 1-2-2L5 6'/>"
               "<path d='M10 11v6'/><path d='M14 11v6'/>"
               "<path d='M9 6V4a1 1 0 0 1 1-1h4a1 1 0 0 1 1 1v2'/>";
    }
    if (name == "restore") {
        return "<polyline points='3 7 3 3 7 3'/>"
               "<path d='M3 3a9 9 0 1 0 2.6-2'/>";
    }
    if (name == "refresh") {
        return "<polyline points='23 4 23 10 17 10'/>"
               "<polyline points='1 20 1 14 7 14'/>"
               "<path d='M3.51 9a9 9 0 0 1 14.85-3.36L23 10'/>"
               "<path d='M20.49 15a9 9 0 0 1-14.85 3.36L1 14'/>";
    }
    if (name == "folder") {
        return "<path d='M3 6a2 2 0 0 1 2-2h5l2 2h7a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2H5a2 2 0 0 "
               "1-2-2z'/>";
    }
    if (name == "download") {
        return "<path d='M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4'/>"
               "<polyline points='7 10 12 15 17 10'/>"
               "<line x1='12' y1='15' x2='12' y2='3'/>";
    }
    if (name == "upload") {
        return "<path d='M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4'/>"
               "<polyline points='17 8 12 3 7 8'/>"
               "<line x1='12' y1='3' x2='12' y2='15'/>";
    }
    if (name == "external-link") {
        return "<path d='M18 13v6a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2h6'/>"
               "<polyline points='15 3 21 3 21 9'/>"
               "<line x1='10' y1='14' x2='21' y2='3'/>";
    }
    if (name == "sun") {
        return "<circle cx='12' cy='12' r='4'/>"
               "<line x1='12' y1='2' x2='12' y2='5'/><line x1='12' y1='19' x2='12' y2='22'/>"
               "<line x1='4.93' y1='4.93' x2='7.05' y2='7.05'/><line x1='16.95' y1='16.95' "
               "x2='19.07' y2='19.07'/>"
               "<line x1='2' y1='12' x2='5' y2='12'/><line x1='19' y1='12' x2='22' y2='12'/>"
               "<line x1='4.93' y1='19.07' x2='7.05' y2='16.95'/><line x1='16.95' y1='7.05' "
               "x2='19.07' y2='4.93'/>";
    }
    if (name == "moon") {
        return "<path d='M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z'/>";
    }
    if (name == "check") {
        return "<polyline points='20 6 9 17 4 12'/>";
    }
    if (name == "warning") {
        return "<path d='M10.29 3.86 1.82 18a2 2 0 0 0 1.71 3h16.94a2 2 0 0 0 1.71-3L13.71 3.86a2 "
               "2 0 0 0-3.42 0z'/>"
               "<line x1='12' y1='9' x2='12' y2='13'/><circle cx='12' cy='17' r='1'/>";
    }
    if (name == "more") {
        return "<circle cx='5' cy='12' r='1.5'/><circle cx='12' cy='12' r='1.5'/><circle cx='19' "
               "cy='12' r='1.5'/>";
    }
    return "<rect x='4' y='4' width='16' height='16' rx='3'/>";
}

} // namespace

wxBitmapBundle bundle(std::string_view name, int size_dp, const wxColour& stroke) {
#ifdef wxHAS_SVG
    const std::string color_hex = ThemePalette::hex_string(stroke);
    std::string body(svg_body_for(name));
    std::size_t pos = 0;
    while ((pos = body.find("FILLCOLOR", pos)) != std::string::npos) {
        body.replace(pos, 9, color_hex);
        pos += color_hex.size();
    }
    std::string svg = "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24' "
                      "viewBox='0 0 24 24' fill='none' stroke='" +
                      color_hex +
                      "' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>" + body +
                      "</svg>";
    return wxBitmapBundle::FromSVG(reinterpret_cast<const wxByte*>(svg.data()), svg.size(),
                                   wxSize(size_dp, size_dp));
#else
    wxBitmap bmp(size_dp, size_dp, 32);
    wxMemoryDC dc(bmp);
    dc.SetBrush(wxBrush(stroke));
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.DrawCircle(size_dp / 2, size_dp / 2, std::max(2, size_dp / 4));
    dc.SelectObject(wxNullBitmap);
    return wxBitmapBundle::FromBitmap(bmp);
#endif
}

wxBitmap render_brand_bitmap(int pixel_size) {
    const int size = std::max(16, pixel_size);
    wxBitmap bmp(size, size, 32);
    bmp.UseAlpha();
    wxMemoryDC dc(bmp);
    dc.SetBackground(*wxTRANSPARENT_BRUSH);
    dc.Clear();

    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
    if (gc) {
        const double s = static_cast<double>(size) / 24.0;
        const double radius = 5.4 * s;
        wxGraphicsPath bg = gc->CreatePath();
        bg.AddRoundedRectangle(0.0, 0.0, static_cast<double>(size), static_cast<double>(size),
                               radius);
        gc->SetBrush(gc->CreateLinearGradientBrush(0.0, 0.0, 0.0, static_cast<double>(size),
                                                   ThemePalette::from_rgb(brand::kBgTopRgb),
                                                   ThemePalette::from_rgb(brand::kBgBottomRgb)));
        gc->FillPath(bg);

        wxGraphicsPath mark = gc->CreatePath();
        bool first = true;
        for (const auto& [x, y] : brand::kCrescent) {
            if (first) {
                mark.MoveToPoint(x * s, y * s);
                first = false;
            } else {
                mark.AddLineToPoint(x * s, y * s);
            }
        }
        mark.CloseSubpath();

        first = true;
        for (const auto& [x, y] : brand::kKeyhole) {
            if (first) {
                mark.MoveToPoint(x * s, y * s);
                first = false;
            } else {
                mark.AddLineToPoint(x * s, y * s);
            }
        }
        mark.CloseSubpath();

        gc->SetBrush(wxBrush(ThemePalette::from_rgb(brand::kMoonRgb)));
        gc->FillPath(mark, wxODDEVEN_RULE);
    }

    dc.SelectObject(wxNullBitmap);
    return bmp;
}

} // namespace moonpassword::ui::icons
