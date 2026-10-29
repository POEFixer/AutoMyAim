// SettingsUi.cpp - Auto My Aim settings tab (drawn below the host's plugin
// header, which owns the Enabled checkbox and the version), built with the
// POEFixer plugin kit (PluginUi.h): cards per topic, one measured label column
// per card, wrapped tooltips, dimmed dependents. Every text is a key of
// lang/en.json (UiText.h), looked up as the tab is drawn.
#include "../AutoMyAimPlugin.h"

#include "../../../../POEFixer/imgui/IconsFontAwesome6.h"
#include "../../../../POEFixer/plugin_sdk/PluginUi.h"
#include "../common/ImGuiText.h"
#include "UiText.h"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <string>

using PluginUi::Check;
using PluginUi::Heading;
using PluginUi::HelpMarker;
using PluginUi::Hint;
using PluginUi::LabelColumn;
using PluginUi::Tip;
using AmaText::Num;
using AmaText::SliderFormat;
namespace I18n = PluginSDK::I18n;

namespace {
ImU32 U32(const ImVec4& c) { return ImGui::ColorConvertFloat4ToU32(c); }

// The kit's warning amber is made for dark themes; on a light window it is
// too faint for text, so it is darkened there.
ImVec4 ReadableWarning(const PluginUi::Palette& pal) {
    const ImVec4 bg = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
    const float luma = 0.2126f * bg.x + 0.7152f * bg.y + 0.0722f * bg.z;
    return luma > 0.5f ? ImVec4(0.62f, 0.38f, 0.0f, 1.0f) : pal.Warning;
}

// "<icon>  <text>###<id>": a button label whose ImGui id never changes with the language.
std::string IconLabel(const char* icon, const char* key, const char* id) {
    return std::string(icon) + "  " + I18n::Tr(key) + "###" + id;
}
}  // namespace

void AutoMyAimPlugin::DrawSettings() {
    if (!ctx()->ImGuiContext) return;
    ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ctx()->ImGuiContext));
    PfImGui::EnsureTextTables();
    EnsureLoaded();

    ImGui::PushID("AutoMyAimSettings");
    DrawHeader();
    ImGui::Spacing();

    if (PluginUi::WideEnoughForTwoColumns() &&
        ImGui::BeginTable("##cols", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX)) {
        ImGui::TableNextColumn();
        DrawSectionKeys();
        ImGui::Spacing();
        DrawSectionTargeting();
        ImGui::Spacing();
        DrawSectionPriority();
        ImGui::TableNextColumn();
        DrawSectionCursor();
        ImGui::Spacing();
        DrawSectionSafety();
        ImGui::Spacing();
        DrawSectionDisplay();
        ImGui::EndTable();
    } else {
        DrawSectionKeys();
        ImGui::Spacing();
        DrawSectionTargeting();
        ImGui::Spacing();
        DrawSectionPriority();
        ImGui::Spacing();
        DrawSectionCursor();
        ImGui::Spacing();
        DrawSectionSafety();
        ImGui::Spacing();
        DrawSectionDisplay();
    }
    ImGui::Spacing();
    DrawSectionDiagnostics();
    ImGui::Spacing();
    PluginUi::Hint("Originally created by Omer Faruk ARPA. Maintained by POEFixer. GPL-3.0.");
    ImGui::Spacing();
    ImGui::PopID();

    // Save shortly after an edit completes (not every frame of a drag), so a
    // crash or a killed process does not lose the change.
    if (m_dirty && !ImGui::IsAnyItemActive() && ::GetTickCount64() - m_dirtyAt > 600) SaveSettings();
}

void AutoMyAimPlugin::DrawHeader() {
    const PluginUi::Palette pal = PluginUi::Colors();
    PluginUi::BeginCard("##header");
    ImVec4 col = pal.TextSecondary;
    if (m_state == State::Aiming) col = pal.Error;
    else if (m_state == State::NoTarget) col = ReadableWarning(pal);
    else if (StateIsActive(m_state)) col = pal.Accent;
    if (!m_enabled) PluginUi::StatusPill(I18n::Tr("header_plugin_disabled"), U32(pal.TextSecondary));
    else PluginUi::StatusPill(StateText(m_state), U32(col));
    if (m_enabled && m_toggled) {
        ImGui::SameLine();
        PluginUi::StatusPill(I18n::Tr("header_always_on"), U32(pal.Success));
        Tip(I18n::Tr("header_always_on_tip"));
    }
    ImGui::Spacing();
    Hint(I18n::Tr("header_hint"));
    if (m_saveGuard.Holding()) {
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, ReadableWarning(pal));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(m_saveGuard.Reason() == PfIo::LoadStatus::Corrupt
                                   ? I18n::Tr("header_settings_corrupt")
                                   : I18n::Tr("header_settings_unreadable"));
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }
    PluginUi::EndCard();
}

