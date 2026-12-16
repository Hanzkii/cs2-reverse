#pragma once

// ============================================================================
// Source 2 Clean-Room Reconstructed Panorama Layout, CSS Cascade & Event Bridge
// Target Binary: panorama.dll (CS2 Build 2026-12-07_27215354)
// Architecture: x86-64 (MSVC ABI)
// Language Standard: C++20 (/std:c++20 /W4 /WX)
//
// Binary Provenance (panorama.dll, Build 27215354):
//   CUIPanel::DesiredLayoutSizeTraverse : panorama.dll @ 0x1800FCB60
//   CUIPanel::LayoutTraverse            : panorama.dll @ 0x1800FF330
//   CUIPanel::AdjustPositionForAlignment: panorama.dll @ 0x180100030
//   CUIPanel::LayoutChildren            : panorama.dll @ 0x180100670
//   CUIPanel::ApplyStyles               : panorama.dll @ 0x1800F0D80
//   CUIPanel::MatchSelectors            : panorama.dll @ 0x1800F1F90
//   CTopLevelWindow::PerformLayout      : panorama.dll @ 0x1801161F0
//   CPanelStyle::CascadeProperties      : panorama.dll @ 0x180160BB0
//   CStyleSymbol::Register              : panorama.dll @ 0x18016D860
//   CPanelStyle::LookupProperty         : panorama.dll @ 0x180192E80
//   CUIEngine::DispatchEventJS          : panorama.dll @ 0x1800A5850
//   CUIEngine::DispatchEvent            : panorama.dll @ 0x1800BD040
//   CUIEngine::DispatchEventInternal    : panorama.dll @ 0x1800BD0C0
// ============================================================================

#include <array>
#include <cstdint>
#include <cstddef>
#include <limits>
#include <vector>

namespace cs2::panorama {

// ============================================================================
// 1. Verified CSS Property Enum IDs (0..139)
// Provenance: panorama.dll @ 0x18016D860 (CStyleSymbol::Register),
//             MAX_PANORAMA_STYLE_SYMBOLS = 192 (0xC0), Invalid = 0xFF.
// ============================================================================
enum class ECSSPropertyID : std::uint8_t {
    Position                   = 0,
    BackgroundImage            = 1,
    Opacity                    = 2,
    BackgroundColor            = 3,
    BackgroundColorOpacity     = 4,
    Border                     = 5,
    Overflow                   = 6,
    Color                      = 7,
    Padding                    = 8,
    Font                       = 9,
    WashColor                  = 10,
    BoxShadow                  = 11,
    LetterSpacing              = 12,
    ParagraphSpacing           = 13,
    Transform                  = 14,
    TextShadow                 = 15,
    ImgShadow                  = 16,
    PreTransformScale2D        = 17,
    TextAlign                  = 18,
    ZIndex                     = 19,
    WhiteSpace                 = 20,
    OpacityMask                = 21,
    X                          = 22,
    Y                          = 23,
    Z                          = 24,
    HueRotation                = 25,
    Saturation                 = 26,
    Brightness                 = 27,
    Contrast                   = 28,
    Cursor                     = 29,
    Blur                       = 30,
    BackgroundBlur             = 31,
    WorldBlur                  = 32,
    PreTransformRotate2D       = 33,
    FontFamily                 = 34,
    FontSize                   = 35,
    FontStyle                  = 36,
    FontWeight                 = 37,
    FontStretch                = 38,
    TextDecoration             = 39,
    TextDecorationStyle        = 40,
    TextTransform              = 41,
    TextOverflow               = 42,
    MixBlendMode               = 43,
    TextureSampling            = 44,
    BorderTop                  = 45,
    BorderRight                = 46,
    BorderBottom               = 47,
    BorderLeft                 = 48,
    BorderStyle                = 49,
    BorderTopStyle             = 50,
    BorderRightStyle           = 51,
    BorderBottomStyle          = 52,
    BorderLeftStyle            = 53,
    BorderWidth                = 54,
    BorderTopWidth             = 55,
    BorderRightWidth           = 56,
    BorderBottomWidth          = 57,
    BorderLeftWidth            = 58,
    BorderColor                = 59,
    BorderTopColor             = 60,
    BorderRightColor           = 61,
    BorderBottomColor          = 62,
    BorderLeftColor            = 63,
    BorderRadius               = 64,
    BorderTopRightRadius       = 65,
    BorderBottomRightRadius    = 66,
    BorderBottomLeftRadius     = 67,
    BorderTopLeftRadius        = 68,
    BorderBrush                = 69,
    Clip                       = 70,
    LineHeight                 = 71,
    Perspective                = 72,
    PerspectiveOrigin          = 73,
    TransformOrigin            = 74,
    Width                      = 75,
    Height                     = 76,
    Visibility                 = 77,
    FlowChildren               = 78,
    IgnoreParentFlow           = 79,
    BackgroundSize             = 80,
    BackgroundTextureSize      = 81,
    BackgroundPosition         = 82,
    BackgroundRepeat           = 83,
    OpacityMaskPosition        = 84,
    OpacityMaskScale           = 85,
    OpacityMaskThreshold       = 86,
    PaddingLeft                = 87,
    PaddingTop                 = 88,
    PaddingBottom              = 89,
    PaddingRight               = 90,
    Margin                     = 91,
    MarginLeft                 = 92,
    MarginTop                  = 93,
    MarginBottom               = 94,
    MarginRight                = 95,
    Transition                 = 96,
    TransitionProperty         = 97,
    TransitionDuration         = 98,
    TransitionTimingFunction   = 99,
    TransitionDelay            = 100,
    TransitionHighFramerate    = 101,
    TransitionFrameTime        = 102,
    Animation                  = 103,
    AnimationName              = 104,
    AnimationDuration          = 105,
    AnimationTimingFunction    = 106,
    AnimationIterationCount    = 107,
    AnimationDirection         = 108,
    AnimationDelay             = 109,
    AnimationFillMode          = 110,
    AnimationFrameTime         = 111,
    Align                      = 112,
    HorizontalAlign            = 113,
    VerticalAlign              = 114,
    MinWidth                   = 115,
    MinHeight                  = 116,
    MaxWidth                   = 117,
    MaxHeight                  = 118,
    TooltipPosition            = 119,
    TooltipBodyPosition        = 120,
    TooltipArrowPosition       = 121,
    ContextMenuPosition        = 122,
    ContextMenuBodyPosition    = 123,
    ContextMenuArrowPosition   = 124,
    Sound                      = 125,
    SoundOut                   = 126,
    UIScale                    = 127,
    UIScaleX                   = 128,
    UIScaleY                   = 129,
    UIScaleZ                   = 130,
    LayoutPosition             = 131,
    BackgroundImgOpacity       = 132,
    OpacityBrush               = 133,
    BorderImage                = 134,
    BorderImageSource          = 135,
    BorderImageSlice           = 136,
    BorderImageWidth           = 137,
    BorderImageOutset          = 138,
    BorderImageRepeat          = 139,

