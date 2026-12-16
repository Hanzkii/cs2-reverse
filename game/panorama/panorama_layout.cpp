#include "panorama_layout.hpp"
#include <algorithm>
#include <cmath>

namespace cs2::panorama {

// ============================================================================
// CPanelStyleCascade Implementation (panorama.dll @ 0x180160BB0 / 0x180192E80)
// ============================================================================

void CPanelStyleCascade::SetPropertyEntry(ECSSPropertyID id, void* value_ptr) {
    const std::uint8_t idx = static_cast<std::uint8_t>(id);
    if (idx >= static_cast<std::uint8_t>(ECSSPropertyID::MaxStyleSymbols)) {
        return;
    }

    const std::size_t word = idx >> 6;
    const std::size_t bit  = idx & 0x3F;
    m_bitmasks[word] |= (1ULL << bit);

    for (std::size_t i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].id == id) {
            m_entries[i].value_ptr = value_ptr;
            return;
        }
    }

    const std::size_t new_index = m_entries.size();
    m_entries.push_back(CStylePropertyEntry{id, {}, value_ptr});
    if (idx < kFastIndexCount && new_index <= 0xFF) {
        m_fastIndices[idx] = static_cast<std::uint8_t>(new_index);
    }
}

void* CPanelStyleCascade::LookupProperty(ECSSPropertyID id) const noexcept {
    const std::uint8_t idx = static_cast<std::uint8_t>(id);
    if (!HasProperty(id)) {
        return nullptr;
    }

    if (idx < kFastIndexCount) {
        const std::size_t fast_slot = m_fastIndices[idx];
        if (fast_slot < m_entries.size() && m_entries[fast_slot].id == id) {
            return m_entries[fast_slot].value_ptr;
        }
    }

    for (const auto& entry : m_entries) {
        if (entry.id == id) {
            return entry.value_ptr;
        }
    }
    return nullptr;
}

bool CPanelStyleCascade::HasProperty(ECSSPropertyID id) const noexcept {
    const std::uint8_t idx = static_cast<std::uint8_t>(id);
    if (idx >= static_cast<std::uint8_t>(ECSSPropertyID::MaxStyleSymbols)) {
        return false;
    }
    const std::size_t word = idx >> 6;
    const std::size_t bit  = idx & 0x3F;
    return (m_bitmasks[word] & (1ULL << bit)) != 0;
}

void CPanelStyleCascade::Clear() noexcept {
    m_bitmasks.fill(0);
    m_fastIndices.fill(0);
    m_entries.clear();
}

// ============================================================================
// CPanel2DLayoutEngine Implementation
// ============================================================================

namespace {

[[nodiscard]] float ResolveConstraint(const CStyleLength& len, float ref_extent, float fallback) noexcept {
    if (len.unit == ELengthUnit::Unset) {
        return fallback;
    }
    if (len.unit == ELengthUnit::Percent) {
        return (len.value * ref_extent) / 100.0f;
    }
    return len.value;
}

[[nodiscard]] bool IsHorizontalFlow(EFlowDirection flow) noexcept {
    return flow == EFlowDirection::Right || flow == EFlowDirection::Left || flow == EFlowDirection::RightWrap;
}

[[nodiscard]] bool IsVerticalFlow(EFlowDirection flow) noexcept {
    return flow == EFlowDirection::Down || flow == EFlowDirection::Up ||
           flow == EFlowDirection::DownWrap || flow == EFlowDirection::DownWrapLeft;
}

} // namespace

