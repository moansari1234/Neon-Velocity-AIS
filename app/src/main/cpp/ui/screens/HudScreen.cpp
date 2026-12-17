#include "ui/screens/HudScreen.hpp"

#include "core/InputManager.hpp"
#include "ui/UIManager.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>

namespace neon {

namespace {

constexpr int kHudWindowFlags = ImGuiWindowFlags_NoDecoration |
                                ImGuiWindowFlags_NoSavedSettings |
                                ImGuiWindowFlags_NoFocusOnAppearing |
                                ImGuiWindowFlags_NoNav |
                                ImGuiWindowFlags_NoMove;

constexpr int kPassiveHudFlags = kHudWindowFlags | ImGuiWindowFlags_NoInputs;

constexpr ImU32 kMagentaCol = IM_COL32(255, 0, 127, 230);
constexpr ImU32 kGoldCol = IM_COL32(255, 213, 0, 235);

void formatUintCommas(uint64_t value, char* outBuf, std::size_t cap) noexcept {
    if (outBuf == nullptr || cap == 0u) {
        return;
    }
    char raw[32];
    const int len = std::snprintf(raw, sizeof(raw), "%llu", static_cast<unsigned long long>(value));
    if (len <= 0) {
        outBuf[0] = '0';
        if (cap > 1u) {
            outBuf[1] = '\0';
        }
        return;
    }

    char rev[44];
    std::size_t revLen = 0u;
    int digits = 0;
    for (int i = len - 1; i >= 0 && revLen + 1u < sizeof(rev); --i) {
        if (digits > 0 && (digits % 3) == 0) {
            rev[revLen++] = ',';
        }
        rev[revLen++] = raw[i];
        ++digits;
    }

    const std::size_t outLen = std::min(revLen, cap - 1u);
    for (std::size_t i = 0; i < outLen; ++i) {
        outBuf[i] = rev[revLen - 1u - i];
    }
    outBuf[outLen] = '\0';
}

ImVec4 prismaticColorVec(float timeSec, float alpha = 1.0f) noexcept {
    const float r = 0.55f + 0.45f * std::sin(timeSec * 5.2f);
    const float g = 0.55f + 0.45f * std::sin(timeSec * 5.2f + 2.094f);
    const float b = 0.55f + 0.45f * std::sin(timeSec * 5.2f + 4.188f);
    return ImVec4(r, g, b, alpha);
}

ImU32 prismaticColorU32(float timeSec, int alpha = 235) noexcept {
    const ImVec4 c = prismaticColorVec(timeSec, 1.0f);
    return IM_COL32(static_cast<int>(c.x * 255.0f),
                    static_cast<int>(c.y * 255.0f),
                    static_cast<int>(c.z * 255.0f),
                    alpha);
}

}  // namespace

void HudScreen::onEnter(ScreenContext& ctx) noexcept {
    (void)ctx;
    prevCombo_ = 0;
    comboPulseTimerSec_ = 0.0f;
    wasOverdrive_ = false;
    overdriveBannerTimerSec_ = 0.0f;
    tapBpmFlashSec_ = 0.0f;
}

void HudScreen::onExit(ScreenContext& ctx) noexcept {
    (void)ctx;
}

void HudScreen::render(ScreenContext& ctx) {
    const float dt = std::max(0.0f, ctx.dtSec);
    comboPulseTimerSec_ = std::max(0.0f, comboPulseTimerSec_ - dt);
    overdriveBannerTimerSec_ = std::max(0.0f, overdriveBannerTimerSec_ - dt);
    tapBpmFlashSec_ = std::max(0.0f, tapBpmFlashSec_ - dt);

    const RaceScoreState fallbackScore{};
    const RaceScoreState& s = (ctx.raceScore != nullptr) ? *ctx.raceScore : fallbackScore;
    const RaceModeConfig modeCfg = getRaceModeConfig(ctx.selectedRaceMode);

    if (s.combo > prevCombo_) {
        comboPulseTimerSec_ = 0.22f;
    }
    prevCombo_ = s.combo;

    if (s.isOverdrive && !wasOverdrive_) {
        overdriveBannerTimerSec_ = 1.25f;
    }
    wasOverdrive_ = s.isOverdrive;

    const float pad = UIManager::dp(ctx, 14.0f);
    const float minBtnH = UIManager::touchMinHeight(ctx);
    const float bassPulse = std::clamp(ctx.liveBassPulse, 0.0f, 1.0f);
    const float comboPulse = std::clamp(comboPulseTimerSec_ / 0.22f, 0.0f, 1.0f);
    const bool pipActive = youtubePipActive_ || ctx.youtubePipActive;

    // -------------------------------------------------------------------------
    // 1. Top-Left: Circular Gradient Multiplier Ring + Frosted Score Pill
    //    (non-interactive, hidden in Cinematic minimal-HUD mode)
    // -------------------------------------------------------------------------
    if (!modeCfg.isMinimalHud) {
        const float ringRadius = UIManager::dp(ctx, 27.0f) * (1.0f + 0.06f * bassPulse + 0.14f * comboPulse);
        const float ringCx = pad + ringRadius + UIManager::dp(ctx, 4.0f);
        const float ringCy = pad + ringRadius + UIManager::dp(ctx, 4.0f);
        const float winW = std::min(UIManager::dp(ctx, 290.0f), ctx.viewportWidth * 0.31f);
        const float winH = ringRadius * 2.0f + UIManager::dp(ctx, 30.0f);

        ImGui::SetNextWindowPos(ImVec2(pad, pad), ImGuiCond_Always, ImVec2(0.0f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        if (ImGui::Begin("##HudScorePanel", nullptr, kPassiveHudFlags | ImGuiWindowFlags_NoBackground)) {
            ImDrawList* draw = ImGui::GetWindowDrawList();
            ImFont* font = ImGui::GetFont();

            char scoreDigits[32];
            formatUintCommas(s.score, scoreDigits, sizeof(scoreDigits));
            const float scoreFontSz = ImGui::GetFontSize() * 1.48f;
            const ImVec2 scoreTxtSz = font->CalcTextSizeA(scoreFontSz, 1000.0f, 0.0f, scoreDigits);

            // Docked frosted glass pill extending to the right of the multiplier ring
            const float pillH = UIManager::dp(ctx, 38.0f);
            const float pillY0 = ringCy - pillH * 0.5f;
            const float pillY1 = ringCy + pillH * 0.5f;
            const float pillX0 = ringCx + ringRadius * 0.42f;
            const float pillPadR = UIManager::dp(ctx, 16.0f);
            const float pillX1 = std::min(
                pad + winW - UIManager::dp(ctx, 4.0f),
                std::max(pillX0 + UIManager::dp(ctx, 124.0f),
                         ringCx + ringRadius + UIManager::dp(ctx, 18.0f) + scoreTxtSz.x + pillPadR));

            const ImU32 pillBorder = s.isOverdrive
                                         ? prismaticColorU32(ctx.elapsedTimeSec, 225)
                                         : IM_COL32(75, 220, 255, 195);
            const ImU32 pillFill = IM_COL32(12, 20, 42, 188);
            const float chamfer = UIManager::dp(ctx, 9.0f);
            UIManager::drawChamferedRect(draw,
                                         ImVec2(pillX0, pillY0),
                                         ImVec2(pillX1, pillY1),
                                         chamfer,
                                         pillFill,
                                         pillBorder,
                                         std::max(1.2f, UIManager::dp(ctx, 1.0f)));

            // Subtle glass top highlight inside score pill
            draw->AddLine(ImVec2(pillX0 + chamfer, pillY0 + 1.5f),
                          ImVec2(pillX1 - chamfer, pillY0 + 1.5f),
                          IM_COL32(190, 245, 255, 70),
                          1.0f);

            // Glowing cyan/prismatic score text
            const float textX = ringCx + ringRadius + UIManager::dp(ctx, 14.0f);
            const float textY = ringCy - scoreTxtSz.y * 0.5f;
            const ImU32 scoreGlow = s.isOverdrive
                                        ? prismaticColorU32(ctx.elapsedTimeSec, 95)
                                        : IM_COL32(0, 230, 255, 95);
            const ImU32 scoreMain = s.isOverdrive
                                        ? prismaticColorU32(ctx.elapsedTimeSec, 255)
                                        : IM_COL32(115, 245, 255, 255);
            draw->AddText(font, scoreFontSz, ImVec2(textX + 1.0f, textY + 1.0f), IM_COL32(4, 8, 22, 190), scoreDigits);
            draw->AddText(font, scoreFontSz, ImVec2(textX, textY), scoreGlow, scoreDigits);
            draw->AddText(font, scoreFontSz, ImVec2(textX, textY), scoreMain, scoreDigits);

            // Circular frosted badge with glowing cyan-to-magenta gradient ring
            const ImVec2 center(ringCx, ringCy);
            draw->AddCircleFilled(center, ringRadius + UIManager::dp(ctx, 4.0f), IM_COL32(0, 210, 255, 36), 36);
            draw->AddCircleFilled(center, ringRadius, IM_COL32(16, 22, 46, 232), 36);
            draw->AddCircle(center, ringRadius - UIManager::dp(ctx, 5.5f), IM_COL32(150, 190, 240, 65), 32, 1.0f);

            constexpr int kRingSegs = 36;
            const float ringStroke = UIManager::dp(ctx, 3.2f);
            const float ringR = ringRadius - ringStroke * 0.5f;
            for (int seg = 0; seg < kRingSegs; ++seg) {
                const float a0 = (static_cast<float>(seg) / static_cast<float>(kRingSegs)) * 6.2831853f - 1.570796f;
                const float a1 = (static_cast<float>(seg + 1) / static_cast<float>(kRingSegs)) * 6.2831853f - 1.570796f;
                const float blend = 0.5f + 0.5f * std::cos(a0);
                ImU32 segCol;
                if (s.isOverdrive) {
                    segCol = prismaticColorU32(ctx.elapsedTimeSec + blend * 0.4f, 245);
                } else {
                    const int cr = static_cast<int>(0.0f * (1.0f - blend) + 255.0f * blend);
                    const int cg = static_cast<int>(238.0f * (1.0f - blend) + 42.0f * blend);
                    const int cb = static_cast<int>(255.0f * (1.0f - blend) + 175.0f * blend);
                    segCol = IM_COL32(cr, cg, cb, 242);
                }
                const ImVec2 pA(center.x + std::cos(a0) * ringR, center.y + std::sin(a0) * ringR);
                const ImVec2 pB(center.x + std::cos(a1) * ringR, center.y + std::sin(a1) * ringR);
                draw->AddLine(pA, pB, segCol, ringStroke);
            }

            char multBuf[16];
            std::snprintf(multBuf, sizeof(multBuf), "x%u", static_cast<unsigned int>(s.multiplier));
            const float multFontSz = ImGui::GetFontSize() * 1.30f;
            const ImVec2 multSz = font->CalcTextSizeA(multFontSz, 1000.0f, 0.0f, multBuf);
            const ImVec2 multPos(center.x - multSz.x * 0.5f, center.y - multSz.y * 0.5f);
            draw->AddText(font, multFontSz, ImVec2(multPos.x + 1.0f, multPos.y + 1.0f), IM_COL32(6, 8, 20, 210), multBuf);
            draw->AddText(font,
                          multFontSz,
                          multPos,
                          s.isOverdrive ? IM_COL32(255, 228, 85, 255) : IM_COL32(248, 252, 255, 255),
                          multBuf);

            // Subtle compact streak / overdrive caption cleanly below pill
            if (s.combo > 0u || s.isOverdrive) {
                char streakBuf[48];
                if (s.isOverdrive) {
                    std::snprintf(streakBuf, sizeof(streakBuf), "OVERDRIVE  |  %u STREAK", static_cast<unsigned int>(s.combo));
                } else {
                    std::snprintf(streakBuf, sizeof(streakBuf), "%u STREAK", static_cast<unsigned int>(s.combo));
                }
                const float subFontSz = ImGui::GetFontSize() * 0.78f;
                const ImVec2 subPos(textX, pillY1 + UIManager::dp(ctx, 4.0f));
                draw->AddText(font, subFontSz, ImVec2(subPos.x + 1.0f, subPos.y + 1.0f), IM_COL32(4, 6, 16, 190), streakBuf);
                draw->AddText(font,
                              subFontSz,
                              subPos,
                              s.isOverdrive ? IM_COL32(255, 225, 80, 240) : IM_COL32(170, 225, 255, 215),
                              streakBuf);
            }
        }
        ImGui::End();
        ImGui::PopStyleColor();
    }

    // -------------------------------------------------------------------------
    // 2. Top-Center: Frosted Capsule Progress Bar + Miniature Cyan Car + Shield
    //    (non-interactive pass-through)
    // -------------------------------------------------------------------------
    {
        const float centerW = std::min(UIManager::dp(ctx, modeCfg.isMinimalHud ? 320.0f : 400.0f),
                                       ctx.viewportWidth * (pipActive ? 0.34f : 0.40f));
        const float centerH = UIManager::dp(ctx, modeCfg.isMinimalHud ? 58.0f : 74.0f);
        const float centerX = pipActive ? (ctx.viewportWidth * 0.44f) : (ctx.viewportWidth * 0.5f);

        ImGui::SetNextWindowPos(ImVec2(centerX, pad), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(centerW, centerH), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        if (ImGui::Begin("##HudTopCenter", nullptr, kPassiveHudFlags | ImGuiWindowFlags_NoBackground)) {
            ImDrawList* draw = ImGui::GetWindowDrawList();
            ImFont* font = ImGui::GetFont();
            const ImVec2 winPos = ImGui::GetWindowPos();

            const double curSec = (ctx.raceScore != nullptr) ? s.elapsedSec : ctx.trackPlaybackSec;
            const double totSec = (s.trackDurationSec > 0.0) ? s.trackDurationSec : ctx.trackDurationSec;
            const float progress01 = (totSec > 0.0)
                                         ? std::clamp(static_cast<float>(curSec / totSec), 0.0f, 1.0f)
                                         : 0.0f;

            // Frosted capsule progress container
            const float capX0 = winPos.x + UIManager::dp(ctx, 6.0f);
            const float capX1 = winPos.x + centerW - UIManager::dp(ctx, 6.0f);
            const float capY0 = winPos.y + UIManager::dp(ctx, 4.0f);
            const float capH = UIManager::dp(ctx, 22.0f);
            const float capY1 = capY0 + capH;
            const float capRadius = capH * 0.5f;

            draw->AddRectFilled(ImVec2(capX0, capY0), ImVec2(capX1, capY1), IM_COL32(10, 14, 32, 185), capRadius);
            draw->AddRect(ImVec2(capX0, capY0), ImVec2(capX1, capY1), IM_COL32(135, 210, 255, 165), capRadius, 0, 1.2f);

            // Inner track groove + cyan-to-magenta glowing progress fill
            const float trackPadX = UIManager::dp(ctx, 10.0f);
            const float trackX0 = capX0 + trackPadX;
            const float trackX1 = capX1 - trackPadX;
            const float trackMidY = (capY0 + capY1) * 0.5f;
            const float trackH = UIManager::dp(ctx, 5.5f);
            const float trackY0 = trackMidY - trackH * 0.5f;
            const float trackY1 = trackMidY + trackH * 0.5f;
            const float trackW = std::max(1.0f, trackX1 - trackX0);

            draw->AddRectFilled(ImVec2(trackX0, trackY0), ImVec2(trackX1, trackY1), IM_COL32(25, 34, 64, 190), trackH * 0.5f);
            const float fillW = trackW * progress01;
            const float carX = trackX0 + fillW;
            if (fillW > 2.0f) {
                draw->AddRectFilledMultiColor(
                    ImVec2(trackX0, trackY0 - 1.5f),
                    ImVec2(carX, trackY1 + 1.5f),
                    IM_COL32(0, 240, 255, 65),
                    IM_COL32(255, 45, 175, 75),
                    IM_COL32(255, 45, 175, 75),
                    IM_COL32(0, 240, 255, 65));
                draw->AddRectFilledMultiColor(
                    ImVec2(trackX0, trackY0),
                    ImVec2(carX, trackY1),
                    IM_COL32(0, 245, 255, 250),
                    IM_COL32(255, 40, 170, 250),
                    IM_COL32(255, 40, 170, 250),
                    IM_COL32(0, 245, 255, 250));
            }

            // Miniature glowing cyan supercar silhouette gliding at progress position
            const float carS = UIManager::dp(ctx, 1.0f);
            const float cy = trackMidY + 1.0f * carS;
            const ImVec2 carBody[8] = {
                ImVec2(carX - 11.0f * carS, cy + 2.0f * carS),
                ImVec2(carX - 10.5f * carS, cy - 2.0f * carS),
                ImVec2(carX - 5.5f * carS,  cy - 2.2f * carS),
                ImVec2(carX - 1.5f * carS,  cy - 5.0f * carS),
                ImVec2(carX + 4.5f * carS,  cy - 4.8f * carS),
                ImVec2(carX + 11.0f * carS, cy - 1.0f * carS),
                ImVec2(carX + 11.5f * carS, cy + 2.0f * carS),
                ImVec2(carX - 11.0f * carS, cy + 2.0f * carS),
            };
            draw->AddPolyline(carBody, 8, IM_COL32(0, 245, 255, 110), ImDrawFlags_Closed, 3.0f * carS);
            draw->AddPolyline(carBody, 8, IM_COL32(140, 252, 255, 255), ImDrawFlags_Closed, 1.4f * carS);
            draw->AddCircleFilled(ImVec2(carX - 6.0f * carS, cy + 2.4f * carS), 2.1f * carS, IM_COL32(0, 245, 255, 245), 12);
            draw->AddCircleFilled(ImVec2(carX + 6.5f * carS, cy + 2.4f * carS), 2.1f * carS, IM_COL32(0, 245, 255, 245), 12);

            // Subtle track name & time + slim mode/shield bar underneath
            const int curSecI = std::max(0, static_cast<int>(curSec));
            const int totSecI = std::max(0, static_cast<int>(totSec));
            const char* rawTitle = ctx.selectedTrackTitle.empty() ? "Neon Velocity" : ctx.selectedTrackTitle.c_str();
            char titleLine[96];
            if (ctx.trackLoading) {
                std::snprintf(titleLine, sizeof(titleLine), "LOADING  %.26s...", rawTitle);
            } else {
                std::snprintf(titleLine,
                              sizeof(titleLine),
                              "%.26s   %d:%02d / %d:%02d",
                              rawTitle,
                              curSecI / 60,
                              curSecI % 60,
                              totSecI / 60,
                              totSecI % 60);
            }
            const float metaFontSz = ImGui::GetFontSize() * 0.78f;
            const ImVec2 metaSz = font->CalcTextSizeA(metaFontSz, 1000.0f, 0.0f, titleLine);
            const float metaX = (capX0 + capX1 - metaSz.x) * 0.5f;
            const float metaY = capY1 + UIManager::dp(ctx, 4.0f);
            draw->AddText(font, metaFontSz, ImVec2(metaX + 1.0f, metaY + 1.0f), IM_COL32(4, 6, 16, 195), titleLine);
            draw->AddText(font, metaFontSz, ImVec2(metaX, metaY), IM_COL32(215, 232, 255, 215), titleLine);

            const float subY0 = metaY + metaSz.y + UIManager::dp(ctx, 4.0f);
            const float subW = (capX1 - capX0) * 0.68f;
            const float subX0 = (capX0 + capX1 - subW) * 0.5f;
            const float subH = UIManager::dp(ctx, 6.0f);

            if (!modeCfg.isMinimalHud) {
                float fill = 1.0f;
                ImU32 colL = IM_COL32(25, 235, 160, 235);
                ImU32 colR = IM_COL32(0, 210, 255, 235);
                const char* badgeTxt = nullptr;
                char badgeBuf[48];

                if (modeCfg.id == RaceModeId::Standard) {
                    fill = std::clamp(s.shieldEnergy, 0.0f, 1.0f);
                    if (fill <= 0.30f) {
                        colL = IM_COL32(255, 45, 55, 245);
                        colR = IM_COL32(255, 140, 40, 245);
                    }
                    std::snprintf(badgeBuf, sizeof(badgeBuf), "SHIELD %.0f%%", fill * 100.0f);
                    badgeTxt = badgeBuf;
                } else if (modeCfg.id == RaceModeId::Hardcore) {
                    if (s.shieldEnergy >= 0.5f) {
                        fill = 1.0f;
                        colL = IM_COL32(255, 165, 20, 245);
                        colR = IM_COL32(255, 220, 60, 245);
                        std::snprintf(badgeBuf, sizeof(badgeBuf), "1-HIT SHIELD READY");
                    } else {
                        const uint32_t target =
                            (s.hardcoreRechargeTarget > 0u) ? s.hardcoreRechargeTarget : 40u;
                        fill = std::clamp(static_cast<float>(s.hardcoreCleanBeats) / static_cast<float>(target), 0.0f, 1.0f);
                        colL = IM_COL32(220, 32, 48, 240);
                        colR = IM_COL32(255, 110, 32, 240);
                        std::snprintf(badgeBuf, sizeof(badgeBuf), "RECHARGE %u/%u", static_cast<unsigned int>(s.hardcoreCleanBeats), static_cast<unsigned int>(target));
                    }
                    badgeTxt = badgeBuf;
                } else if (modeCfg.id == RaceModeId::Zen) {
                    fill = 1.0f;
                    colL = IM_COL32(30, 200, 190, 175);
                    colR = IM_COL32(80, 240, 210, 175);
                    badgeTxt = "ZEN";
                }

                draw->AddRectFilled(ImVec2(subX0, subY0), ImVec2(subX0 + subW, subY0 + subH), IM_COL32(10, 14, 30, 190), subH * 0.5f);
                if (fill > 0.01f) {
                    draw->AddRectFilledMultiColor(ImVec2(subX0, subY0),
                                                  ImVec2(subX0 + subW * fill, subY0 + subH),
                                                  colL,
                                                  colR,
                                                  colR,
                                                  colL);
                }
                if (badgeTxt != nullptr && modeCfg.id == RaceModeId::Hardcore) {
                    const float hcSz = ImGui::GetFontSize() * 0.72f;
                    const ImVec2 bSz = font->CalcTextSizeA(hcSz, 1000.0f, 0.0f, badgeTxt);
                    draw->AddText(font,
                                  hcSz,
                                  ImVec2((capX0 + capX1 - bSz.x) * 0.5f, subY0 + subH + UIManager::dp(ctx, 2.0f)),
                                  IM_COL32(255, 195, 120, 225),
                                  badgeTxt);
                }
            } else {
                const char* cinTxt = "CINEMATIC  |  AUTO-PILOT";
                const float cinSz = ImGui::GetFontSize() * 0.74f;
                const ImVec2 cSz = font->CalcTextSizeA(cinSz, 1000.0f, 0.0f, cinTxt);
                draw->AddText(font, cinSz, ImVec2((capX0 + capX1 - cSz.x) * 0.5f, subY0), IM_COL32(215, 185, 255, 220), cinTxt);
            }
        }
        ImGui::End();
        ImGui::PopStyleColor();
    }

    // -------------------------------------------------------------------------
    // 3. Top-Right: Interactive Pause Button (>= 48dp touch target)
    //    Cleanly shifts left when YouTube 200dp PiP overlay is active!
    // -------------------------------------------------------------------------
    const ImVec2 winPad = ImGui::GetStyle().WindowPadding;
    const float pauseW = UIManager::dp(ctx, 64.0f);
    const float pauseH = std::max(minBtnH, UIManager::dp(ctx, 52.0f));
    const float pauseX = pipActive ? std::max(pauseW + pad, ctx.viewportWidth - pad - UIManager::dp(ctx, 216.0f))
                                   : (ctx.viewportWidth - pad);
    const float pauseWinH = pauseH + winPad.y * 2.0f + 2.0f;
    {
        const float winW = pauseW + winPad.x * 2.0f + 2.0f;
        if (UIManager::beginNeonPanel("##HudPauseBtnWin",
                                      ImVec2(pauseX, pad),
                                      ImVec2(winW, pauseWinH),
                                      ImVec2(1.0f, 0.0f),
                                      kHudWindowFlags,
                                      ctx,
                                      true,
                                      kMagentaCol)) {
            if (UIManager::neonButton("##PauseHud", ImVec2(pauseW, pauseH), false, true, NeonIcon::Pause)) {
                ctx.pauseRaceRequested = true;
                ctx.requestScreen(ScreenId::Paused);
            }
        }
        UIManager::endNeonPanel();

        // Keep outer margin around top-right Pause button clean from Split-Tap / Swipe bleed
        const float guardPad = UIManager::dp(ctx, 8.0f);
        ctx.addInteractiveRect(std::max(0.0f, pauseX - winW - guardPad),
                               0.0f,
                               pipActive ? std::min(ctx.viewportWidth, pauseX + guardPad)
                                         : ctx.viewportWidth,
                               pad + pauseWinH + guardPad);
    }

    // -------------------------------------------------------------------------
    // 4. Optional Compact FPS Counter (non-interactive, aligned below Pause button)
    // -------------------------------------------------------------------------
    if (ctx.profile != nullptr && ctx.profile->settings.showFps) {
        const float fpsW = std::max(UIManager::dp(ctx, 160.0f), 148.0f);
        const float fpsH = std::max(UIManager::dp(ctx, 42.0f), 38.0f);
        const float fpsY = pad + pauseWinH + UIManager::dp(ctx, 8.0f);
        if (UIManager::beginNeonPanel("##HudFpsReadout",
                                      ImVec2(pauseX, fpsY),
                                      ImVec2(fpsW, fpsH),
                                      ImVec2(1.0f, 0.0f),
                                      kPassiveHudFlags,
                                      ctx,
                                      false,
                                      IM_COL32(0, 240, 255, 130))) {
            char fpsBuf[48];
            std::snprintf(fpsBuf,
                          sizeof(fpsBuf),
                          "%.0f FPS  %.1f ms",
                          ctx.timingStats.fps,
                          ctx.timingStats.frameTimeMs);
            ImGui::TextColored(ImVec4(0.60f, 0.96f, 0.88f, 0.92f), "%s", fpsBuf);
        }
        UIManager::endNeonPanel();
    }

    // -------------------------------------------------------------------------
    // 5. Center-Lower Transient Hit Feedback (non-interactive, fades cleanly)
    // -------------------------------------------------------------------------
    if (!modeCfg.isMinimalHud && !s.isFailed && !s.isFinished) {
        const bool showOverdriveBanner = (overdriveBannerTimerSec_ > 0.0f);
        const bool showJudgment = (s.judgmentTimerSec > 0.0f && s.latestJudgment != HitJudgment::None);
        if (showOverdriveBanner || showJudgment) {
            const char* label = "";
            ImU32 textCol = IM_COL32(0, 255, 235, 255);
            float alpha = 1.0f;
            float scale = 1.0f;

            if (showOverdriveBanner) {
                label = "OVERDRIVE!";
                alpha = std::clamp(overdriveBannerTimerSec_ * 1.4f, 0.0f, 1.0f);
                textCol = prismaticColorU32(ctx.elapsedTimeSec, static_cast<int>(alpha * 255.0f));
                scale = 1.32f;
            } else {
                alpha = std::clamp(s.judgmentTimerSec / 0.30f, 0.0f, 1.0f);
                const int a = static_cast<int>(alpha * 255.0f);
                if (s.latestJudgment == HitJudgment::Perfect) {
                    label = s.isOverdrive ? "OVERDRIVE!" : "PERFECT";
                    textCol = s.isOverdrive ? IM_COL32(255, 225, 65, a) : IM_COL32(0, 250, 240, a);
                    scale = 1.15f;
                } else if (s.latestJudgment == HitJudgment::Good) {
                    label = "GOOD";
                    textCol = IM_COL32(255, 210, 55, a);
                    scale = 1.05f;
                } else {
                    label = "MISS";
                    textCol = IM_COL32(255, 65, 90, a);
                    scale = 0.96f;
                }
            }

            ImDrawList* fgDraw = ImGui::GetForegroundDrawList();
            ImFont* font = ImGui::GetFont();
            const float fontSize = ImGui::GetFontSize() * 1.75f * scale;
            const ImVec2 txtSz = font->CalcTextSizeA(fontSize, 1000.0f, 0.0f, label);
            const float cx = ctx.viewportWidth * 0.5f;
            const float cy = ctx.viewportHeight * 0.63f - (1.0f - alpha) * UIManager::dp(ctx, 14.0f);

            const int shadowA = static_cast<int>(alpha * 180.0f);
            fgDraw->AddText(font,
                            fontSize,
                            ImVec2(cx - txtSz.x * 0.5f + 2.0f, cy - txtSz.y * 0.5f + 2.0f),
                            IM_COL32(8, 10, 24, shadowA),
                            label);
            fgDraw->AddText(font,
                            fontSize,
                            ImVec2(cx - txtSz.x * 0.5f, cy - txtSz.y * 0.5f),
                            textCol,
                            label);
        }
    }

    // -------------------------------------------------------------------------
    // 6. Bottom Optional: DirectDrag 3-Lane Guide Bar (non-interactive pass-through)
    // -------------------------------------------------------------------------
    const ControlScheme scheme =
        (ctx.profile != nullptr) ? ctx.profile->settings.controlScheme : ControlScheme::Swipe;
    if (scheme == ControlScheme::DirectDrag && !modeCfg.isAutopilot) {
        float barX0 = 0.0f;
        float barX1 = 0.0f;
        float dragTopY = 0.0f;
        InputManager::computeDirectDragBarBounds(
            static_cast<int32_t>(ctx.viewportWidth),
            static_cast<int32_t>(ctx.viewportHeight),
            ctx.densityScale,
            barX0,
            barX1,
            dragTopY);
        const float barW = barX1 - barX0;
        const float barH = UIManager::dp(ctx, 50.0f);
        if (UIManager::beginNeonPanel("##HudDirectDragGuide",
                                      ImVec2((barX0 + barX1) * 0.5f, ctx.viewportHeight - pad),
                                      ImVec2(barW, barH),
                                      ImVec2(0.5f, 1.0f),
                                      kPassiveHudFlags,
                                      ctx,
                                      false,
                                      IM_COL32(0, 240, 255, 140))) {
            ImDrawList* draw = ImGui::GetWindowDrawList();
            const ImVec2 winPos = ImGui::GetWindowPos();
            const float third = barW / 3.0f;
            const int32_t lane = std::clamp(ctx.currentPlayerLane, 0, 2);
            const char* laneTags[3] = {"LEFT", "CENTER", "RIGHT"};
            ImFont* font = ImGui::GetFont();
            const float tagFontSize = ImGui::GetFontSize() * 0.90f;

            for (int32_t i = 0; i < 3; ++i) {
                const float xA = winPos.x + static_cast<float>(i) * third + UIManager::dp(ctx, 5.0f);
                const float xB = winPos.x + static_cast<float>(i + 1) * third - UIManager::dp(ctx, 5.0f);
                const float yA = winPos.y + UIManager::dp(ctx, 6.0f);
                const float yB = winPos.y + barH - UIManager::dp(ctx, 6.0f);
                const bool active = (i == lane);
                const ImU32 fill = active ? IM_COL32(255, 0, 127, 135) : IM_COL32(0, 240, 255, 28);
                const ImU32 border = active ? kMagentaCol : IM_COL32(0, 240, 255, 120);
                UIManager::drawChamferedRect(draw,
                                             ImVec2(xA, yA),
                                             ImVec2(xB, yB),
                                             UIManager::dp(ctx, 6.0f),
                                             fill,
                                             border,
                                             active ? 2.0f : 1.2f);
                const ImVec2 sz = font->CalcTextSizeA(tagFontSize, 1000.0f, 0.0f, laneTags[i]);
                draw->AddText(font,
                              tagFontSize,
                              ImVec2((xA + xB - sz.x) * 0.5f, (yA + yB - sz.y) * 0.5f),
                              active ? IM_COL32(255, 255, 255, 245) : IM_COL32(180, 225, 245, 165),
                              laneTags[i]);
            }
        }
        UIManager::endNeonPanel();
    }

    // -------------------------------------------------------------------------
    // 7. Bottom-Left Optional: Interactive TAP BPM Button (YouTube fallback mode)
    // -------------------------------------------------------------------------
    if (ctx.youtubeTapBpmFallback) {
        const float tapW = UIManager::dp(ctx, 172.0f);
        const float tapH = std::max(minBtnH, UIManager::dp(ctx, 54.0f));
        const float winW = tapW + winPad.x * 2.0f + 2.0f;
        const float winH = tapH + winPad.y * 2.0f + 2.0f;
        const ImU32 tapBorder = (tapBpmFlashSec_ > 0.0f) ? kGoldCol : kMagentaCol;

        if (UIManager::beginNeonPanel("##HudTapBpmPanel",
                                      ImVec2(pad, ctx.viewportHeight - pad),
                                      ImVec2(winW, winH),
                                      ImVec2(0.0f, 1.0f),
                                      kHudWindowFlags,
                                      ctx,
                                      true,
                                      tapBorder)) {
            char tapLabel[48];
            std::snprintf(tapLabel, sizeof(tapLabel), "TAP BPM (%.0f)##HudTapBpm", ctx.manualTapBpm);
            const ImVec2 btnPos = ImGui::GetCursorScreenPos();
            const ImVec2 btnAvail = ImGui::GetContentRegionAvail();
            ImGui::InvisibleButton(tapLabel, ImVec2(btnAvail.x, tapH));
            if (ImGui::IsItemActivated()) {
                ctx.triggerTapBpmBeatRequested = true;
                tapBpmFlashSec_ = 0.16f;
            }
            const bool held = ImGui::IsItemActive();
            ImDrawList* draw = ImGui::GetWindowDrawList();
            const ImVec2 btnP1(btnPos.x + btnAvail.x, btnPos.y + tapH);
            const ImU32 fill = (held || tapBpmFlashSec_ > 0.0f)
                                   ? IM_COL32(255, 0, 127, 215)
                                   : IM_COL32(36, 12, 58, 225);
            UIManager::drawChamferedRect(draw,
                                         btnPos,
                                         btnP1,
                                         UIManager::dp(ctx, 8.0f),
                                         fill,
                                         held ? IM_COL32(255, 255, 255, 255) : kMagentaCol,
                                         1.8f);
            char visibleTxt[40];
            std::snprintf(visibleTxt, sizeof(visibleTxt), "TAP BPM  %.0f", ctx.manualTapBpm);
            ImFont* font = ImGui::GetFont();
            const ImVec2 sz = font->CalcTextSizeA(ImGui::GetFontSize(), 1000.0f, 0.0f, visibleTxt);
            draw->AddText(font,
                          ImGui::GetFontSize(),
                          ImVec2(btnPos.x + (btnAvail.x - sz.x) * 0.5f,
                                 btnPos.y + (tapH - sz.y) * 0.5f),
                          IM_COL32(255, 255, 255, 255),
                          visibleTxt);
        }
        UIManager::endNeonPanel();
    }
}

}  // namespace neon