    RegisteredCount            = 140,
    MaxStyleSymbols            = 192,
    Invalid                    = 0xFF
};

// ============================================================================
// 2. Layout & Flexbox Enums
// Provenance:
//   EFlowDirection : panorama.dll @ 0x180100670 (CUIPanel::LayoutChildren)
//   ELengthUnit    : panorama.dll @ 0x1800FCB60 & 0x180100670
//   EAlignMode     : panorama.dll @ 0x180100030 (AdjustPositionForAlignment)
// ============================================================================
enum class EFlowDirection : std::uint8_t {
    None         = 1,
    Down         = 2,
    Right        = 3,
    Up           = 4,
    Left         = 5,
    DownWrap     = 6,
    RightWrap    = 7,
    DownWrapLeft = 10
};

enum class ELengthUnit : std::uint32_t {
    Unset            = 0,
    Pixels           = 1,
    Percent          = 2,
    FitChildren      = 3,
    FillParentFlow   = 4,
    HeightPercentage = 5,
    WidthPercentage  = 6
};

enum class EAlignMode : std::uint8_t {
    Start           = 1,
    CenterRounded   = 2,
    End             = 3,
    CenterUnrounded = 4
};

struct CStyleLength {
    float       value{0.0f};
    ELengthUnit unit{ELengthUnit::Unset};

    [[nodiscard]] constexpr float Resolve(float parent_extent) const noexcept {
        switch (unit) {
        case ELengthUnit::Pixels:
            return value;
        case ELengthUnit::Percent:
            return (value * parent_extent) / 100.0f;
        case ELengthUnit::FitChildren:
            return (std::numeric_limits<float>::max)();
        default:
            return value;
        }
    }
};

struct CStyleBoxEdges {
    CStyleLength left{};
    CStyleLength top{};
    CStyleLength right{};
    CStyleLength bottom{};
};

// ============================================================================
// 3. CPanelStyle Bitmask & Fast-Index Property Table
// Provenance: panorama.dll @ 0x180160BB0 (CascadeProperties) & 0x180192E80
// ============================================================================
struct CStylePropertyEntry {
    ECSSPropertyID id{ECSSPropertyID::Invalid};
    std::uint8_t   pad[7]{};
    void*          value_ptr{nullptr};
};
static_assert(sizeof(CStylePropertyEntry) == 0x10, "CStylePropertyEntry stride must be 0x10");

class CPanelStyleCascade {
public:
    static constexpr std::size_t kFastIndexCount = 12; // <= 0x0B