void AutoMyAimPlugin::DrawSectionKeys() {
    PluginUi::BeginCard("##keys");
    Heading(ICON_FA_KEYBOARD, I18n::Tr("keys_title"), I18n::Tr("keys_help"));
    AutoMyAimConfig::Settings& s = m_settings;
    const float x0 = ImGui::GetCursorPosX();
    const char* aimLabel = I18n::Tr("keys_aim_hold");
    const char* toggleLabel = I18n::Tr("keys_toggle");
    const LabelColumn col({aimLabel, toggleLabel});

    col.RowNoWidth(aimLabel);
    if (PluginUi::HotkeyCapture("##aimKey", &s.aimKey, I18n::Tr("keys_aim_hold_tip"))) OnKeyBound(s.aimKey);
    const char* lmb = I18n::TrId("keys_left_mouse");
    ImGui::SameLine();
    if (ImGui::GetContentRegionAvail().x < PluginUi::ButtonWidth(lmb)) {
        ImGui::NewLine();
        ImGui::SetCursorPosX(x0 + col.Width());
    }
    ImGui::BeginDisabled(s.aimKey == VK_LBUTTON);
    if (PluginUi::SubtleButton(lmb)) OnKeyBound(s.aimKey = VK_LBUTTON);
    ImGui::EndDisabled();
    Tip(I18n::Tr("keys_left_mouse_tip"));

    col.RowNoWidth(toggleLabel);
    if (PluginUi::HotkeyCapture("##toggleKey", &s.toggleKey, I18n::Tr("keys_toggle_tip"))) OnKeyBound(s.toggleKey);
    PluginUi::EndCard();
}

void AutoMyAimPlugin::DrawSectionTargeting() {
    PluginUi::BeginCard("##targeting");
    Heading(ICON_FA_CROSSHAIRS, I18n::Tr("targeting_title"));
    AutoMyAimConfig::Settings& s = m_settings;
    const char* rangeLabel = I18n::Tr("targeting_range");
    const char* intervalLabel = I18n::Tr("targeting_interval");
    const char* wallLabel = I18n::Tr("targeting_wall");
    const LabelColumn col({rangeLabel, intervalLabel, wallLabel});

    if (PluginUi::SliderIntRow(col, rangeLabel, "##range", &s.aimRange, AutoMyAimConfig::kAimRangeMin,
                               AutoMyAimConfig::kAimRangeMax,
                               SliderFormat(I18n::Key("targeting_cells"), "count", "%d").c_str(),
                               I18n::Tr("targeting_range_tip")))
        MarkDirty();

    if (PluginUi::SliderIntRow(col, intervalLabel, "##interval", &s.actionIntervalMs,
                               AutoMyAimConfig::kActionIntervalMinMs, AutoMyAimConfig::kActionIntervalMaxMs,
                               SliderFormat(I18n::Key("targeting_ms"), "ms", "%d").c_str(),
                               I18n::Tr("targeting_interval_tip")))
        MarkDirty();

    if (Check(I18n::Tr("targeting_los"), "los", &s.useLineOfSight, I18n::Tr("targeting_los_tip"))) MarkDirty();
    ImGui::BeginDisabled(!s.useLineOfSight);
    if (PluginUi::SliderIntRow(col, wallLabel, "##los", &s.losBlockBelow, 0, AutoMyAimConfig::kLosBlockBelowMax,
                               "%d", I18n::Tr("targeting_wall_tip")))
        MarkDirty();
    ImGui::EndDisabled();

    if (Check(I18n::Tr("targeting_skip_buffs"), "skipBuffs", &s.skipBlacklistedBuffs,
              I18n::Tr("targeting_skip_buffs_tip"))) MarkDirty();
    HelpMarker(I18n::Tr("targeting_buffs_help"));
    ImGui::BeginDisabled(!s.skipBlacklistedBuffs);
    ImGui::SetNextItemWidth(std::max(ImGui::GetFontSize() * 6.0f, ImGui::GetContentRegionAvail().x));
    // The hint shows the format with example buff ids (the game's own ids, never translated).
    if (PluginUi::InputString("##buffs", "buff_name, other_buff", s.buffBlacklist)) {
        if (s.buffBlacklist.size() > AutoMyAimConfig::kBuffBlacklistMax)
            s.buffBlacklist.resize(AutoMyAimConfig::kBuffBlacklistMax);
        MarkDirty();
    }
    ImGui::EndDisabled();
    PluginUi::EndCard();
}

