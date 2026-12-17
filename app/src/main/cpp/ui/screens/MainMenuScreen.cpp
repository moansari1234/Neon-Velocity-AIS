#include "ui/screens/MainMenuScreen.hpp"

#include "gameplay/Catalog.hpp"
#include "gameplay/RaceMode.hpp"
#include "progression/ProgressionSystem.hpp"
#include "ui/UIManager.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace neon {

namespace {

void formatCommas(uint64_t val, char* outBuf, std::size_t cap) noexcept {
    if (!outBuf || cap == 0u) {
        return;
    }
    char raw[32];
    const int len = std::snprintf(raw, sizeof(raw), "%llu", static_cast<unsigned long long>(val));
    if (len <= 0) {
        std::snprintf(outBuf, cap, "0");
        return;
    }
    char rev[44];
    std::size_t r = 0u;
    int digits = 0;
    for (int i = len - 1; i >= 0 && r + 1u < sizeof(rev); --i) {
        if (digits > 0 && (digits % 3) == 0) {
            rev[r++] = ',';
        }
        rev[r++] = raw[i];
        ++digits;
    }
    const std::size_t outLen = std::min(r, cap - 1u);
    for (std::size_t i = 0; i < outLen; ++i) {
        outBuf[i] = rev[r - 1u - i];
    }
    outBuf[outLen] = '\0';
}

bool drawFloatingNavCard(const ScreenContext& ctx,
                         const char* id,
                         const char* title,
                         const char* subtitle,
                         NeonIcon icon,
                         const ImVec2& size,
                         bool primary) noexcept {
    const bool clicked = ImGui::InvisibleButton(id, size);
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();
    const ImVec2 p0 = ImGui::GetItemRectMin();
    const ImVec2 p1 = ImGui::GetItemRectMax();
    ImDrawList* draw = ImGui::GetWindowDrawList();

    ImU32 topCol = IM_COL32(20, 26, 56, 198);
    ImU32 botCol = IM_COL32(10, 13, 30, 218);
    ImU32 borderCol = IM_COL32(115, 215, 255, 110);
    ImU32 iconBgCol = IM_COL32(16, 26, 58, 235);
    ImU32 iconBorderCol = IM_COL32(0, 240, 255, 180);
    ImU32 iconFgCol = IM_COL32(0, 244, 255, 255);
    ImU32 subCol = IM_COL32(170, 212, 240, 220);

    if (primary) {
        topCol = held ? IM_COL32(0, 162, 204, 238)
                      : (hovered ? IM_COL32(240, 32, 138, 236) : IM_COL32(192, 20, 110, 226));
        botCol = held ? IM_COL32(14, 102, 168, 242)
                      : (hovered ? IM_COL32(118, 18, 106, 238) : IM_COL32(82, 14, 88, 232));
        borderCol = held ? IM_COL32(120, 250, 255, 255) : IM_COL32(255, 84, 176, 240);
        iconBgCol = IM_COL32(255, 255, 255, 36);
        iconBorderCol = IM_COL32(255, 210, 240, 210);
        iconFgCol = IM_COL32(255, 255, 255, 255);
        subCol = IM_COL32(255, 216, 238, 238);
    } else if (held) {
        topCol = IM_COL32(98, 24, 92, 232);
        botCol = IM_COL32(48, 14, 58, 236);
        borderCol = IM_COL32(255, 72, 168, 235);
        iconBorderCol = IM_COL32(255, 92, 180, 245);
        iconFgCol = IM_COL32(255, 160, 220, 255);
    } else if (hovered) {
        topCol = IM_COL32(34, 46, 94, 224);
        botCol = IM_COL32(18, 24, 56, 232);
        borderCol = IM_COL32(0, 246, 255, 230);
        iconBorderCol = IM_COL32(0, 250, 255, 245);
    }

    const float radius = std::clamp(size.y * 0.24f, UIManager::dp(ctx, 10.0f), UIManager::dp(ctx, 15.0f));
    UIManager::drawGlassCard(draw,
                             p0,
                             p1,
                             radius,
                             topCol,
                             botCol,
                             borderCol,
                             held ? 1.8f : (primary ? 1.55f : 1.15f),
                             primary || hovered || held);

    // Subtle left edge accent bar on active/primary card
    if (primary || hovered) {
        const float barPad = UIManager::dp(ctx, 10.0f);
        draw->AddRectFilled(
            ImVec2(p0.x + UIManager::dp(ctx, 4.0f), p0.y + barPad),
            ImVec2(p0.x + UIManager::dp(ctx, 7.0f), p1.y - barPad),
            primary ? IM_COL32(0, 245, 255, 245) : IM_COL32(0, 240, 255, 220),
            1.5f);
    }

    // Circular icon badge on the left
    const float badgeR = std::clamp(size.y * 0.28f, UIManager::dp(ctx, 14.0f), UIManager::dp(ctx, 20.0f));
    const ImVec2 iconCenter(p0.x + UIManager::dp(ctx, 16.0f) + badgeR, (p0.y + p1.y) * 0.5f);
    draw->AddCircleFilled(iconCenter, badgeR, iconBgCol, 24);
    draw->AddCircle(iconCenter, badgeR, iconBorderCol, 24, 1.2f);
    UIManager::drawVectorIcon(draw,
                              icon,
                              ImVec2(iconCenter.x + (icon == NeonIcon::Play ? UIManager::dp(ctx, 1.2f) : 0.0f),
                                     iconCenter.y),
                              badgeR * 0.54f,
                              iconFgCol,
                              1.8f);

    // Right chevron cue
    const float chevX = p1.x - UIManager::dp(ctx, 18.0f);
    UIManager::drawVectorIcon(draw,
                              NeonIcon::ForwardChevron,
                              ImVec2(chevX, (p0.y + p1.y) * 0.5f),
                              UIManager::dp(ctx, 6.5f),
                              primary ? IM_COL32(255, 255, 255, 215) : IM_COL32(140, 210, 245, 160),
                              1.7f);

    // Display title (Orbitron) + crisp Rajdhani subtitle
    ImFont* disp = UIManager::displayFont();
    ImFont* body = UIManager::bodyFont();
    const float baseSize = ImGui::GetFontSize();
    const float titlePx = baseSize * (primary ? 1.18f : 0.98f);
    const float subPx = baseSize * 0.84f;

    const float textX = iconCenter.x + badgeR + UIManager::dp(ctx, 13.0f);
    const float maxTextW = std::max(40.0f, chevX - UIManager::dp(ctx, 12.0f) - textX);
    const ImVec2 tSize = disp->CalcTextSizeA(titlePx, maxTextW, 0.0f, title);
    const ImVec2 sSize = body->CalcTextSizeA(subPx, maxTextW, 0.0f, subtitle);
    const float lineGap = UIManager::dp(ctx, 2.0f);
    const float totalH = tSize.y + sSize.y + lineGap;
    const float startY = p0.y + (size.y - totalH) * 0.5f;

    draw->AddText(disp,
                  titlePx,
                  ImVec2(textX + 1.0f, startY + 1.0f),
                  IM_COL32(4, 6, 14, 175),
                  title);
    draw->AddText(disp, titlePx, ImVec2(textX, startY), IM_COL32(248, 252, 255, 255), title);

    draw->PushClipRect(ImVec2(textX, startY + tSize.y),
                       ImVec2(textX + maxTextW, p1.y - UIManager::dp(ctx, 4.0f)),
                       true);
    draw->AddText(body, subPx, ImVec2(textX, startY + tSize.y + lineGap), subCol, subtitle);
    draw->PopClipRect();

    return clicked;
}

}  // namespace

