#include "ui/screens/MapModeScreen.hpp"

#include "gameplay/Catalog.hpp"
#include "gameplay/RaceMode.hpp"
#include "progression/ProgressionSystem.hpp"
#include "ui/UIManager.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>

namespace neon {

namespace {

const char* modeRuleSummary(RaceModeId mode) noexcept {
    switch (mode) {
        case RaceModeId::Standard:
            return "100% Shield  ·  -25% hit";
        case RaceModeId::Zen:
            return "No Obstacles  ·  No Fail";
        case RaceModeId::Hardcore:
            return "1-Hit Shield  ·  40 beats";
        case RaceModeId::Cinematic:
            return "Auto-Pilot  ·  Dynamic Cams";
    }
    return "";
}

void mapAccentGradient(MapId id, ImU32& outLeft, ImU32& outRight) noexcept {
    switch (id) {
        case MapId::OutrunSunset:
            outLeft = IM_COL32(255, 130, 35, 240);
            outRight = IM_COL32(255, 28, 136, 240);
            return;
        case MapId::CyberpunkMetropolis:
            outLeft = IM_COL32(0, 242, 255, 240);
            outRight = IM_COL32(180, 48, 255, 240);
            return;
        case MapId::VaporwaveOcean:
            outLeft = IM_COL32(255, 120, 210, 240);
            outRight = IM_COL32(60, 245, 215, 240);
            return;
        case MapId::OrbitalSpaceRing:
            outLeft = IM_COL32(90, 195, 255, 240);
            outRight = IM_COL32(225, 242, 255, 240);
            return;
        case MapId::HyperspaceTunnel:
            outLeft = IM_COL32(165, 55, 255, 240);
            outRight = IM_COL32(0, 245, 255, 240);
            return;
    }
    outLeft = IM_COL32(0, 240, 255, 240);
    outRight = IM_COL32(255, 36, 142, 240);
}

}  // namespace

void MapModeScreen::onEnter(ScreenContext& ctx) noexcept {
    if (ctx.profile != nullptr) {
        if (const auto m = Catalog::findMapByStringId(ctx.profile->equipped.mapId)) {
            ctx.previewMapId = *m;
        }
        ctx.previewLoadoutChanged = true;
    }
}

void MapModeScreen::onExit(ScreenContext& ctx) noexcept {
    if (ctx.requestedNextScreen != ScreenId::Playing && ctx.profile != nullptr) {
        if (const auto m = Catalog::findMapByStringId(ctx.profile->equipped.mapId)) {
            ctx.previewMapId = *m;
            ctx.previewLoadoutChanged = true;
        }
    }
}

void MapModeScreen::render(ScreenContext& ctx) {
    UIManager::drawBackHeader(ctx, "WORLDS & MODES", ScreenId::MainMenu);

    const float w = std::max(1.0f, ctx.viewportWidth);
    const float h = std::max(1.0f, ctx.viewportHeight);
    const float margin = UIManager::dp(ctx, 14.0f);
    const float bodyTop = UIManager::dp(ctx, 82.0f);
    const float bodyW = std::max(UIManager::dp(ctx, 320.0f), w - margin * 2.0f);
    const float bodyH = std::max(UIManager::dp(ctx, 220.0f), h - bodyTop - margin);
    const float btnH = UIManager::touchMinHeight(ctx);

    ImFont* disp = UIManager::displayFont();
    ImFont* body = UIManager::bodyFont();
    const float baseFont = ImGui::GetFontSize();

    if (UIManager::beginNeonPanel("##MapModePanel",
                                  ImVec2(margin, bodyTop),
                                  ImVec2(bodyW, bodyH),
                                  ImVec2(0.0f, 0.0f),
                                  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse,
                                  ctx,
                                  true,
                                  IM_COL32(115, 215, 255, 115))) {
        const float innerW = std::max(100.0f, ImGui::GetContentRegionAvail().x);
        const float innerH = std::max(120.0f, ImGui::GetContentRegionAvail().y);
        const float startBtnH = std::max(btnH, UIManager::dp(ctx, 50.0f));
        const float footerReserve = startBtnH + UIManager::dp(ctx, 12.0f);
        const float scrollAreaH = std::max(UIManager::dp(ctx, 100.0f), innerH - footerReserve);

        if (ImGui::BeginChild("##MapModeScrollArea", ImVec2(innerW, scrollAreaH), false)) {
            const float availW = std::max(100.0f, ImGui::GetContentRegionAvail().x);
            const float mapStripH = std::max(UIManager::dp(ctx, 132.0f), scrollAreaH * 0.54f);

            // 1. Horizontal Swipeable World Cards
            UIManager::drawNeonHeading("SELECT WORLD  (LIVE 3D PREVIEW)");

            if (ImGui::BeginChild("##MapCardsScroll",
                                  ImVec2(availW, mapStripH),
                                  false,
                                  ImGuiWindowFlags_HorizontalScrollbar)) {
                if (ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
                    ImGui::IsMouseDragging(0, 6.0f)) {
                    ImGui::SetScrollX(ImGui::GetScrollX() - ImGui::GetIO().MouseDelta.x);
                }

                const auto& maps = Catalog::maps();
                const float cardW = std::clamp(UIManager::dp(ctx, 240.0f),
                                               UIManager::dp(ctx, 196.0f),
                                               UIManager::dp(ctx, 290.0f));
                const float scrollbarH = ImGui::GetStyle().ScrollbarSize;
                const float cardH = std::max(UIManager::dp(ctx, 110.0f),
                                             mapStripH - scrollbarH - UIManager::dp(ctx, 6.0f));
                const float cardGap = UIManager::dp(ctx, 12.0f);
                const float radius = UIManager::dp(ctx, 12.0f);
                ImDrawList* draw = ImGui::GetWindowDrawList();

                for (std::size_t i = 0; i < maps.size(); ++i) {
                    const MapSpec& spec = maps[i];
                    const bool unlocked = (ctx.profile != nullptr)
                                              ? ProgressionSystem::isMapUnlocked(*ctx.profile, spec.id)
                                              : (spec.unlockCost == 0u);
                    const bool equipped =
                        (ctx.profile != nullptr) && (ctx.profile->equipped.mapId == spec.stringId);
                    const bool previewing = (ctx.previewMapId == spec.id);

                    ImGui::PushID(static_cast<int>(i));
                    const ImVec2 p0 = ImGui::GetCursorScreenPos();
                    const ImVec2 p1(p0.x + cardW, p0.y + cardH);

                    const ImU32 topCol = previewing ? IM_COL32(42, 22, 74, 222) : IM_COL32(20, 26, 54, 205);
                    const ImU32 botCol = previewing ? IM_COL32(20, 12, 44, 232) : IM_COL32(11, 14, 32, 220);
                    const ImU32 borderCol = previewing ? IM_COL32(255, 52, 155, 225)
                                                       : (unlocked ? IM_COL32(115, 210, 255, 95)
                                                                   : IM_COL32(130, 140, 170, 75));
                    UIManager::drawGlassCard(draw,
                                             p0,
                                             p1,
                                             radius,
                                             topCol,
                                             botCol,
                                             borderCol,
                                             previewing ? 1.65f : 1.1f,
                                             previewing);

                    // Signature horizon accent gradient stripe inside top of world card
                    ImU32 accL = 0u;
                    ImU32 accR = 0u;
                    mapAccentGradient(spec.id, accL, accR);
                    const float stripeInset = UIManager::dp(ctx, 12.0f);
                    draw->AddRectFilledMultiColor(
                        ImVec2(p0.x + stripeInset, p0.y + UIManager::dp(ctx, 4.0f)),
                        ImVec2(p1.x - stripeInset, p0.y + UIManager::dp(ctx, 7.0f)),
                        accL,
                        accR,
                        accR,
                        accL);

                    const float hitH = unlocked
                                           ? cardH
                                           : std::max(UIManager::dp(ctx, 44.0f),
                                                      cardH - btnH - UIManager::dp(ctx, 12.0f));
                    if (ImGui::InvisibleButton("##SelectMapCard", ImVec2(cardW, hitH))) {
                        ctx.previewMapId = spec.id;
                        ctx.previewLoadoutChanged = true;
                    }

                    const float padX = UIManager::dp(ctx, 14.0f);
                    const float titlePx = baseFont * 1.00f;
                    draw->AddText(disp,
                                  titlePx,
                                  ImVec2(p0.x + padX, p0.y + UIManager::dp(ctx, 13.0f)),
                                  previewing ? IM_COL32(255, 232, 248, 255) : IM_COL32(244, 250, 255, 255),
                                  spec.displayName);

                    ImGui::SetCursorScreenPos(
                        ImVec2(p0.x + padX, p0.y + UIManager::dp(ctx, 16.0f) + titlePx));
                    ImGui::PushTextWrapPos(p1.x - padX);
                    ImGui::TextColored(ImVec4(0.75f, 0.85f, 0.96f, 0.90f), "%s", spec.description);
                    ImGui::PopTextWrapPos();

                    if (!unlocked) {
                        const float unlockBtnY = p1.y - btnH - UIManager::dp(ctx, 8.0f);
                        char unlockLbl[48];
                        std::snprintf(unlockLbl, sizeof(unlockLbl), "UNLOCK %u CR", spec.unlockCost);
                        const bool canAfford =
                            (ctx.profile != nullptr) && (ctx.profile->credits >= spec.unlockCost);
                        ImGui::SetCursorScreenPos(ImVec2(p0.x + padX, unlockBtnY));
                        if (UIManager::neonButton(unlockLbl,
                                                  ImVec2(cardW - padX * 2.0f, btnH),
                                                  true,
                                                  canAfford,
                                                  NeonIcon::Lock)) {
                            if (ProgressionSystem::unlockMap(*ctx.profile, spec.id)) {
                                ProgressionSystem::equipMap(*ctx.profile, spec.id);
                                ctx.previewMapId = spec.id;
                                ctx.previewLoadoutChanged = true;
                                ctx.saveProfileRequested = true;
                            }
                        }
                    } else {
                        const char* badge = previewing ? "SELECTED"
                                                       : (equipped ? "EQUIPPED" : "UNLOCKED");
                        const float bPx = baseFont * 0.74f;
                        const ImVec2 bSz = disp->CalcTextSizeA(bPx, 256.0f, 0.0f, badge);
                        const float pillH = UIManager::dp(ctx, 22.0f);
                        const ImVec2 bp0(p0.x + padX, p1.y - pillH - UIManager::dp(ctx, 10.0f));
                        const ImVec2 bp1(bp0.x + bSz.x + UIManager::dp(ctx, 18.0f), bp0.y + pillH);
                        UIManager::drawPillBadge(draw,
                                                 bp0,
                                                 bp1,
                                                 previewing ? IM_COL32(0, 120, 155, 195) : IM_COL32(16, 48, 42, 185),
                                                 previewing ? IM_COL32(0, 244, 255, 220) : IM_COL32(55, 240, 175, 170),
                                                 badge,
                                                 previewing ? IM_COL32(235, 252, 255, 255) : IM_COL32(120, 255, 200, 245),
                                                 bPx);
                    }

                    ImGui::SetCursorScreenPos(ImVec2(p1.x, p0.y));
                    ImGui::Dummy(ImVec2(cardGap, cardH));
                    ImGui::PopID();
                }
            }
            ImGui::EndChild();

            ImGui::Spacing();

            // 2. 4-Way Race Mode Cards
            UIManager::drawNeonHeading("RACE MODE");

            const float modeGap = UIManager::dp(ctx, 10.0f);
            const float modeW = (availW - modeGap * 3.0f) / 4.0f;
            const float modeH = std::max(btnH + UIManager::dp(ctx, 18.0f), UIManager::dp(ctx, 72.0f));
            const float modeRadius = UIManager::dp(ctx, 11.0f);
            const ImVec2 modeStart = ImGui::GetCursorScreenPos();
            ImDrawList* draw = ImGui::GetWindowDrawList();

            for (std::size_t m = 0; m < kRaceModeCount; ++m) {
                const RaceModeConfig cfg = getRaceModeConfig(raceModeFromIndex(m));
                const bool selected = (ctx.selectedRaceMode == cfg.id);

                ImGui::PushID(static_cast<int>(m));
                const ImVec2 mp0(modeStart.x + static_cast<float>(m) * (modeW + modeGap), modeStart.y);
                const ImVec2 mp1(mp0.x + modeW, mp0.y + modeH);
                ImGui::SetCursorScreenPos(mp0);

                if (ImGui::InvisibleButton("##ModePill", ImVec2(modeW, modeH))) {
                    ctx.selectedRaceMode = cfg.id;
                }

                const bool hovered = ImGui::IsItemHovered();
                const ImU32 topCol = selected ? IM_COL32(148, 22, 98, 228)
                                              : (hovered ? IM_COL32(34, 44, 88, 220) : IM_COL32(20, 26, 54, 205));
                const ImU32 botCol = selected ? IM_COL32(66, 12, 72, 236)
                                              : (hovered ? IM_COL32(18, 24, 52, 230) : IM_COL32(11, 14, 32, 220));
                const ImU32 borderCol = selected ? IM_COL32(255, 64, 165, 240)
                                                 : (hovered ? IM_COL32(0, 240, 255, 200) : IM_COL32(115, 210, 255, 85));
                UIManager::drawGlassCard(draw,
                                         mp0,
                                         mp1,
                                         modeRadius,
                                         topCol,
                                         botCol,
                                         borderCol,
                                         selected ? 1.65f : 1.05f,
                                         selected || hovered);

                const float px = mp0.x + UIManager::dp(ctx, 12.0f);
                draw->AddText(disp,
                              baseFont * 0.96f,
                              ImVec2(px, mp0.y + UIManager::dp(ctx, 9.0f)),
                              selected ? IM_COL32(255, 235, 248, 255) : IM_COL32(242, 248, 255, 255),
                              cfg.name);

                char multBuf[64];
                std::snprintf(multBuf,
                              sizeof(multBuf),
                              "%.2fx SPD  ·  %.2fx REWARD",
                              cfg.speedMultiplier,
                              cfg.creditMultiplier);
                draw->AddText(body,
                              baseFont * 0.86f,
                              ImVec2(px, mp0.y + UIManager::dp(ctx, 12.0f) + baseFont),
                              selected ? IM_COL32(140, 244, 255, 245) : IM_COL32(0, 240, 255, 220),
                              multBuf);

                draw->AddText(body,
                              baseFont * 0.82f,
                              ImVec2(px, mp0.y + UIManager::dp(ctx, 14.0f) + baseFont * 1.95f),
                              IM_COL32(196, 212, 236, 220),
                              modeRuleSummary(cfg.id));

                ImGui::PopID();
            }

            ImGui::SetCursorScreenPos(ImVec2(modeStart.x, modeStart.y + modeH));
            ImGui::Dummy(ImVec2(availW, UIManager::dp(ctx, 4.0f)));
        }
        ImGui::EndChild();

        ImGui::Separator();
        ImGui::Spacing();

        // 3. Pinned Bottom Action Bar
        const bool previewUnlocked =
            (ctx.profile != nullptr)
                ? ProgressionSystem::isMapUnlocked(*ctx.profile, ctx.previewMapId)
                : (ctx.previewMapId == MapId::OutrunSunset);

        const float startBtnW = UIManager::dp(ctx, 210.0f);
        const float changeBtnW = UIManager::dp(ctx, 174.0f);
        const ImVec2 footPos = ImGui::GetCursorScreenPos();

        ImGui::SetCursorScreenPos(
            ImVec2(footPos.x, footPos.y + (startBtnH - ImGui::GetTextLineHeight()) * 0.5f));
        char trackInfo[128];
        std::snprintf(trackInfo,
                      sizeof(trackInfo),
                      "%s  ·  %.0f BPM%s",
                      ctx.selectedTrackTitle.empty() ? "Neon Horizon" : ctx.selectedTrackTitle.c_str(),
                      ctx.activeTrackBpm,
                      previewUnlocked ? "" : "  ·  LOCKED WORLD");
        ImGui::TextColored(
            previewUnlocked ? ImVec4(0.55f, 0.94f, 1.0f, 1.0f) : ImVec4(1.0f, 0.72f, 0.25f, 1.0f),
            "%s",
            trackInfo);

        const float rightEdge = footPos.x + innerW;
        ImGui::SetCursorScreenPos(
            ImVec2(rightEdge - startBtnW - UIManager::dp(ctx, 10.0f) - changeBtnW, footPos.y));
        if (UIManager::neonButton("CHANGE TRACK", ImVec2(changeBtnW, startBtnH), false, true, NeonIcon::Music)) {
            ctx.requestScreen(ScreenId::MusicHub);
        }

        ImGui::SetCursorScreenPos(ImVec2(rightEdge - startBtnW, footPos.y));
        if (UIManager::neonButton("START RACE", ImVec2(startBtnW, startBtnH), true, previewUnlocked, NeonIcon::Play)) {
            if (ctx.profile != nullptr) {
                ProgressionSystem::equipMap(*ctx.profile, ctx.previewMapId);
                ctx.saveProfileRequested = true;
            }
            ctx.startRaceRequested = true;
            ctx.requestScreen(ScreenId::Playing);
        }
    }
    UIManager::endNeonPanel();
}

}  // namespace neon
