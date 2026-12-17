#include "ui/screens/GarageScreen.hpp"

#include "gameplay/Catalog.hpp"
#include "progression/ProgressionSystem.hpp"
#include "ui/UIManager.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace neon {

namespace {

uint32_t packRgba(const glm::vec4& c) noexcept {
    const auto r = static_cast<uint32_t>(std::clamp(std::lround(c.r * 255.0f), 0L, 255L));
    const auto g = static_cast<uint32_t>(std::clamp(std::lround(c.g * 255.0f), 0L, 255L));
    const auto b = static_cast<uint32_t>(std::clamp(std::lround(c.b * 255.0f), 0L, 255L));
    const auto a = static_cast<uint32_t>(std::clamp(std::lround(c.a * 255.0f), 0L, 255L));
    return (r << 24u) | (g << 16u) | (b << 8u) | a;
}

bool editPackedColor3(const char* label, uint32_t& rgba, bool& outDeactivated) noexcept {
    float rgb[3] = {
        static_cast<float>((rgba >> 24u) & 0xFFu) / 255.0f,
        static_cast<float>((rgba >> 16u) & 0xFFu) / 255.0f,
        static_cast<float>((rgba >> 8u) & 0xFFu) / 255.0f,
    };
    const bool changed = ImGui::ColorEdit3(
        label,
        rgb,
        ImGuiColorEditFlags_Uint8 | ImGuiColorEditFlags_DisplayRGB);
    outDeactivated = ImGui::IsItemDeactivatedAfterEdit();
    if (changed) {
        const auto r = static_cast<uint32_t>(std::clamp(std::lround(rgb[0] * 255.0f), 0L, 255L));
        const auto g = static_cast<uint32_t>(std::clamp(std::lround(rgb[1] * 255.0f), 0L, 255L));
        const auto b = static_cast<uint32_t>(std::clamp(std::lround(rgb[2] * 255.0f), 0L, 255L));
        rgba = (r << 24u) | (g << 16u) | (b << 8u) | 0xFFu;
    }
    return changed;
}

}  // namespace

void GarageScreen::onEnter(ScreenContext& ctx) noexcept {
    orbitYawRad_ = std::isfinite(ctx.garageOrbitYawRad) ? ctx.garageOrbitYawRad : 0.65f;
    orbitVelocity_ = 0.0f;
    colorsDirty_ = false;
    if (ctx.profile != nullptr) {
        if (const auto v = Catalog::findVehicleByStringId(ctx.profile->equipped.vehicleId)) {
            ctx.previewVehicleId = *v;
        }
        if (const auto p = Catalog::findPaletteByStringId(ctx.profile->equipped.paletteId)) {
            ctx.previewPaletteId = *p;
        }
        ctx.previewLoadoutChanged = true;
    }
}

void GarageScreen::onExit(ScreenContext& ctx) noexcept {
    if (colorsDirty_) {
        ctx.saveProfileRequested = true;
        colorsDirty_ = false;
    }
    if (ctx.profile != nullptr) {
        if (const auto v = Catalog::findVehicleByStringId(ctx.profile->equipped.vehicleId)) {
            ctx.previewVehicleId = *v;
        }
        if (const auto p = Catalog::findPaletteByStringId(ctx.profile->equipped.paletteId)) {
            ctx.previewPaletteId = *p;
        }
        ctx.previewLoadoutChanged = true;
    }
}