void MainMenuScreen::onEnter(ScreenContext& ctx) noexcept {
    if (ctx.profile != nullptr) {
        if (const auto v = Catalog::findVehicleByStringId(ctx.profile->equipped.vehicleId)) {
            ctx.previewVehicleId = *v;
        }
        if (const auto m = Catalog::findMapByStringId(ctx.profile->equipped.mapId)) {
            ctx.previewMapId = *m;
        }
        if (const auto p = Catalog::findPaletteByStringId(ctx.profile->equipped.paletteId)) {
            ctx.previewPaletteId = *p;
        }
        ctx.previewLoadoutChanged = true;
    }
}

void MainMenuScreen::onExit(ScreenContext& /*ctx*/) noexcept {
}

void MainMenuScreen::render(ScreenContext& ctx) {
    const float w = std::max(1.0f, ctx.viewportWidth);
    const float h = std::max(1.0f, ctx.viewportHeight);
    const float margin = UIManager::dp(ctx, 16.0f);
    const float minBtnH = UIManager::touchMinHeight(ctx);

    const uint32_t level = (ctx.profile != nullptr) ? std::max<uint32_t>(1u, ctx.profile->level) : 1u;
    const uint64_t xp = (ctx.profile != nullptr) ? ctx.profile->xp : 0ull;
    const uint64_t credits = (ctx.profile != nullptr) ? ctx.profile->credits : 0ull;
    const uint64_t xpReq = std::max<uint64_t>(1ull, ProgressionSystem::xpRequiredForLevel(level));
    const float xpFrac = std::clamp(static_cast<float>(xp) / static_cast<float>(xpReq), 0.0f, 1.0f);
    const char* milestone = ProgressionSystem::milestoneTitleForLevel(level);

    ImFont* disp = UIManager::displayFont();
    ImFont* body = UIManager::bodyFont();
    const float baseFont = ImGui::GetFontSize();

    // -------------------------------------------------------------------------
    // 1. Top-Left Floating Driver Level Ring & XP Capsule (non-intrusive)
    // -------------------------------------------------------------------------
    const float ringR = UIManager::dp(ctx, 22.0f);
    const float driverWinW = std::min(w * 0.48f, UIManager::dp(ctx, 285.0f));
    const float driverWinH = ringR * 2.0f + UIManager::dp(ctx, 8.0f);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    if (UIManager::beginNeonPanel("##MainMenuDriverPill",
                                  ImVec2(margin, margin),
                                  ImVec2(driverWinW, driverWinH),
                                  ImVec2(0.0f, 0.0f),
                                  ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar |
                                      ImGuiWindowFlags_NoScrollWithMouse,
                                  ctx,
                                  false)) {
        const ImVec2 winPos = ImGui::GetWindowPos();
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 ringCenter(winPos.x + ringR + UIManager::dp(ctx, 2.0f),
                                winPos.y + driverWinH * 0.5f);

        const float pillH = UIManager::dp(ctx, 38.0f);
        const ImVec2 pillP0(ringCenter.x + ringR * 0.35f, ringCenter.y - pillH * 0.5f);
        const ImVec2 pillP1(winPos.x + driverWinW, ringCenter.y + pillH * 0.5f);
        UIManager::drawGlassCard(draw,
                                 pillP0,
                                 pillP1,
                                 pillH * 0.5f,
                                 IM_COL32(20, 28, 60, 198),
                                 IM_COL32(10, 14, 32, 218),
                                 IM_COL32(0, 240, 255, 115),
                                 1.15f,
                                 false);

        // Gradient circular level ring matching HUD aesthetic
        draw->AddCircleFilled(ringCenter, ringR, IM_COL32(14, 20, 44, 236), 32);
        constexpr int kSegs = 32;
        const float ringStroke = UIManager::dp(ctx, 2.8f);
        const float rStroke = ringR - ringStroke * 0.5f;
        for (int s = 0; s < kSegs; ++s) {
            const float a0 = (static_cast<float>(s) / static_cast<float>(kSegs)) * 6.2831853f - 1.570796f;
            const float a1 = (static_cast<float>(s + 1) / static_cast<float>(kSegs)) * 6.2831853f - 1.570796f;
            const float blend = 0.5f + 0.5f * std::cos(a0);
            const ImU32 c = IM_COL32(static_cast<int>(255.0f * blend),
                                     static_cast<int>(236.0f * (1.0f - blend) + 36.0f * blend),
                                     static_cast<int>(255.0f * (1.0f - blend) + 165.0f * blend),
                                     240);
            draw->AddLine(ImVec2(ringCenter.x + std::cos(a0) * rStroke, ringCenter.y + std::sin(a0) * rStroke),
                          ImVec2(ringCenter.x + std::cos(a1) * rStroke, ringCenter.y + std::sin(a1) * rStroke),
                          c,
                          ringStroke);
        }

        char lvNum[16];
        std::snprintf(lvNum, sizeof(lvNum), "%u", static_cast<unsigned int>(level));
        const float lvPx = baseFont * 1.02f;
        const ImVec2 lvSz = disp->CalcTextSizeA(lvPx, 256.0f, 0.0f, lvNum);
        draw->AddText(disp,
                      lvPx,
                      ImVec2(ringCenter.x - lvSz.x * 0.5f, ringCenter.y - lvSz.y * 0.5f),
                      IM_COL32(246, 252, 255, 255),
                      lvNum);

        // Milestone title + slim XP bar inside pill
        const float innerX0 = ringCenter.x + ringR + UIManager::dp(ctx, 10.0f);
        const float innerX1 = pillP1.x - UIManager::dp(ctx, 14.0f);
        const char* rankTitle = milestone ? milestone : "Rookie";
        const float titlePx = baseFont * 0.88f;
        draw->AddText(disp,
                      titlePx,
                      ImVec2(innerX0, pillP0.y + UIManager::dp(ctx, 6.0f)),
                      IM_COL32(236, 248, 255, 248),
                      rankTitle);

        const float barY0 = pillP1.y - UIManager::dp(ctx, 11.0f);
        const float barH = UIManager::dp(ctx, 5.0f);
        const float barW = std::max(24.0f, innerX1 - innerX0);
        draw->AddRectFilled(ImVec2(innerX0, barY0),
                            ImVec2(innerX0 + barW, barY0 + barH),
                            IM_COL32(20, 28, 56, 210),
                            barH * 0.5f);
        if (xpFrac > 0.02f) {
            draw->AddRectFilledMultiColor(
                ImVec2(innerX0, barY0),
                ImVec2(innerX0 + barW * xpFrac, barY0 + barH),
                IM_COL32(0, 240, 255, 245),
                IM_COL32(255, 36, 142, 245),
                IM_COL32(255, 36, 142, 245),
                IM_COL32(0, 240, 255, 245));
        }
    }
    UIManager::endNeonPanel();

    // -------------------------------------------------------------------------
    // 2. Top-Center Subtle Brand Mark (clear of center 3D horizon/sun) &
    //    Top-Right Beat Credits Pill + Quick Settings Icon Button (>= 48dp)
    // -------------------------------------------------------------------------
    char credRaw[32];
    formatCommas(credits, credRaw, sizeof(credRaw));
    char credBuf[48];
    std::snprintf(credBuf, sizeof(credBuf), "%s CR", credRaw);

    const float credPx = baseFont * 0.94f;
    const ImVec2 credSz = disp->CalcTextSizeA(credPx, 512.0f, 0.0f, credBuf);
    const float credPillW = credSz.x + UIManager::dp(ctx, 40.0f);
    const float gearBtnW = minBtnH;
    const float topRightGap = UIManager::dp(ctx, 10.0f);
    const float topRightW = credPillW + topRightGap + gearBtnW;
    const float topRightH = minBtnH;

    if (UIManager::beginNeonPanel("##MainMenuTopRight",
                                  ImVec2(w - margin, margin),
                                  ImVec2(topRightW, topRightH),
                                  ImVec2(1.0f, 0.0f),
                                  ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar |
                                      ImGuiWindowFlags_NoScrollWithMouse,
                                  ctx,
                                  true)) {
        const ImVec2 winPos = ImGui::GetWindowPos();
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const float pillH = UIManager::dp(ctx, 38.0f);
        const float pillY0 = winPos.y + (topRightH - pillH) * 0.5f;
        const float pillY1 = pillY0 + pillH;

        UIManager::drawGlassCard(draw,
                                 ImVec2(winPos.x, pillY0),
                                 ImVec2(winPos.x + credPillW, pillY1),
                                 pillH * 0.5f,
                                 IM_COL32(40, 30, 16, 206),
                                 IM_COL32(18, 14, 14, 222),
                                 IM_COL32(255, 212, 62, 170),
                                 1.2f,
                                 false);
        UIManager::drawVectorIcon(draw,
                                  NeonIcon::Sparkle,
                                  ImVec2(winPos.x + UIManager::dp(ctx, 17.0f), (pillY0 + pillY1) * 0.5f),
                                  UIManager::dp(ctx, 7.0f),
                                  IM_COL32(255, 214, 58, 255));
        draw->AddText(disp,
                      credPx,
                      ImVec2(winPos.x + UIManager::dp(ctx, 29.0f), pillY0 + (pillH - credSz.y) * 0.5f),
                      IM_COL32(255, 224, 96, 255),
                      credBuf);

        ImGui::SetCursorPos(ImVec2(credPillW + topRightGap, 0.0f));
        if (UIManager::neonButton("##QuickSettingsBtn",
                                  ImVec2(gearBtnW, topRightH),
                                  false,
                                  true,
                                  NeonIcon::Gear)) {
            ctx.settingsReturnScreen = ScreenId::MainMenu;
            ctx.requestScreen(ScreenId::Settings);
        }
    }
    UIManager::endNeonPanel();

    // -------------------------------------------------------------------------
    // 3. Left-Docked Vertical Arcade Navigation Stack
    //    Leaves the live 3D car, reflections, and glowing sun unobstructed!
    // -------------------------------------------------------------------------
    const VehicleSpec& vSpec = Catalog::vehicle(ctx.previewVehicleId);
    const MapSpec& mSpec = Catalog::map(ctx.previewMapId);
    const PaletteSpec& pSpec = Catalog::palette(ctx.previewPaletteId);
    const RaceModeConfig modeCfg = getRaceModeConfig(ctx.selectedRaceMode);
    const char* trackName =
        ctx.selectedTrackTitle.empty() ? "Neon Horizon" : ctx.selectedTrackTitle.c_str();

    const float stackTop = margin + std::max(driverWinH, topRightH) + UIManager::dp(ctx, 14.0f);
    const float stackBot = h - margin;
    const float availH = std::max(minBtnH * 4.0f, stackBot - stackTop);

    const float stackW = std::clamp(w * 0.34f, UIManager::dp(ctx, 245.0f), UIManager::dp(ctx, 370.0f));
    const float cardGap = UIManager::dp(ctx, 10.0f);
    const float heroH = std::clamp(availH * 0.27f, minBtnH + UIManager::dp(ctx, 14.0f), UIManager::dp(ctx, 78.0f));
    const float itemH = std::clamp((availH - heroH - cardGap * 3.0f) / 3.0f,
                                   minBtnH + UIManager::dp(ctx, 4.0f),
                                   UIManager::dp(ctx, 64.0f));
    const float totalStackH = heroH + itemH * 3.0f + cardGap * 3.0f;
    const float stackCenterY = stackTop + availH * 0.5f;

    if (UIManager::beginNeonPanel("##MainMenuLeftStack",
                                  ImVec2(margin, stackCenterY),
                                  ImVec2(stackW, totalStackH),
                                  ImVec2(0.0f, 0.5f),
                                  ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar |
                                      ImGuiWindowFlags_NoScrollWithMouse,
                                  ctx,
                                  true)) {
        char playSub[96];
        std::snprintf(playSub,
                      sizeof(playSub),
                      "Music Hub  ·  %.28s (%.0f BPM)",
                      trackName,
                      ctx.activeTrackBpm);
        char garageSub[96];
        std::snprintf(garageSub, sizeof(garageSub), "%s  ·  %s", vSpec.displayName, pSpec.displayName);
        char mapSub[96];
        std::snprintf(mapSub, sizeof(mapSub), "%s  ·  %s Mode", mSpec.displayName, modeCfg.name);

        ImGui::SetCursorPos(ImVec2(0.0f, 0.0f));
        if (drawFloatingNavCard(ctx,
                                "##NavPlay",
                                "PLAY",
                                playSub,
                                NeonIcon::Play,
                                ImVec2(stackW, heroH),
                                true)) {
            ctx.requestScreen(ScreenId::MusicHub);
        }

        ImGui::SetCursorPos(ImVec2(0.0f, heroH + cardGap));
        if (drawFloatingNavCard(ctx,
                                "##NavGarage",
                                "GARAGE",
                                garageSub,
                                NeonIcon::Car,
                                ImVec2(stackW, itemH),
                                false)) {
            ctx.requestScreen(ScreenId::Garage);
        }

        ImGui::SetCursorPos(ImVec2(0.0f, heroH + itemH + cardGap * 2.0f));
        if (drawFloatingNavCard(ctx,
                                "##NavWorlds",
                                "WORLDS & MODES",
                                mapSub,
                                NeonIcon::Globe,
                                ImVec2(stackW, itemH),
                                false)) {
            ctx.requestScreen(ScreenId::MapMode);
        }

        ImGui::SetCursorPos(ImVec2(0.0f, heroH + itemH * 2.0f + cardGap * 3.0f));
        if (drawFloatingNavCard(ctx,
                                "##NavSettings",
                                "SETTINGS",
                                "Controls  ·  Audio Sync  ·  Graphics",
                                NeonIcon::Sliders,
                                ImVec2(stackW, itemH),
                                false)) {
            ctx.settingsReturnScreen = ScreenId::MainMenu;
            ctx.requestScreen(ScreenId::Settings);
        }
    }
    UIManager::endNeonPanel();

    // -------------------------------------------------------------------------
    // 4. Bottom-Right Floating Active Track & Quick-Race Dock
    // -------------------------------------------------------------------------
    const float freeRightW = w - (margin * 2.0f + stackW + UIManager::dp(ctx, 20.0f));
    if (freeRightW >= UIManager::dp(ctx, 210.0f)) {
        const float dockW = std::min(freeRightW, UIManager::dp(ctx, 325.0f));
        const float dockH = std::max(minBtnH + UIManager::dp(ctx, 16.0f), UIManager::dp(ctx, 64.0f));

        if (UIManager::beginNeonPanel("##MainMenuQuickDock",
                                      ImVec2(w - margin, h - margin),
                                      ImVec2(dockW, dockH),
                                      ImVec2(1.0f, 1.0f),
                                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar |
                                          ImGuiWindowFlags_NoScrollWithMouse,
                                      ctx,
                                      true)) {
            const ImVec2 winPos = ImGui::GetWindowPos();
            ImDrawList* draw = ImGui::GetWindowDrawList();
            UIManager::drawGlassCard(draw,
                                     winPos,
                                     ImVec2(winPos.x + dockW, winPos.y + dockH),
                                     dockH * 0.28f,
                                     IM_COL32(20, 26, 56, 198),
                                     IM_COL32(10, 13, 30, 218),
                                     IM_COL32(115, 215, 255, 110),
                                     1.15f,
                                     false);

            const float quickW = std::clamp(dockW * 0.36f, UIManager::dp(ctx, 98.0f), UIManager::dp(ctx, 126.0f));
            const float padInner = UIManager::dp(ctx, 8.0f);
            const float infoX = winPos.x + UIManager::dp(ctx, 14.0f);
            const float infoMaxW = std::max(40.0f, dockW - quickW - padInner - UIManager::dp(ctx, 20.0f));

            const char* eqHeader = "NOW PLAYING";
            const float eqPx = baseFont * 0.72f;
            draw->AddText(disp,
                          eqPx,
                          ImVec2(infoX, winPos.y + UIManager::dp(ctx, 9.0f)),
                          IM_COL32(0, 240, 255, 220),
                          eqHeader);

            // Subtle 6-bar mini equalizer next to NOW PLAYING label
            if (ctx.liveSpectrum != nullptr) {
                const ImVec2 hdrSz = disp->CalcTextSizeA(eqPx, 256.0f, 0.0f, eqHeader);
                const float eqX0 = infoX + hdrSz.x + UIManager::dp(ctx, 8.0f);
                const float eqBaseY = winPos.y + UIManager::dp(ctx, 9.0f) + hdrSz.y;
                const float eqMaxH = hdrSz.y;
                for (int b = 0; b < 6; ++b) {
                    const float lvl = std::clamp(ctx.liveSpectrum->bands[static_cast<std::size_t>(b * 3)], 0.12f, 1.0f);
                    const float bh = std::max(UIManager::dp(ctx, 2.0f), lvl * eqMaxH);
                    const float bx = eqX0 + static_cast<float>(b) * UIManager::dp(ctx, 4.5f);
                    draw->AddRectFilled(
                        ImVec2(bx, eqBaseY - bh),
                        ImVec2(bx + UIManager::dp(ctx, 2.8f), eqBaseY),
                        IM_COL32(255, 64, 165, 235),
                        1.0f);
                }
            }

            char trackMeta[96];
            std::snprintf(trackMeta, sizeof(trackMeta), "%.24s · %.0f BPM", trackName, ctx.activeTrackBpm);
            const float trPx = baseFont * 0.90f;
            draw->PushClipRect(ImVec2(infoX, winPos.y + UIManager::dp(ctx, 26.0f)),
                               ImVec2(infoX + infoMaxW, winPos.y + dockH - UIManager::dp(ctx, 6.0f)),
                               true);
            draw->AddText(body,
                          trPx,
                          ImVec2(infoX, winPos.y + UIManager::dp(ctx, 28.0f)),
                          IM_COL32(242, 248, 255, 248),
                          trackMeta);
            draw->PopClipRect();

            ImGui::SetCursorPos(ImVec2(dockW - quickW - padInner, (dockH - minBtnH) * 0.5f));
            if (UIManager::neonButton("RACE##QuickRace",
                                      ImVec2(quickW, minBtnH),
                                      true,
                                      true,
                                      NeonIcon::Play)) {
                ctx.startRaceRequested = true;
                ctx.requestScreen(ScreenId::Playing);
            }
        }
        UIManager::endNeonPanel();
    }

    ImGui::PopStyleVar();
}

}  // namespace neon
