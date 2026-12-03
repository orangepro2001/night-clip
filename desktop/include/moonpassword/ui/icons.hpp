#pragma once

#include <string_view>

#include <wx/bitmap.h>
#include <wx/bmpbndl.h>
#include <wx/colour.h>

namespace moonpassword::ui::icons {

/// Returns a crisp vector-backed bitmap bundle for the named UI/category icon.
[[nodiscard]] wxBitmapBundle bundle(std::string_view name, int size_dp, const wxColour& stroke);

/// Renders the crescent-and-keyhole BrandMark bitmap at the requested pixel size.
[[nodiscard]] wxBitmap render_brand_bitmap(int pixel_size);

} // namespace moonpassword::ui::icons
