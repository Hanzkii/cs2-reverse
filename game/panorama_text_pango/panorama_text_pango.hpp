#pragma once

// ============================================================================
// Source 2 Panorama Text Pango Implementation Header (panorama_text_pango.dll)
// Provenance:
//   CreateInterface:           panorama_text_pango.dll @ 0x1801af1a0
//   UI_Font_New_Face_Override: panorama_text_pango.dll @ 0x180052a30
//   BinaryProperties_GetValue: panorama_text_pango.dll @ 0x18004ae70
//   ExtractModuleMetadata:     panorama_text_pango.dll @ 0x18004b370
//   GetResourceManifests:      panorama_text_pango.dll @ 0x1801af8c0
//   InstallSchemaBindings:     panorama_text_pango.dll @ 0x1801afb10
// ============================================================================

#include "../../sdk/include/panorama_text_pango/ipanorama_text_pango.hpp"
#include <string>
#include <unordered_map>

namespace cs2::panorama_text_pango {

class CPanoramaTextServices final : public IPanoramaTextServices {
public:
    CPanoramaTextServices() noexcept = default;
    ~CPanoramaTextServices() override = default;

    bool Init() override;
    void Shutdown() override;
    bool RegisterFontFace(const char* family_name, const std::uint8_t* font_bytes, std::uint32_t size) override;
    TextLayoutMetrics MeasureText(const char* utf8_text, const FontDescriptor& font, float max_width) const override;

    [[nodiscard]] std::uint32_t GetRegisteredFontCount() const noexcept {
        return static_cast<std::uint32_t>(font_sizes_.size());
    }

private:
    bool initialized_{false};
    std::unordered_map<std::string, std::uint32_t> font_sizes_;
};

} // namespace cs2::panorama_text_pango