void GarageScreen::render(ScreenContext& ctx) {
    UIManager::drawBackHeader(ctx, "GARAGE", ScreenId::MainMenu);

    const float w = std::max(1.0f, ctx.viewportWidth);
    const float h = std::max(1.0f, ctx.viewportHeight);
    const float margin = UIManager::dp(ctx, 14.0f);
    const float bodyTop = UIManager::dp(ctx, 82.0f);
    const float bodyH = std::max(UIManager::dp(ctx, 200.0f), h - bodyTop - margin);

    const float sidePanelW = std::clamp(w * 0.43f,
                                        UIManager::dp(ctx, 280.0f),
                                        UIManager::dp(ctx, 490.0f));
    const float sidePanelX = w - margin - sidePanelW;
    const float orbitAreaW = std::max(UIManager::dp(ctx, 140.0f), sidePanelX - margin * 2.0f);

    // 1. Left/Center Transparent 360-deg Touch-Orbit Turntable Surface
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    const bool orbitOpen = UIManager::beginNeonPanel(
        "##GarageTurntableSurface",
        ImVec2(margin, bodyTop),
        ImVec2(orbitAreaW, bodyH),
        ImVec2(0.0f, 0.0f),
        ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse,
        ctx,
        true);
    if (orbitOpen) {
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        ImGui::InvisibleButton("##OrbitDragPad", ImVec2(std::max(1.0f, avail.x), std::max(1.0f, avail.y)));

        const float dt = std::max(0.0f, ctx.dtSec);
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0, 0.0f)) {
            const ImVec2 delta = ImGui::GetIO().MouseDelta;
            const float yawDelta = -delta.x * 0.0085f;
            orbitYawRad_ += yawDelta;
            if (dt > 0.0005f) {
                orbitVelocity_ = std::clamp(yawDelta / dt, -6.0f, 6.0f);
            }
            ctx.garageOrbitPitchDeg = std::clamp(ctx.garageOrbitPitchDeg - delta.y * 0.06f, 4.0f, 32.0f);
        } else {
            orbitVelocity_ *= std::exp(-dt * 5.5f);
            orbitYawRad_ += orbitVelocity_ * dt;
            if (std::fabs(orbitVelocity_) < 0.04f) {
                orbitYawRad_ += 0.22f * dt;
            }
        }
        ctx.garageOrbitYawRad = orbitYawRad_;

        // Frosted capsule turntable badge at bottom of 3D vehicle showcase
        const ImVec2 winPos = ImGui::GetWindowPos();
        const float badgeW = std::min(orbitAreaW - UIManager::dp(ctx, 16.0f), UIManager::dp(ctx, 300.0f));
        const float badgeH = UIManager::dp(ctx, 36.0f);
        const ImVec2 bp0(winPos.x + (orbitAreaW - badgeW) * 0.5f,
                         winPos.y + bodyH - badgeH - UIManager::dp(ctx, 6.0f));
        const ImVec2 bp1(bp0.x + badgeW, bp0.y + badgeH);
        ImDrawList* draw = ImGui::GetWindowDrawList();
        UIManager::drawGlassCard(draw,
                                 bp0,
                                 bp1,
                                 badgeH * 0.5f,
                                 IM_COL32(22, 30, 62, 185),
                                 IM_COL32(10, 14, 30, 205),
                                 IM_COL32(0, 240, 255, 135),
                                 1.15f,
                                 false);

        const VehicleSpec& activeSpec = Catalog::vehicle(ctx.previewVehicleId);
        char hintBuf[96];
        std::snprintf(hintBuf, sizeof(hintBuf), "%s  ·  DRAG TO ORBIT", activeSpec.displayName);
        ImFont* disp = UIManager::displayFont();
        const float px = ImGui::GetFontSize() * 0.84f;
        const ImVec2 hintSize = disp->CalcTextSizeA(px, badgeW, 0.0f, hintBuf);
        draw->AddText(disp,
                      px,
                      ImVec2(bp0.x + (badgeW - hintSize.x) * 0.5f, bp0.y + (badgeH - hintSize.y) * 0.5f),
                      IM_COL32(180, 244, 255, 240),
                      hintBuf);
    }
    UIManager::endNeonPanel();
    ImGui::PopStyleVar();

    // 2. Right-Side Customization Panel (Vehicles / Paint & Neon)
    if (UIManager::beginNeonPanel("##GarageSidePanel",
                                  ImVec2(sidePanelX, bodyTop),
                                  ImVec2(sidePanelW, bodyH),
                                  ImVec2(0.0f, 0.0f),
                                  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse,
                                  ctx,
                                  true,
                                  IM_COL32(115, 215, 255, 115))) {
        const float innerW = std::max(100.0f, ImGui::GetContentRegionAvail().x);
        const float tabGap = UIManager::dp(ctx, 8.0f);
        const float tabW = (innerW - tabGap) * 0.5f;
        const float tabH = UIManager::touchMinHeight(ctx);

        if (UIManager::neonSegmentedTab("VEHICLES",
                                        ImVec2(tabW, tabH),
                                        activeTab_ == Tab::Vehicles,
                                        true,
                                        NeonIcon::Car)) {
            activeTab_ = Tab::Vehicles;
        }
        ImGui::SameLine(0.0f, tabGap);
        if (UIManager::neonSegmentedTab("PAINT & NEON",
                                        ImVec2(tabW, tabH),
                                        activeTab_ == Tab::PaintAndNeon,
                                        true,
                                        NeonIcon::Sparkle)) {
            activeTab_ = Tab::PaintAndNeon;
        }

        ImGui::Spacing();

        const ImVec2 childAvail = ImGui::GetContentRegionAvail();
        if (ImGui::BeginChild("##GarageScrollBody",
                              ImVec2(std::max(80.0f, childAvail.x), std::max(60.0f, childAvail.y)),
                              false)) {
            const float scrollW = std::max(80.0f, ImGui::GetContentRegionAvail().x);
            if (activeTab_ == Tab::Vehicles) {
                renderVehiclesTab(ctx, scrollW);
            } else {
                renderPaintAndNeonTab(ctx, scrollW);
            }
        }
        ImGui::EndChild();
    }
    UIManager::endNeonPanel();
}