void AutoMyAimPlugin::DrawSectionPriority() {
    PluginUi::BeginCard("##priority");
    Heading(ICON_FA_SCALE_BALANCED, I18n::Tr("priority_title"), I18n::Tr("priority_help"));
    AutoMyAimConfig::Settings& s = m_settings;
    const char* closenessLabel = I18n::Tr("priority_closeness");
    const char* magicLabel = I18n::Tr("rarity_magic");
    const char* rareLabel = I18n::Tr("rarity_rare");
    const char* uniqueLabel = I18n::Tr("rarity_unique");
    const char* lifeLabel = I18n::Tr("priority_life_weight");
    const LabelColumn col({closenessLabel, magicLabel, rareLabel, uniqueLabel, lifeLabel});

    if (PluginUi::SliderFloatRow(col, closenessLabel, "##dist", &s.distanceWeight, 0.f,
                                 AutoMyAimConfig::kDistanceWeightMax, "%.1f", I18n::Tr("priority_closeness_tip")))
        MarkDirty();

    if (Check(I18n::Tr("priority_rarity"), "rarity", &s.rarityWeighting, I18n::Tr("priority_rarity_tip"))) MarkDirty();
    ImGui::BeginDisabled(!s.rarityWeighting);
    if (PluginUi::SliderFloatRow(col, magicLabel, "##wMagic", &s.wMagic, 0.f, AutoMyAimConfig::kRarityWeightMax, "%.0f",
                                 I18n::Tr("priority_magic_tip"))) MarkDirty();
    if (PluginUi::SliderFloatRow(col, rareLabel, "##wRare", &s.wRare, 0.f, AutoMyAimConfig::kRarityWeightMax, "%.0f",
                                 I18n::Tr("priority_rare_tip"))) MarkDirty();
    if (PluginUi::SliderFloatRow(col, uniqueLabel, "##wUnique", &s.wUnique, 0.f, AutoMyAimConfig::kRarityWeightMax,
                                 "%.0f", I18n::Tr("priority_unique_tip"))) MarkDirty();
    ImGui::EndDisabled();

    if (Check(I18n::Tr("priority_hp"), "hp", &s.hpWeighting, I18n::Tr("priority_hp_tip"))) MarkDirty();
    ImGui::BeginDisabled(!s.hpWeighting);
    ImGui::Indent();
    if (Check(I18n::Tr("priority_hp_high"), "hpHigh", &s.preferHigherHp, I18n::Tr("priority_hp_high_tip")))
        MarkDirty();
    ImGui::Unindent();
    if (PluginUi::SliderFloatRow(col, lifeLabel, "##hpW", &s.hpWeight, 0.f, AutoMyAimConfig::kHpWeightMax, "%.0f",
                                 I18n::Tr("priority_life_weight_tip"))) MarkDirty();
    ImGui::EndDisabled();
    PluginUi::EndCard();
}