void CPanel2DLayoutEngine::DesiredLayoutSizeTraverse(
    CPanel2DLayoutBox* panel,
    float* out_width,
    float* out_height,
    float max_width,
    float max_height) noexcept {
    if (!panel) {
        return;
    }

    const float pad_left   = panel->padding.left.Resolve(max_width);
    const float pad_right  = panel->padding.right.Resolve(max_width);
    const float pad_top    = panel->padding.top.Resolve(max_height);
    const float pad_bottom = panel->padding.bottom.Resolve(max_height);

    const float avail_w = (max_width < (std::numeric_limits<float>::max)())
                            ? (std::max)(0.0f, max_width - (pad_left + pad_right))
                            : max_width;
    const float avail_h = (max_height < (std::numeric_limits<float>::max)())
                            ? (std::max)(0.0f, max_height - (pad_top + pad_bottom))
                            : max_height;

    float content_w = 0.0f;
    float content_h = 0.0f;

    const bool horiz = IsHorizontalFlow(panel->flow_children);
    const bool vert  = IsVerticalFlow(panel->flow_children);

    for (CPanel2DLayoutBox* child : panel->children) {
        if (!child || !child->visible) {
            continue;
        }
        float cw = 0.0f;
        float ch = 0.0f;
        DesiredLayoutSizeTraverse(child, &cw, &ch, avail_w, avail_h);

        const float ml = child->margin.left.Resolve(avail_w);
        const float mr = child->margin.right.Resolve(avail_w);
        const float mt = child->margin.top.Resolve(avail_h);
        const float mb = child->margin.bottom.Resolve(avail_h);

        const float total_cw = ml + cw + mr;
        const float total_ch = mt + ch + mb;

        if (horiz && !child->ignore_parent_flow) {
            content_w += total_cw;
            content_h = (std::max)(content_h, total_ch);
        } else if (vert && !child->ignore_parent_flow) {
            content_w = (std::max)(content_w, total_cw);
            content_h += total_ch;
        } else {
            content_w = (std::max)(content_w, total_cw);
            content_h = (std::max)(content_h, total_ch);
        }
    }

    panel->desired_content_width  = content_w;
    panel->desired_content_height = content_h;

    float desired_w = avail_w;
    if (panel->width.unit == ELengthUnit::Pixels) {
        desired_w = panel->width.value;
    } else if (panel->width.unit == ELengthUnit::Percent) {
        desired_w = (std::min)(avail_w, (panel->width.value * max_width) / 100.0f);
    } else if (panel->width.unit == ELengthUnit::FitChildren) {
        desired_w = content_w + pad_left + pad_right;
    }

    float desired_h = avail_h;
    if (panel->height.unit == ELengthUnit::Pixels) {
        desired_h = panel->height.value;
    } else if (panel->height.unit == ELengthUnit::Percent) {
        desired_h = (std::min)(avail_h, (panel->height.value * max_height) / 100.0f);
    } else if (panel->height.unit == ELengthUnit::FitChildren) {
        desired_h = content_h + pad_top + pad_bottom;
    }

    if (panel->width.unit == ELengthUnit::HeightPercentage) {
        desired_w = (panel->width.value * desired_h) / 100.0f;
    }
    if (panel->height.unit == ELengthUnit::WidthPercentage) {
        desired_h = (panel->height.value * desired_w) / 100.0f;
    }

    const float min_w = ResolveConstraint(panel->min_width, desired_w, 0.0f);
    const float max_w = ResolveConstraint(panel->max_width, desired_w, (std::numeric_limits<float>::max)());
    const float min_h = ResolveConstraint(panel->min_height, desired_h, 0.0f);
    const float max_h = ResolveConstraint(panel->max_height, desired_h, (std::numeric_limits<float>::max)());

    desired_w = std::round((std::clamp)(desired_w, min_w, max_w));
    desired_h = std::round((std::clamp)(desired_h, min_h, max_h));

    panel->desired_width  = desired_w;
    panel->desired_height = desired_h;

    if (out_width)  *out_width  = desired_w;
    if (out_height) *out_height = desired_h;
}

void CPanel2DLayoutEngine::AdjustPositionForAlignment(
    const CPanel2DLayoutBox* panel,
    float* in_out_x,
    float* in_out_y,
    float width,
    float height,
    float avail_width,
    float avail_height) noexcept {
    if (!panel || !in_out_x || !in_out_y) {
        return;
    }

    const float dx = avail_width - width;
    if (std::abs(dx) > 0.001f) {
        switch (panel->horizontal_align) {
        case EAlignMode::CenterRounded:
            *in_out_x = std::round(*in_out_x + dx * 0.5f);
            break;
        case EAlignMode::End:
            *in_out_x = std::round(*in_out_x + dx);
            break;
        case EAlignMode::CenterUnrounded:
            *in_out_x = *in_out_x + dx * 0.5f;
            break;
        default:
            break;
        }
    }

    const float dy = avail_height - height;
    if (std::abs(dy) > 0.001f) {
        switch (panel->vertical_align) {
        case EAlignMode::CenterRounded:
            *in_out_y = std::round(*in_out_y + dy * 0.5f);
            break;
        case EAlignMode::End:
            *in_out_y = std::round(*in_out_y + dy);
            break;
        case EAlignMode::CenterUnrounded:
            *in_out_y = *in_out_y + dy * 0.5f;
            break;
        default:
            break;
        }
    }
}

void CPanel2DLayoutEngine::LayoutTraverse(
    CPanel2DLayoutBox* panel,
    float x,
    float y,
    float avail_width,
    float avail_height) noexcept {
    if (!panel || !panel->visible) {
        return;
    }

    float w = panel->desired_width;
    float h = panel->desired_height;

    if (panel->width.unit == ELengthUnit::Percent) {
        w = (panel->width.value * avail_width) / 100.0f;
    }
    if (panel->height.unit == ELengthUnit::Percent) {
        h = (panel->height.value * avail_height) / 100.0f;
    }

    w = (std::min)(w, avail_width);
    h = (std::min)(h, avail_height);

    if (panel->width.unit == ELengthUnit::HeightPercentage) {
        w = std::round((panel->width.value * h) / 100.0f);
    }
    if (panel->height.unit == ELengthUnit::WidthPercentage) {
        h = std::round((panel->height.value * w) / 100.0f);
    }

    const float ml = panel->margin.left.Resolve(avail_width);
    const float mt = panel->margin.top.Resolve(avail_height);

    float pos_x = x + ml;
    float pos_y = y + mt;
    AdjustPositionForAlignment(panel, &pos_x, &pos_y, w, h, avail_width, avail_height);

    panel->actual_x      = pos_x;
    panel->actual_y      = pos_y;
    panel->actual_width  = w;
    panel->actual_height = h;

    LayoutChildren(panel, w, h);
}