void GarageScreen::renderVehiclesTab(ScreenContext& ctx, float availW) {
    const float cardW = std::max(UIManager::dp(ctx, 200.0f), availW - UIManager::dp(ctx, 6.0f));
    const float btnH = UIManager::touchMinHeight(ctx);
    const float radius = UIManager::dp(ctx, 12.0f);
    ImFont* disp = UIManager::displayFont();
    ImFont* body = UIManager::bodyFont();
    const float baseFont = ImGui::GetFontSize();

    const auto& vehicles = Catalog::vehicles();
    for (std::size_t i = 0; i < vehicles.size(); ++i) {
        const VehicleSpec& spec = vehicles[i];
        const bool unlocked = (ctx.profile != nullptr)
                                  ? ProgressionSystem::isVehicleUnlocked(*ctx.profile, spec.id)
                                  : (spec.unlockCost == 0u);
        const bool equipped =
            (ctx.profile != nullptr) && (ctx.profile->equipped.vehicleId == spec.stringId);
        const bool previewing = (ctx.previewVehicleId == spec.id);

        ImGui::PushID(static_cast<int>(i));

        const float descH = ImGui::GetTextLineHeightWithSpacing() * 2.15f;
        const float headerH = ImGui::GetTextLineHeightWithSpacing() + UIManager::dp(ctx, 12.0f);
        const float cardH = headerH + descH + btnH + UIManager::dp(ctx, 22.0f);

        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const ImVec2 p1(p0.x + cardW, p0.y + cardH);
        ImDrawList* draw = ImGui::GetWindowDrawList();

        const ImU32 topCol = previewing ? IM_COL32(42, 22, 74, 222) : IM_COL32(20, 26, 54, 205);
        const ImU32 botCol = previewing ? IM_COL32(20, 12, 44, 232) : IM_COL32(11, 14, 32, 220);
        const ImU32 borderCol = equipped ? IM_COL32(40, 245, 168, 215)
                                         : (previewing ? IM_COL32(255, 52, 155, 220)
                                                       : IM_COL32(115, 210, 255, 85));
        UIManager::drawGlassCard(draw,
                                 p0,
                                 p1,
                                 radius,
                                 topCol,
                                 botCol,
                                 borderCol,
                                 previewing || equipped ? 1.55f : 1.05f,
                                 previewing || equipped);

        // Clicking card body previews vehicle in 3D turntable
        const float previewHitH = headerH + descH;
        if (ImGui::InvisibleButton("##PreviewVehicle", ImVec2(cardW, previewHitH))) {
            ctx.previewVehicleId = spec.id;
            ctx.previewLoadoutChanged = true;
        }

        const float padX = UIManager::dp(ctx, 14.0f);
        const float namePx = baseFont * 1.04f;
        draw->AddText(disp,
                      namePx,
                      ImVec2(p0.x + padX, p0.y + UIManager::dp(ctx, 10.0f)),
                      IM_COL32(246, 252, 255, 255),
                      spec.displayName);

        const char* tagText = spec.isHoverbike ? "HOVERBIKE" : "HYPERCAR";
        const float tagPx = baseFont * 0.72f;
        const ImVec2 tagSz = disp->CalcTextSizeA(tagPx, 256.0f, 0.0f, tagText);
        const float tagPadX = UIManager::dp(ctx, 10.0f);
        const float tagH = UIManager::dp(ctx, 20.0f);
        const ImVec2 tp1(p1.x - padX, p0.y + UIManager::dp(ctx, 9.0f) + tagH);
        const ImVec2 tp0(tp1.x - tagSz.x - tagPadX * 2.0f, p0.y + UIManager::dp(ctx, 9.0f));
        UIManager::drawPillBadge(draw,
                                 tp0,
                                 tp1,
                                 IM_COL32(16, 36, 68, 210),
                                 IM_COL32(0, 240, 255, 130),
                                 tagText,
                                 IM_COL32(130, 242, 255, 245),
                                 tagPx);

        ImGui::SetCursorScreenPos(ImVec2(p0.x + padX, p0.y + UIManager::dp(ctx, 12.0f) + namePx));
        ImGui::PushTextWrapPos(p1.x - padX);
        ImGui::TextColored(ImVec4(0.75f, 0.85f, 0.96f, 0.90f), "%s", spec.description);
        ImGui::PopTextWrapPos();

        const float actionY = p1.y - btnH - UIManager::dp(ctx, 10.0f);
        if (!unlocked) {
            char costBuf[48];
            std::snprintf(costBuf, sizeof(costBuf), "%u CR", spec.unlockCost);
            draw->AddText(disp,
                          baseFont * 0.94f,
                          ImVec2(p0.x + padX, actionY + (btnH - ImGui::GetTextLineHeight()) * 0.5f),
                          IM_COL32(255, 216, 64, 255),
                          costBuf);

            const bool canAfford = (ctx.profile != nullptr) && (ctx.profile->credits >= spec.unlockCost);
            const float btnW = UIManager::dp(ctx, 136.0f);
            ImGui::SetCursorScreenPos(ImVec2(p1.x - btnW - padX, actionY));
            if (UIManager::neonButton("UNLOCK", ImVec2(btnW, btnH), true, canAfford, NeonIcon::Lock)) {
                if (ProgressionSystem::unlockVehicle(*ctx.profile, spec.id)) {
                    ProgressionSystem::equipVehicle(*ctx.profile, spec.id);
                    ctx.previewVehicleId = spec.id;
                    ctx.previewLoadoutChanged = true;
                    ctx.saveProfileRequested = true;
                }
            }
        } else {
            const char* statusText = equipped ? "EQUIPPED" : (previewing ? "PREVIEWING" : "UNLOCKED");
            const ImU32 statusCol = equipped ? IM_COL32(60, 248, 175, 245) : IM_COL32(0, 240, 255, 215);
            draw->AddText(body,
                          baseFont * 0.92f,
                          ImVec2(p0.x + padX, actionY + (btnH - ImGui::GetTextLineHeight()) * 0.5f),
                          statusCol,
                          statusText);

            const float btnW = UIManager::dp(ctx, 136.0f);
            ImGui::SetCursorScreenPos(ImVec2(p1.x - btnW - padX, actionY));
            if (UIManager::neonButton(equipped ? "EQUIPPED" : "EQUIP",
                                      ImVec2(btnW, btnH),
                                      !equipped,
                                      !equipped && ctx.profile != nullptr,
                                      equipped ? NeonIcon::Check : NeonIcon::None)) {
                if (ProgressionSystem::equipVehicle(*ctx.profile, spec.id)) {
                    ctx.previewVehicleId = spec.id;
                    ctx.previewLoadoutChanged = true;
                    ctx.saveProfileRequested = true;
                }
            }
        }

        ImGui::SetCursorScreenPos(ImVec2(p0.x, p1.y));
        ImGui::Dummy(ImVec2(cardW, UIManager::dp(ctx, 8.0f)));
        ImGui::PopID();
    }
}