void AutoMyAimPlugin::DrawSectionCursor() {
    PluginUi::BeginCard("##cursor");
    Heading(ICON_FA_ARROW_POINTER, I18n::Tr("cursor_title"));
    AutoMyAimConfig::Settings& s = m_settings;
    const char* distanceLabel = I18n::Tr("cursor_max_distance");
    const char* offsetLabel = I18n::Tr("cursor_offset_radius");
    const LabelColumn col({distanceLabel, offsetLabel});
    const std::string pixels = SliderFormat(I18n::Key("cursor_px"), "px", "%d");

    if (Check(I18n::Tr("cursor_confine"), "confine", &s.confineToCircle, I18n::Tr("cursor_confine_tip"))) MarkDirty();
    ImGui::BeginDisabled(!s.confineToCircle);
    if (PluginUi::SliderIntRow(col, distanceLabel, "##radius", &s.circleRadius, AutoMyAimConfig::kCircleRadiusMin,
                               AutoMyAimConfig::kCircleRadiusMax, pixels.c_str(), I18n::Tr("cursor_max_distance_tip")))
        MarkDirty();
    ImGui::EndDisabled();

    if (Check(I18n::Tr("cursor_randomize"), "randomize", &s.randomize, I18n::Tr("cursor_randomize_tip"))) MarkDirty();
    ImGui::BeginDisabled(!s.randomize);
    if (PluginUi::SliderIntRow(col, offsetLabel, "##rand", &s.randomizeRadius, 0, AutoMyAimConfig::kRandomizeRadiusMax,
                               pixels.c_str(), I18n::Tr("cursor_offset_radius_tip")))
        MarkDirty();
    ImGui::EndDisabled();
    PluginUi::EndCard();
}

void AutoMyAimPlugin::DrawSectionSafety() {
    const PluginUi::Palette pal = PluginUi::Colors();
    PluginUi::BeginCard("##safety");
    Heading(ICON_FA_SHIELD_HALVED, I18n::Tr("safety_title"));
    AutoMyAimConfig::Settings& s = m_settings;
    if (Check(I18n::Tr("safety_panel"), "panel", &s.gatePanelOpen, I18n::Tr("safety_panel_tip"))) MarkDirty();
    if (Check(I18n::Tr("safety_pick"), "pick", &s.pauseWhilePicking, I18n::Tr("safety_pick_tip"))) MarkDirty();
    // The pill goes on the checkbox's line when it fits, else under it.
    const char* pill = m_pickBusy.Valid() ? I18n::Tr("safety_linked") : I18n::Tr("safety_unavailable");
    ImGui::SameLine();
    if (ImGui::GetContentRegionAvail().x < PluginUi::ButtonWidth(pill)) ImGui::NewLine();
    PluginUi::StatusPill(pill, U32(m_pickBusy.Valid() ? pal.Success : ReadableWarning(pal)));
    Tip(m_pickBusy.Valid() ? I18n::Tr("safety_linked_tip") : I18n::Tr("safety_unavailable_tip"));
    Hint(I18n::Tr("safety_hint"));
    PluginUi::EndCard();
}