void CPanel2DLayoutEngine::LayoutChildren(
    CPanel2DLayoutBox* panel,
    float width,
    float height) noexcept {
    if (!panel) {
        return;
    }

    const float pad_left   = panel->padding.left.Resolve(width);
    const float pad_top    = panel->padding.top.Resolve(height);
    const float pad_right  = panel->padding.right.Resolve(width);
    const float pad_bottom = panel->padding.bottom.Resolve(height);

    const float content_w = (std::max)(0.0f, width - pad_left - pad_right);
    const float content_h = (std::max)(0.0f, height - pad_top - pad_bottom);

    const bool horiz = IsHorizontalFlow(panel->flow_children);
    const bool vert  = IsVerticalFlow(panel->flow_children);

    // Pre-pass: compute fixed extent and total fill-parent-flow weight
    float fixed_extent = 0.0f;
    float total_fill_weight = 0.0f;
    std::size_t fill_count = 0;

    if (horiz || vert) {
        for (CPanel2DLayoutBox* child : panel->children) {
            if (!child || !child->visible || child->ignore_parent_flow) {
                continue;
            }
            if (horiz) {
                const float ml = child->margin.left.Resolve(content_w);
                const float mr = child->margin.right.Resolve(content_w);
                if (child->width.unit == ELengthUnit::FillParentFlow) {
                    ++fill_count;
                    total_fill_weight += child->width.value;
                    fixed_extent += (ml + mr);
                } else {
                    fixed_extent += (ml + child->desired_width + mr);
                }
            } else {
                const float mt = child->margin.top.Resolve(content_h);
                const float mb = child->margin.bottom.Resolve(content_h);
                if (child->height.unit == ELengthUnit::FillParentFlow) {
                    ++fill_count;
                    total_fill_weight += child->height.value;
                    fixed_extent += (mt + mb);
                } else {
                    fixed_extent += (mt + child->desired_height + mb);
                }
            }
        }
    }

    const float axis_capacity = horiz ? content_w : content_h;
    const float remaining_fill_space = (std::max)(0.0f, axis_capacity - fixed_extent);

    float cursor_x = pad_left;
    float cursor_y = pad_top;

    for (CPanel2DLayoutBox* child : panel->children) {
        if (!child || !child->visible) {
            continue;
        }

        const float ml = child->margin.left.Resolve(content_w);
        const float mr = child->margin.right.Resolve(content_w);
        const float mt = child->margin.top.Resolve(content_h);
        const float mb = child->margin.bottom.Resolve(content_h);

        float child_avail_w = content_w;
        float child_avail_h = content_h;

        if (!child->ignore_parent_flow && (horiz || vert)) {
            if (horiz) {
                if (fill_count > 0 && total_fill_weight > 0.0f &&
                    child->width.unit == ELengthUnit::FillParentFlow) {
                    child_avail_w = std::round((child->width.value / total_fill_weight) * remaining_fill_space) + ml + mr;
                    child->desired_width = (std::max)(0.0f, child_avail_w - ml - mr);
                } else {
                    child_avail_w = (std::min)(content_w, ml + child->desired_width + mr);
                }
            } else {
                if (fill_count > 0 && total_fill_weight > 0.0f &&
                    child->height.unit == ELengthUnit::FillParentFlow) {
                    child_avail_h = std::round((child->height.value / total_fill_weight) * remaining_fill_space) + mt + mb;
                    child->desired_height = (std::max)(0.0f, child_avail_h - mt - mb);
                } else {
                    child_avail_h = (std::min)(content_h, mt + child->desired_height + mb);
                }
            }
        }

        const float child_x = (panel->flow_children == EFlowDirection::None || child->ignore_parent_flow)
                                  ? pad_left
                                  : cursor_x;
        const float child_y = (panel->flow_children == EFlowDirection::None || child->ignore_parent_flow)
                                  ? pad_top
                                  : cursor_y;

        LayoutTraverse(child, child_x, child_y, child_avail_w, child_avail_h);

        if (!child->ignore_parent_flow) {
            if (horiz) {
                cursor_x += (ml + child->actual_width + mr);
            } else if (vert) {
                cursor_y += (mt + child->actual_height + mb);
            }
        }
    }
}

} // namespace cs2::panorama