void GarageScreen::renderPaintAndNeonTab(ScreenContext& ctx, float availW) {
    const float contentW = std::max(UIManager::dp(ctx, 200.0f), availW - UIManager::dp(ctx, 6.0f));
    const float btnH = UIManager::touchMinHeight(ctx);
    ImFont* disp = UIManager::displayFont();
    ImFont* body = UIManager::bodyFont();
    const float baseFont = ImGui::GetFontSize();

    UIManager::drawNeonHeading("CUSTOM VEHICLE COLORS");

    if (ctx.profile != nullptr) {
        auto& colors = ctx.profile->equipped.vehicleColors;
        ImGui::PushItemWidth(std::max(UIManager::dp(ctx, 120.0f), contentW * 0.56f));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                            ImVec2(UIManager::dp(ctx, 10.0f), UIManager::dp(ctx, 10.0f)));

        bool deactivated = false;
        auto handlePicker = [&](const char* label, uint32_t& slot) {
            bool itemDeactivated = false;
            if (editPackedColor3(label, slot, itemDeactivated)) {
                ctx.previewLoadoutChanged = true;
                colorsDirty_ = true;
            }
            if (itemDeactivated) {
                deactivated = true;
            }
        };

        handlePicker("Primary Body", colors.primaryRgba);
        handlePicker("Neon Trim", colors.trimRgba);
        handlePicker("Rim Glow", colors.rimRgba);
        handlePicker("Trail Color", colors.trailRgba);

        ImGui::PopStyleVar();
        ImGui::PopItemWidth();

        if (deactivated && colorsDirty_) {
            ctx.saveProfileRequested = true;
            colorsDirty_ = false;
        }

        ImGui::Spacing();
        if (UIManager::neonButton("RESET COLORS", ImVec2(contentW, btnH), false, true, NeonIcon::Restart)) {
            const VehicleVisualColors def = Catalog::defaultVehicleColors(ctx.previewVehicleId);
            colors.primaryRgba = packRgba(def.body);
            colors.trimRgba = packRgba(def.trim);
            colors.rimRgba = packRgba(def.rim);
            colors.trailRgba = packRgba(def.trail);
            ctx.previewLoadoutChanged = true;
            ctx.saveProfileRequested = true;
            colorsDirty_ = false;
        }
    }

    ImGui::Spacing();
    UIManager::drawNeonHeading("NEON PALETTE PRESETS");

    const auto& palettes = Catalog::palettes();
    const float radius = UIManager::dp(ctx, 11.0f);

    for (std::size_t i = 0; i < palettes.size(); ++i) {
        const PaletteSpec& pal = palettes[i];
        const bool unlocked = (ctx.profile != nullptr)
                                  ? ProgressionSystem::isPaletteUnlocked(*ctx.profile, pal.id)
                                  : (pal.unlockCost == 0u);
        const bool equipped =
            (ctx.profile != nullptr) && (ctx.profile->equipped.paletteId == pal.stringId);
        const bool previewing = (ctx.previewPaletteId == pal.id);

        ImGui::PushID(static_cast<int>(i));
        const float rowH = std::max(btnH + UIManager::dp(ctx, 16.0f), UIManager::dp(ctx, 64.0f));
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const ImVec2 p1(p0.x + contentW, p0.y + rowH);
        ImDrawList* draw = ImGui::GetWindowDrawList();

        const ImU32 topCol = previewing ? IM_COL32(42, 22, 74, 222) : IM_COL32(20, 26, 54, 205);
        const ImU32 botCol = previewing ? IM_COL32(20, 12, 44, 232) : IM_COL32(11, 14, 32, 220);
        const ImU32 borderCol = equipped ? IM_COL32(40, 245, 168, 215)
                                         : (previewing ? IM_COL32(255, 52, 155, 220)
                                                       : IM_COL32(115, 210, 255, 85));
        UIManager::drawGlassCard(draw,
                                 p0,
                                 p1,
                                 radius,
                                 topCol,
                                 botCol,
                                 borderCol,
                                 previewing || equipped ? 1.55f : 1.05f,
                                 previewing || equipped);

        const float actionW = UIManager::dp(ctx, 120.0f);
        const float hitW = std::max(60.0f, contentW - actionW - UIManager::dp(ctx, 16.0f));
        if (ImGui::InvisibleButton("##PreviewPalette", ImVec2(hitW, rowH))) {
            ctx.previewPaletteId = pal.id;
            ctx.previewLoadoutChanged = true;
        }

        // Pill swatches showing Primary + Secondary palette colors
        const PaletteColors resolved =
            Catalog::resolvePaletteColors(pal.id, ctx.elapsedTimeSec, ctx.activeTrackBpm);
        const float swatchS = UIManager::dp(ctx, 24.0f);
        const float sx = p0.x + UIManager::dp(ctx, 12.0f);
        const float sy = p0.y + (rowH - swatchS) * 0.5f;
        const ImU32 pCol1 = ImGui::ColorConvertFloat4ToU32(
            ImVec4(resolved.primary.r, resolved.primary.g, resolved.primary.b, 1.0f));
        const ImU32 pCol2 = ImGui::ColorConvertFloat4ToU32(
            ImVec4(resolved.secondary.r, resolved.secondary.g, resolved.secondary.b, 1.0f));
        draw->AddCircleFilled(ImVec2(sx + swatchS * 0.5f, sy + swatchS * 0.5f), swatchS * 0.48f, pCol1, 20);
        draw->AddCircle(ImVec2(sx + swatchS * 0.5f, sy + swatchS * 0.5f), swatchS * 0.48f, IM_COL32(255, 255, 255, 110), 20, 1.1f);
        draw->AddCircleFilled(ImVec2(sx + swatchS * 1.25f, sy + swatchS * 0.5f), swatchS * 0.48f, pCol2, 20);
        draw->AddCircle(ImVec2(sx + swatchS * 1.25f, sy + swatchS * 0.5f), swatchS * 0.48f, IM_COL32(255, 255, 255, 110), 20, 1.1f);

        const float tx = sx + swatchS * 2.0f + UIManager::dp(ctx, 12.0f);
        draw->AddText(disp,
                      baseFont * 0.96f,
                      ImVec2(tx, p0.y + UIManager::dp(ctx, 10.0f)),
                      IM_COL32(246, 252, 255, 255),
                      pal.displayName);

        if (!unlocked) {
            char costBuf[40];
            std::snprintf(costBuf, sizeof(costBuf), "%u CR", pal.unlockCost);
            draw->AddText(body,
                          baseFont * 0.90f,
                          ImVec2(tx, p0.y + UIManager::dp(ctx, 13.0f) + ImGui::GetTextLineHeight()),
                          IM_COL32(255, 214, 56, 255),
                          costBuf);

            const bool canAfford = (ctx.profile != nullptr) && (ctx.profile->credits >= pal.unlockCost);
            ImGui::SetCursorScreenPos(ImVec2(p1.x - actionW - UIManager::dp(ctx, 10.0f),
                                             p0.y + (rowH - btnH) * 0.5f));
            if (UIManager::neonButton("UNLOCK", ImVec2(actionW, btnH), true, canAfford, NeonIcon::Lock)) {
                if (ProgressionSystem::unlockPalette(*ctx.profile, pal.id)) {
                    ProgressionSystem::equipPalette(*ctx.profile, pal.id);
                    ctx.previewPaletteId = pal.id;
                    ctx.previewLoadoutChanged = true;
                    ctx.saveProfileRequested = true;
                }
            }
        } else {
            draw->AddText(body,
                          baseFont * 0.90f,
                          ImVec2(tx, p0.y + UIManager::dp(ctx, 13.0f) + ImGui::GetTextLineHeight()),
                          equipped ? IM_COL32(60, 248, 175, 240) : IM_COL32(0, 240, 255, 210),
                          equipped ? "EQUIPPED" : (pal.isPrismatic ? "BPM RAINBOW" : "UNLOCKED"));

            ImGui::SetCursorScreenPos(ImVec2(p1.x - actionW - UIManager::dp(ctx, 10.0f),
                                             p0.y + (rowH - btnH) * 0.5f));
            if (UIManager::neonButton(equipped ? "ACTIVE" : "EQUIP",
                                      ImVec2(actionW, btnH),
                                      !equipped,
                                      !equipped && ctx.profile != nullptr,
                                      equipped ? NeonIcon::Check : NeonIcon::None)) {
                if (ProgressionSystem::equipPalette(*ctx.profile, pal.id)) {
                    ctx.previewPaletteId = pal.id;
                    ctx.previewLoadoutChanged = true;
                    ctx.saveProfileRequested = true;
                }
            }
        }

        ImGui::SetCursorScreenPos(ImVec2(p0.x, p1.y));
        ImGui::Dummy(ImVec2(contentW, UIManager::dp(ctx, 8.0f)));
        ImGui::PopID();
    }
}

}  // namespace neon
