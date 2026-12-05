#pragma once

// ============================================================================
// Source 2 Panorama Text Pango SDK Interface (panorama_text_pango.dll)
// Target Binary: panorama_text_pango.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::panorama_text_pango {

inline constexpr const char* PANORAMA_TEXT_INTERFACE_VERSION = "PanoramaTextServices001";

struct TextLayoutMetrics {
    float width{0.0f};
    float height{0.0f};
    float baseline{0.0f};
    std::uint32_t line_count{0};
    std::uint32_t glyph_count{0};
};

struct FontDescriptor {
    const char* family_name{nullptr};
    float point_size{14.0f};
    std::uint32_t weight{400};
    bool italic{false};
};

/// Pure virtual interface for Source 2 `PanoramaTextServices001` (`panorama_text_pango.dll`).
class IPanoramaTextServices {
public:
    virtual ~IPanoramaTextServices() = default;

    /// Initializes HarfBuzz/Pango shaping and FreeType font face caches.
    virtual bool Init() = 0;

    /// Shuts down font face caches and glyph atlas descriptors.
    virtual void Shutdown() = 0;

    /// Registers an override font face (`UI_Font_New_Face_Override`).
    virtual bool RegisterFontFace(const char* family_name, const std::uint8_t* font_bytes, std::uint32_t size) = 0;

    /// Shapes UTF-8 text and computes bounding layout metrics.
    virtual TextLayoutMetrics MeasureText(const char* utf8_text, const FontDescriptor& font, float max_width) const = 0;
};

} // namespace cs2::panorama_text_pango