void AutoMyAimPlugin::DrawSectionDisplay() {
    PluginUi::BeginCard("##display");
    Heading(ICON_FA_EYE, I18n::Tr("display_title"));
    AutoMyAimConfig::Settings& s = m_settings;
    const char* markerLabel = I18n::Tr("display_marker_colour");
    const char* positionLabel = I18n::Tr("display_status_position");
    const char* sizeLabel = I18n::Tr("display_size");
    const char* opacityLabel = I18n::Tr("display_opacity");
    const char* ringColourLabel = I18n::Tr("display_ring_colour");
    const LabelColumn col({markerLabel, positionLabel, sizeLabel, opacityLabel, ringColourLabel});
    const std::string percent = SliderFormat(I18n::Key("display_percent"), "percent", "%d");

    if (Check(I18n::Tr("display_overlay"), "overlay", &s.showOverlay, I18n::Tr("display_overlay_tip"))) MarkDirty();
    ImGui::BeginDisabled(!s.showOverlay);
    col.RowNoWidth(markerLabel);
    if (PluginUi::Swatch("##targetColor", s.targetColor)) MarkDirty();
    Tip(I18n::Tr("display_marker_colour_tip"));
    col.Row(positionLabel);
    if (PluginUi::Combo("##anchor", s.statusAnchor,
                        {I18n::Tr("display_anchor_top_left"), I18n::Tr("display_anchor_top_centre"),
                         I18n::Tr("display_anchor_top_right"), I18n::Tr("display_anchor_bottom_left"),
                         I18n::Tr("display_anchor_bottom_centre"), I18n::Tr("display_anchor_bottom_right")}))
        MarkDirty();
    Tip(I18n::Tr("display_status_position_tip"));
    ImGui::EndDisabled();

    int pct = static_cast<int>(s.overlayScale * 100.0f + 0.5f);
    if (PluginUi::SliderIntRow(col, sizeLabel, "##scale", &pct, 70, 160, percent.c_str(), I18n::Tr("display_size_tip"))) {
        s.overlayScale = static_cast<float>(pct) / 100.0f;
        MarkDirty();
    }
    int op = static_cast<int>(s.overlayOpacity * 100.0f + 0.5f);
    if (PluginUi::SliderIntRow(col, opacityLabel, "##opacity", &op, 30, 100, percent.c_str(),
                               I18n::Tr("display_opacity_tip"))) {
        s.overlayOpacity = static_cast<float>(op) / 100.0f;
        MarkDirty();
    }

    if (Check(I18n::Tr("display_ring"), "ring", &s.showRangeCircle, I18n::Tr("display_ring_tip"))) MarkDirty();
    ImGui::BeginDisabled(!s.showRangeCircle);
    col.RowNoWidth(ringColourLabel);
    if (PluginUi::Swatch("##ringColor", s.rangeColor)) MarkDirty();
    Tip(I18n::Tr("display_ring_colour_tip"));
    ImGui::EndDisabled();

    ImGui::Spacing();
    const std::string reset = IconLabel(ICON_FA_ROTATE_LEFT, I18n::Key("display_reset"), "resetDisplay");
    PluginUi::AlignRight(PluginUi::ButtonWidth(reset.c_str()));
    if (PluginUi::SubtleButton(reset.c_str())) {
        const AutoMyAimConfig::Settings d;
        s.showOverlay = d.showOverlay;
        s.showRangeCircle = d.showRangeCircle;
        s.statusAnchor = d.statusAnchor;
        s.overlayScale = d.overlayScale;
        s.overlayOpacity = d.overlayOpacity;
        std::copy(std::begin(d.targetColor), std::end(d.targetColor), s.targetColor);
        std::copy(std::begin(d.rangeColor), std::end(d.rangeColor), s.rangeColor);
        MarkDirty();
    }
    Tip(I18n::Tr("display_reset_tip"));
    PluginUi::EndCard();
}

void AutoMyAimPlugin::DrawSectionDiagnostics() {
    if (PluginUi::BeginDiagnostics(I18n::Tr("diag_tip"))) {
        const PluginUi::Palette pal = PluginUi::Colors();
        if (Check(I18n::Tr("diag_show_target"), "debug", &m_settings.debugShowTarget, I18n::Tr("diag_show_target_tip")))
            MarkDirty();
        ImGui::BeginDisabled(!m_settings.debugShowTarget);
        ImGui::PushStyleColor(ImGuiCol_Text, pal.Success);
        ImGui::PushTextWrapPos(0.0f);
        const std::string readout = TargetDebugText();
        ImGui::TextUnformatted(readout.empty() ? I18n::Tr("diag_no_target") : readout.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        ImGui::EndDisabled();
        ImGui::Spacing();
        const AutoMyAim::AimFrame* f = FreshFrame();
        const unsigned long long nowMs = AutoMyAim::SteadyMs();
        const char* panel = !m_settings.gatePanelOpen       ? I18n::Tr("diag_panel_not_checked")
                            : m_worker.PanelOpen(nowMs)     ? I18n::Tr("diag_panel_open")
                                                            : I18n::Tr("diag_panel_closed");
        // Three facts on one wrapped line; the separator is layout, drawn here.
        std::string line = I18n::TrF("diag_candidates", {{"count", Num("%d", f ? f->candidates : 0)}});
        line += "   |   ";
        line += I18n::TrF("diag_terrain", {{"state", f && f->terrainLoaded ? I18n::Tr("diag_terrain_loaded")
                                                                          : I18n::Tr("diag_terrain_not_loaded")}});
        line += "   |   ";
        line += I18n::TrF("diag_item_panel", {{"state", panel}});
        Hint(line.c_str());
        if (m_worker.Faults() > 0)
            Hint(I18n::TrF("diag_faults", {{"count", Num("%llu", static_cast<unsigned long long>(m_worker.Faults()))}})
                     .c_str());
        PluginUi::EndDiagnostics();
    }
}
