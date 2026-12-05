#include "panorama_text_pango.hpp"

#include <algorithm>
#include <cstring>

namespace cs2::panorama_text_pango {

bool CPanoramaTextServices::Init() {
    initialized_ = true;
    return true;
}

void CPanoramaTextServices::Shutdown() {
    font_sizes_.clear();
    initialized_ = false;
}

bool CPanoramaTextServices::RegisterFontFace(
    const char* family_name,
    const std::uint8_t* font_bytes,
    std::uint32_t size) {
    if (!initialized_ || family_name == nullptr || family_name[0] == '\0' || font_bytes == nullptr || size == 0) {
        return false;
    }
    font_sizes_[family_name] = size;
    return true;
}

TextLayoutMetrics CPanoramaTextServices::MeasureText(
    const char* utf8_text,
    const FontDescriptor& font,
    float max_width) const {
    TextLayoutMetrics out{};
    if (utf8_text == nullptr || utf8_text[0] == '\0') {
        return out;
    }

    const std::size_t len = std::strlen(utf8_text);
    const float avg_glyph_w = font.point_size * 0.55f;
    const float raw_width = static_cast<float>(len) * avg_glyph_w;
    const float line_height = font.point_size * 1.25f;

    out.glyph_count = static_cast<std::uint32_t>(len);
    out.baseline = font.point_size * 0.8f;

    if (max_width > 0.0f && raw_width > max_width) {
        out.line_count = static_cast<std::uint32_t>((raw_width / max_width) + 0.999f);
        out.width = max_width;
    } else {
        out.line_count = 1;
        out.width = raw_width;
    }
    out.height = static_cast<float>(out.line_count) * line_height;
    return out;
}

} // namespace cs2::panorama_text_pango