    void SetPropertyEntry(ECSSPropertyID id, void* value_ptr);
    [[nodiscard]] void* LookupProperty(ECSSPropertyID id) const noexcept;
    [[nodiscard]] bool HasProperty(ECSSPropertyID id) const noexcept;
    void Clear() noexcept;

private:
    std::array<std::uint64_t, 3>     m_bitmasks{};        // +0x10..+0x27 (0..191)
    std::array<std::uint8_t, 12>     m_fastIndices{};     // +0x28..+0x33 (0..11)
    std::vector<CStylePropertyEntry> m_entries;           // +0x38..+0x47
};

// ============================================================================
// 4. Native 40-Byte Event Handler Entry
// Provenance: panorama.dll @ 0x1800BD0C0 (CUIEngine::DispatchEventInternal)
// ============================================================================
struct CUIEventHandlerEntry {
    std::uint32_t handle_flags{0};   // +0x00
    std::uint16_t event_id{0};       // +0x04
    std::uint16_t pad_06{0};         // +0x06
    void*         native_fn1{nullptr}; // +0x08
    void*         native_fn2{nullptr}; // +0x10
    void*         js_callback{nullptr}; // +0x18
    std::uint64_t user_data{0};      // +0x20
};
static_assert(sizeof(CUIEventHandlerEntry) == 0x28, "CUIEventHandlerEntry stride must be 0x28");

// ============================================================================
// 5. Verified CUIPanel Box-Model Geometry & Layout Engine
// Provenance: panorama.dll @ 0x1800FCB60, 0x1800FF330, 0x180100030, 0x180100670
// ============================================================================
struct CPanel2DLayoutBox {
    // Style inputs
    CStyleLength   width{0.0f, ELengthUnit::FitChildren};
    CStyleLength   height{0.0f, ELengthUnit::FitChildren};
    CStyleLength   min_width{0.0f, ELengthUnit::Unset};
    CStyleLength   min_height{0.0f, ELengthUnit::Unset};
    CStyleLength   max_width{0.0f, ELengthUnit::Unset};
    CStyleLength   max_height{0.0f, ELengthUnit::Unset};
    CStyleBoxEdges margin{};
    CStyleBoxEdges padding{};
    EFlowDirection flow_children{EFlowDirection::None};
    EAlignMode     horizontal_align{EAlignMode::Start};
    EAlignMode     vertical_align{EAlignMode::Start};
    bool           ignore_parent_flow{false};
    bool           visible{true};

    // Computed geometry (CUIPanel + 0x1B0 .. 0x1F4)
    float desired_content_width{0.0f};   // +0x1B0
    float desired_content_height{0.0f};  // +0x1B4
    float desired_width{0.0f};           // +0x1B8
    float desired_height{0.0f};          // +0x1BC
    float actual_x{0.0f};                // +0x1C0
    float actual_y{0.0f};                // +0x1C4
    float screen_x{0.0f};                // +0x1C8
    float screen_y{0.0f};                // +0x1CC
    float actual_width{0.0f};            // +0x1D0
    float actual_height{0.0f};           // +0x1D4
    float ui_scale_x{1.0f};              // +0x1F0
    float ui_scale_y{1.0f};              // +0x1F4

    std::vector<CPanel2DLayoutBox*> children;
};

class CPanel2DLayoutEngine {
public:
    /// Pass 1: Measures desired dimensions recursively (`panorama.dll @ 0x1800FCB60`).
    static void DesiredLayoutSizeTraverse(
        CPanel2DLayoutBox* panel,
        float* out_width,
        float* out_height,
        float max_width,
        float max_height) noexcept;

    /// Aligns a panel within available bounds (`panorama.dll @ 0x180100030`).
    static void AdjustPositionForAlignment(
        const CPanel2DLayoutBox* panel,
        float* in_out_x,
        float* in_out_y,
        float width,
        float height,
        float avail_width,
        float avail_height) noexcept;

    /// Pass 2: Computes final bounds and positions children (`panorama.dll @ 0x1800FF330` & `0x180100670`).
    static void LayoutTraverse(
        CPanel2DLayoutBox* panel,
        float x,
        float y,
        float avail_width,
        float avail_height) noexcept;

    static void LayoutChildren(
        CPanel2DLayoutBox* panel,
        float width,
        float height) noexcept;
};

} // namespace cs2::panorama
