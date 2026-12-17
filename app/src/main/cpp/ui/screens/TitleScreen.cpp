#include "ui/screens/TitleScreen.hpp"

#include "ui/UIManager.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace neon {

void TitleScreen::onEnter(ScreenContext& /*ctx*/) noexcept {
    pulsePhase_ = 0.0f;
}

void TitleScreen::onExit(ScreenContext& /*ctx*/) noexcept {
}

void TitleScreen::setInitProgress(float progress01, const char* statusText) noexcept {
    initProgress01_ = std::isfinite(progress01) ? std::clamp(progress01, 0.0f, 1.0f) : 0.0f;
    if (statusText != nullptr && statusText[0] != '\0') {
        std::snprintf(statusText_.data(), statusText_.size(), "%s", statusText);
    }
    hasExplicitProgress_ = true;
}

void TitleScreen::render(ScreenContext& ctx) {
    pulsePhase_ += std::max(0.0f, ctx.dtSec) * 3.0f;

    const float ctxProg = std::isfinite(ctx.initProgress01)
                              ? std::clamp(ctx.initProgress01, 0.0f, 1.0f)
                              : 0.0f;
    const float effectiveProg = hasExplicitProgress_
                                    ? std::max(ctxProg, initProgress01_)
                                    : ctxProg;
    const bool ready = ctx.initComplete || (effectiveProg >= 0.999f);
    const char* defaultStatus = "Synthesizing Synthwave Audio...";
    const char* status =
        (hasExplicitProgress_ && initProgress01_ > ctxProg && statusText_[0] != '\0')
            ? statusText_.data()
            : ((ctx.initStatusText != nullptr && ctx.initStatusText[0] != '\0')
                   ? ctx.initStatusText
                   : (statusText_[0] != '\0' ? statusText_.data() : defaultStatus));

    const float wave = 0.5f + 0.5f * std::sin(pulsePhase_);
    const float bass = std::isfinite(ctx.liveBassPulse)
                           ? std::clamp(ctx.liveBassPulse, 0.0f, 1.0f)
                           : 0.0f;
    const float glow = std::clamp(0.42f + 0.30f * wave + 0.45f * bass, 0.35f, 1.0f);

    const float w = std::max(1.0f, ctx.viewportWidth);
    const float h = std::max(1.0f, ctx.viewportHeight);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    const bool open = UIManager::beginNeonPanel(
        "##TitleFullscreen",
        ImVec2(0.0f, 0.0f),
        ImVec2(w, h),
        ImVec2(0.0f, 0.0f),
        ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse,
        ctx,
        true);

    if (open) {
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const bool tapped = ImGui::InvisibleButton(
            "##TitleTapTarget",
            ImVec2(std::max(1.0f, avail.x), std::max(1.0f, avail.y)));

        ImDrawList* draw = ImGui::GetWindowDrawList();
        ImFont* disp = UIManager::displayFont();
        ImFont* body = UIManager::bodyFont();
        const float baseFontSize = ImGui::GetFontSize();

        // Subtle dark atmospheric top & bottom vignette scrims to frame text over bright sun/sky
        draw->AddRectFilledMultiColor(
            ImVec2(0.0f, 0.0f),
            ImVec2(w, h * 0.30f),
            IM_COL32(6, 7, 18, 175),
            IM_COL32(6, 7, 18, 175),
            IM_COL32(6, 7, 18, 0),
            IM_COL32(6, 7, 18, 0));
        draw->AddRectFilledMultiColor(
            ImVec2(0.0f, h * 0.72f),
            ImVec2(w, h),
            IM_COL32(6, 7, 18, 0),
            IM_COL32(6, 7, 18, 0),
            IM_COL32(6, 7, 18, 195),
            IM_COL32(6, 7, 18, 195));

        // Top-Center Orbitron Hero Wordmark
        const float maxLogoW = w * 0.86f;
        float logoFontSize = baseFontSize * (2.55f + 0.08f * glow);
        const char* titleText = "NEON VELOCITY";
        ImVec2 titleSize = disp->CalcTextSizeA(logoFontSize, 4096.0f, 0.0f, titleText);
        if (titleSize.x > maxLogoW && titleSize.x > 1.0f) {
            logoFontSize *= (maxLogoW / titleSize.x);
            titleSize = disp->CalcTextSizeA(logoFontSize, 4096.0f, 0.0f, titleText);
        }

        const ImVec2 titlePos((w - titleSize.x) * 0.5f, h * 0.095f);
        const auto glowAlpha = static_cast<uint8_t>(std::clamp(glow * 140.0f, 35.0f, 155.0f));
        const ImU32 magGlow = IM_COL32(255, 24, 136, glowAlpha);
        const ImU32 cyanGlow = IM_COL32(0, 240, 255, glowAlpha);

        draw->AddText(disp,
                      logoFontSize,
                      ImVec2(titlePos.x - UIManager::dp(ctx, 2.5f), titlePos.y + UIManager::dp(ctx, 1.0f)),
                      magGlow,
                      titleText);
        draw->AddText(disp,
                      logoFontSize,
                      ImVec2(titlePos.x + UIManager::dp(ctx, 2.5f), titlePos.y - UIManager::dp(ctx, 0.5f)),
                      cyanGlow,
                      titleText);
        draw->AddText(disp, logoFontSize, titlePos, IM_COL32(248, 252, 255, 255), titleText);

        // Sleek gradient horizon divider line beneath wordmark
        const float barY = titlePos.y + titleSize.y + UIManager::dp(ctx, 8.0f);
        const float halfSpan = std::min(w * 0.40f, titleSize.x * 0.54f + UIManager::dp(ctx, 32.0f));
        const float lineH = UIManager::dp(ctx, 2.5f);
        draw->AddRectFilledMultiColor(
            ImVec2(w * 0.5f - halfSpan, barY),
            ImVec2(w * 0.5f, barY + lineH),
            IM_COL32(255, 30, 140, 0),
            IM_COL32(0, 242, 255, static_cast<int>(190.0f + 60.0f * glow)),
            IM_COL32(0, 242, 255, static_cast<int>(190.0f + 60.0f * glow)),
            IM_COL32(255, 30, 140, 0));
        draw->AddRectFilledMultiColor(
            ImVec2(w * 0.5f, barY),
            ImVec2(w * 0.5f + halfSpan, barY + lineH),
            IM_COL32(0, 242, 255, static_cast<int>(190.0f + 60.0f * glow)),
            IM_COL32(255, 30, 140, 0),
            IM_COL32(255, 30, 140, 0),
            IM_COL32(0, 242, 255, static_cast<int>(190.0f + 60.0f * glow)));

        const char* subText = "SYNTHWAVE  RHYTHM  RACER";
        const float subFontSize = baseFontSize * 1.04f;
        const ImVec2 subSize = disp->CalcTextSizeA(subFontSize, 2048.0f, 0.0f, subText);
        const float subY = barY + UIManager::dp(ctx, 10.0f);
        draw->AddText(disp,
                      subFontSize,
                      ImVec2((w - subSize.x) * 0.5f, subY),
                      IM_COL32(150, 240, 255, 225),
                      subText);

        // Subtle live symmetrical audio waveform strip below subtitle
        if (ctx.liveSpectrum != nullptr) {
            constexpr int kHalfBars = 12;
            const float barW = UIManager::dp(ctx, 4.0f);
            const float barGap = UIManager::dp(ctx, 4.0f);
            const float eqMaxH = UIManager::dp(ctx, 18.0f);
            const float eqBaseY = subY + subSize.y + UIManager::dp(ctx, 10.0f) + eqMaxH;
            const float centerX = w * 0.5f;
            for (int i = 0; i < kHalfBars; ++i) {
                const float lvl = std::clamp(ctx.liveSpectrum->bands[static_cast<std::size_t>(i * 2)], 0.08f, 1.0f);
                const float bh = std::max(UIManager::dp(ctx, 3.0f), lvl * eqMaxH);
                const float offset = (static_cast<float>(i) + 0.5f) * (barW + barGap);
                const float t = static_cast<float>(i) / static_cast<float>(kHalfBars - 1);
                const ImU32 col = IM_COL32(
                    static_cast<int>(255 * (1.0f - t) * 0.4f + 0),
                    static_cast<int>(180 + 65 * t),
                    255,
                    static_cast<int>(185 - 65 * t));
                draw->AddRectFilled(
                    ImVec2(centerX - offset - barW * 0.5f, eqBaseY - bh),
                    ImVec2(centerX - offset + barW * 0.5f, eqBaseY),
                    col,
                    barW * 0.5f);
                draw->AddRectFilled(
                    ImVec2(centerX + offset - barW * 0.5f, eqBaseY - bh),
                    ImVec2(centerX + offset + barW * 0.5f, eqBaseY),
                    col,
                    barW * 0.5f);
            }
        }

        // Bottom-Center Frosted Capsule Call-To-Action / Init Progress
        const float minTouch = UIManager::touchMinHeight(ctx);
        const float cardW = ready
                                ? std::min(UIManager::dp(ctx, 380.0f), w * 0.82f)
                                : std::min(UIManager::dp(ctx, 430.0f), w * 0.86f);
        const float cardH = ready
                                ? std::max(minTouch + UIManager::dp(ctx, 16.0f), UIManager::dp(ctx, 68.0f))
                                : std::max(minTouch + UIManager::dp(ctx, 26.0f), UIManager::dp(ctx, 80.0f));
        const ImVec2 cp0((w - cardW) * 0.5f, h * 0.81f - cardH * 0.5f);
        const ImVec2 cp1(cp0.x + cardW, cp0.y + cardH);

        const auto borderAlpha = static_cast<uint8_t>(std::clamp(135.0f + 115.0f * glow, 135.0f, 255.0f));
        const ImU32 cardBorder = ready ? IM_COL32(0, 242, 255, borderAlpha)
                                       : IM_COL32(255, 50, 155, borderAlpha);

        UIManager::drawGlassCard(draw,
                                 cp0,
                                 cp1,
                                 ready ? (cardH * 0.5f) : UIManager::dp(ctx, 16.0f),
                                 ready ? IM_COL32(26, 36, 76, 212) : IM_COL32(22, 18, 52, 214),
                                 IM_COL32(10, 12, 28, 228),
                                 cardBorder,
                                 UIManager::dp(ctx, 1.4f),
                                 true);

        if (!ready) {
            const float stPx = baseFontSize * 0.96f;
            const ImVec2 stSize = body->CalcTextSizeA(stPx, cardW - UIManager::dp(ctx, 28.0f), 0.0f, status);
            draw->AddText(body,
                          stPx,
                          ImVec2(cp0.x + (cardW - stSize.x) * 0.5f, cp0.y + UIManager::dp(ctx, 13.0f)),
                          IM_COL32(225, 238, 255, 242),
                          status);

            const float barW = cardW - UIManager::dp(ctx, 48.0f);
            const float barH = UIManager::dp(ctx, 16.0f);
            const ImVec2 bp0(cp0.x + UIManager::dp(ctx, 24.0f), cp1.y - barH - UIManager::dp(ctx, 15.0f));
            const ImVec2 bp1(bp0.x + barW, bp0.y + barH);
            const float br = barH * 0.5f;
            draw->AddRectFilled(bp0, bp1, IM_COL32(8, 10, 22, 230), br);
            draw->AddRect(bp0, bp1, IM_COL32(0, 240, 255, 115), br, 0, 1.0f);

            const float fillW = std::max(0.0f, (barW - 4.0f) * effectiveProg);
            if (fillW > 2.0f) {
                const ImVec2 fp0(bp0.x + 2.0f, bp0.y + 2.0f);
                const ImVec2 fp1(bp0.x + 2.0f + fillW, bp1.y - 2.0f);
                draw->AddRectFilled(fp0, fp1, IM_COL32(255, 30, 140, 235), (fp1.y - fp0.y) * 0.5f);
                if (fillW > 12.0f) {
                    draw->AddRectFilledMultiColor(
                        ImVec2(fp0.x + 4.0f, fp0.y),
                        ImVec2(fp1.x - 4.0f, fp1.y),
                        IM_COL32(255, 30, 140, 235),
                        IM_COL32(0, 242, 255, 245),
                        IM_COL32(0, 242, 255, 245),
                        IM_COL32(255, 30, 140, 235));
                }
            }
            char pctBuf[24];
            std::snprintf(pctBuf, sizeof(pctBuf), "%.0f%%", effectiveProg * 100.0f);
            const float pctPx = baseFontSize * 0.80f;
            const ImVec2 pctSize = disp->CalcTextSizeA(pctPx, 512.0f, 0.0f, pctBuf);
            draw->AddText(disp,
                          pctPx,
                          ImVec2(bp0.x + (barW - pctSize.x) * 0.5f, bp0.y + (barH - pctSize.y) * 0.5f),
                          IM_COL32(248, 252, 255, 255),
                          pctBuf);
        } else {
            // Circular glowing play emblem on left side of capsule
            const float emblemR = cardH * 0.30f;
            const ImVec2 emblemCenter(cp0.x + cardH * 0.52f, (cp0.y + cp1.y) * 0.5f);
            draw->AddCircleFilled(emblemCenter, emblemR, IM_COL32(255, 28, 138, 225), 24);
            draw->AddCircle(emblemCenter, emblemR + UIManager::dp(ctx, 2.5f), IM_COL32(0, 242, 255, borderAlpha), 24, 1.4f);
            UIManager::drawVectorIcon(draw,
                                      NeonIcon::Play,
                                      ImVec2(emblemCenter.x + UIManager::dp(ctx, 1.5f), emblemCenter.y),
                                      emblemR * 0.55f,
                                      IM_COL32(255, 255, 255, 255));

            const char* promptText = "TAP TO ENTER";
            const float promptSize = baseFontSize * 1.18f;
            const ImVec2 prSize = disp->CalcTextSizeA(promptSize, cardW, 0.0f, promptText);
            const auto textAlpha = static_cast<uint8_t>(std::clamp(185.0f + 70.0f * glow, 185.0f, 255.0f));

            const char* hintText = "AUDIO ENGINE ONLINE  ·  TOUCH ANYWHERE";
            const float hintPx = baseFontSize * 0.84f;
            const ImVec2 hSize = body->CalcTextSizeA(hintPx, cardW, 0.0f, hintText);

            const float textAreaCenterX = (emblemCenter.x + emblemR + cp1.x - UIManager::dp(ctx, 14.0f)) * 0.5f;
            const float totalH = prSize.y + hSize.y + UIManager::dp(ctx, 3.0f);
            const float startY = cp0.y + (cardH - totalH) * 0.5f;

            draw->AddText(disp,
                          promptSize,
                          ImVec2(textAreaCenterX - prSize.x * 0.5f, startY),
                          IM_COL32(250, 253, 255, textAlpha),
                          promptText);
            draw->AddText(body,
                          hintPx,
                          ImVec2(textAreaCenterX - hSize.x * 0.5f, startY + prSize.y + UIManager::dp(ctx, 3.0f)),
                          IM_COL32(130, 238, 255, 220),
                          hintText);

            if (tapped || ImGui::IsMouseClicked(0)) {
                ctx.requestScreen(ScreenId::MainMenu);
            }
        }
    }
    UIManager::endNeonPanel();
    ImGui::PopStyleVar();
}

}  // namespace neon
