#include "ui/screens/MusicHubScreen.hpp"

#include "audio/SynthTrackGenerator.hpp"
#include "progression/ProgressionSystem.hpp"
#include "ui/UIManager.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace neon {

namespace {

bool isBuiltInTrackCleared(const PlayerProfile* profile, const char* idHash) noexcept {
    if (!profile || !idHash) {
        return false;
    }
    for (const auto& cleared : profile->clearedBuiltInTracks) {
        if (cleared == idHash) {
            return true;
        }
    }
    return false;
}

void drawSpectrumStrip(const SpectrumFrame* spectrum,
                       float width,
                       float height,
                       float radius) noexcept {
    if (!spectrum || width <= 8.0f || height <= 8.0f) {
        return;
    }
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(width, height));
    const ImVec2 p1(p0.x + width, p0.y + height);
    ImDrawList* draw = ImGui::GetWindowDrawList();

    UIManager::drawGlassCard(draw,
                             p0,
                             p1,
                             radius,
                             IM_COL32(14, 18, 42, 200),
                             IM_COL32(8, 10, 24, 218),
                             IM_COL32(115, 215, 255, 85),
                             1.0f,
                             false);

    const float pad = 6.0f;
    const float innerW = std::max(1.0f, width - pad * 2.0f);
    const float innerH = std::max(1.0f, height - pad * 2.0f);
    const float slotW = innerW / static_cast<float>(FFTConstants::kNumBands);

    for (std::size_t b = 0; b < FFTConstants::kNumBands; ++b) {
        const float lvl = std::clamp(spectrum->bands[b], 0.05f, 1.0f);
        const float bx0 = p0.x + pad + static_cast<float>(b) * slotW + 1.5f;
        const float bx1 = std::max(bx0 + 2.0f, bx0 + slotW - 3.0f);
        const float by1 = p1.y - pad;
        const float by0 = by1 - lvl * innerH;
        const float t = static_cast<float>(b) / static_cast<float>(FFTConstants::kNumBands - 1u);
        const auto r = static_cast<uint8_t>(255.0f * (1.0f - t));
        const auto g = static_cast<uint8_t>(240.0f * t);
        const auto bl = static_cast<uint8_t>(138.0f + 117.0f * t);
        draw->AddRectFilled(ImVec2(bx0, by0),
                            ImVec2(bx1, by1),
                            IM_COL32(r, g, bl, 235),
                            (bx1 - bx0) * 0.5f);
    }
}

}  // namespace

void MusicHubScreen::ensureCachedTrackKeys() noexcept {
    if (!builtInIdKeys_[0].empty()) {
        return;
    }
    SynthTrackGenerator synthGen;
    for (std::size_t i = 0; i < SynthTrackGenerator::kTrackCount; ++i) {
        const SynthTrackDescriptor desc =
            synthGen.getDescriptor(SynthTrackGenerator::trackIdFromIndex(i));
        builtInIdKeys_[i] = desc.idHash ? desc.idHash : "";
    }
}

void MusicHubScreen::onEnter(ScreenContext& ctx) noexcept {
    ensureCachedTrackKeys();
    if (ctx.youtubeModeActive) {
        activeTab_ = Tab::YouTubeMode;
    } else if (!ctx.isBuiltInTrackSelected) {
        activeTab_ = Tab::DeviceMusic;
    }
}

void MusicHubScreen::onExit(ScreenContext& /*ctx*/) noexcept {
}

void MusicHubScreen::render(ScreenContext& ctx) {
    UIManager::drawBackHeader(ctx, "MUSIC HUB", ScreenId::MainMenu);

    const float w = std::max(1.0f, ctx.viewportWidth);
    const float h = std::max(1.0f, ctx.viewportHeight);
    const float margin = UIManager::dp(ctx, 14.0f);
    const float bodyTop = UIManager::dp(ctx, 82.0f);
    const float bodyW = std::max(UIManager::dp(ctx, 300.0f), w - margin * 2.0f);
    const float bodyH = std::max(UIManager::dp(ctx, 200.0f), h - bodyTop - margin);

    if (UIManager::beginNeonPanel("##MusicHubPanel",
                                  ImVec2(margin, bodyTop),
                                  ImVec2(bodyW, bodyH),
                                  ImVec2(0.0f, 0.0f),
                                  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse,
                                  ctx,
                                  true,
                                  IM_COL32(115, 215, 255, 115))) {
        const float innerW = std::max(100.0f, ImGui::GetContentRegionAvail().x);
        const float tabGap = UIManager::dp(ctx, 10.0f);
        const float tabW = (innerW - tabGap * 2.0f) / 3.0f;
        const float tabH = UIManager::touchMinHeight(ctx);

        if (UIManager::neonSegmentedTab("SYNTHWAVE",
                                        ImVec2(tabW, tabH),
                                        activeTab_ == Tab::BuiltIn,
                                        true,
                                        NeonIcon::Music)) {
            activeTab_ = Tab::BuiltIn;
        }
        ImGui::SameLine(0.0f, tabGap);
        if (UIManager::neonSegmentedTab("DEVICE AUDIO",
                                        ImVec2(tabW, tabH),
                                        activeTab_ == Tab::DeviceMusic,
                                        true,
                                        NeonIcon::Sliders)) {
            activeTab_ = Tab::DeviceMusic;
        }
        ImGui::SameLine(0.0f, tabGap);
        if (UIManager::neonSegmentedTab("YOUTUBE LIVE",
                                        ImVec2(tabW, tabH),
                                        activeTab_ == Tab::YouTubeMode,
                                        true,
                                        NeonIcon::Play)) {
            activeTab_ = Tab::YouTubeMode;
        }

        ImGui::Spacing();

        const ImVec2 childAvail = ImGui::GetContentRegionAvail();
        const float childW = std::max(100.0f, childAvail.x);
        const float childH = std::max(80.0f, childAvail.y);

        if (ImGui::BeginChild("##MusicHubTabBody", ImVec2(childW, childH), false)) {
            switch (activeTab_) {
                case Tab::BuiltIn:
                    renderBuiltInTab(ctx, childW, childH);
                    break;
                case Tab::DeviceMusic:
                    renderDeviceMusicTab(ctx, childW, childH);
                    break;
                case Tab::YouTubeMode:
                    renderYouTubeTab(ctx, childW, childH);
                    break;
            }
        }
        ImGui::EndChild();
    }
    UIManager::endNeonPanel();
}

void MusicHubScreen::renderBuiltInTab(ScreenContext& ctx, float availW, float /*availH*/) {
    ensureCachedTrackKeys();
    ImFont* disp = UIManager::displayFont();
    ImFont* body = UIManager::bodyFont();
    const float baseFont = ImGui::GetFontSize();

    if (ctx.liveSpectrum != nullptr) {
        const float eqH = UIManager::dp(ctx, 40.0f);
        const float eqW = std::max(UIManager::dp(ctx, 160.0f), availW - UIManager::dp(ctx, 10.0f));
        drawSpectrumStrip(ctx.liveSpectrum, eqW, eqH, UIManager::dp(ctx, 10.0f));
        ImGui::Spacing();
    }

    SynthTrackGenerator synthGen;
    const float cardW = std::max(UIManager::dp(ctx, 260.0f), availW - UIManager::dp(ctx, 10.0f));
    const float btnH = UIManager::touchMinHeight(ctx);
    const float cardH = std::max(btnH + UIManager::dp(ctx, 20.0f), UIManager::dp(ctx, 72.0f));
    const float previewBtnW = UIManager::dp(ctx, 122.0f);
    const float selectBtnW = UIManager::dp(ctx, 132.0f);
    const float radius = UIManager::dp(ctx, 12.0f);

    for (std::size_t i = 0; i < SynthTrackGenerator::kTrackCount; ++i) {
        const SynthTrackDescriptor desc =
            synthGen.getDescriptor(SynthTrackGenerator::trackIdFromIndex(i));
        const bool isSelected =
            ctx.isBuiltInTrackSelected &&
            !ctx.youtubeModeActive &&
            ctx.selectedBuiltInTrackIdx == static_cast<int32_t>(i);

        ImGui::PushID(static_cast<int>(i));
        const ImVec2 rowPos = ImGui::GetCursorScreenPos();
        const ImVec2 rowEnd(rowPos.x + cardW, rowPos.y + cardH);
        ImDrawList* draw = ImGui::GetWindowDrawList();

        const ImU32 topCol = isSelected ? IM_COL32(42, 22, 74, 224) : IM_COL32(20, 26, 54, 205);
        const ImU32 botCol = isSelected ? IM_COL32(20, 12, 44, 232) : IM_COL32(11, 14, 32, 220);
        const ImU32 borderCol = isSelected ? IM_COL32(255, 52, 155, 225) : IM_COL32(115, 210, 255, 85);
        UIManager::drawGlassCard(draw,
                                 rowPos,
                                 rowEnd,
                                 radius,
                                 topCol,
                                 botCol,
                                 borderCol,
                                 isSelected ? 1.6f : 1.05f,
                                 isSelected);

        if (isSelected) {
            draw->AddRectFilled(
                ImVec2(rowPos.x + UIManager::dp(ctx, 4.0f), rowPos.y + UIManager::dp(ctx, 10.0f)),
                ImVec2(rowPos.x + UIManager::dp(ctx, 7.0f), rowEnd.y - UIManager::dp(ctx, 10.0f)),
                IM_COL32(0, 244, 255, 240),
                1.5f);
        }

        const int durSec = static_cast<int>(desc.durationSec);
        char metaBuf[96];
        std::snprintf(metaBuf,
                      sizeof(metaBuf),
                      "%.0f BPM  ·  %d:%02d  ·  %s",
                      desc.bpm,
                      durSec / 60,
                      durSec % 60,
                      desc.musicalKey ? desc.musicalKey : "");

        const float textX = rowPos.x + UIManager::dp(ctx, 16.0f);
        const float titlePx = baseFont * 1.02f;
        const float metaPx = baseFont * 0.88f;
        const float textTopY = rowPos.y + UIManager::dp(ctx, 13.0f);
        draw->AddText(disp,
                      titlePx,
                      ImVec2(textX, textTopY),
                      isSelected ? IM_COL32(255, 232, 248, 255) : IM_COL32(244, 250, 255, 255),
                      desc.title);
        draw->AddText(body,
                      metaPx,
                      ImVec2(textX, textTopY + titlePx + UIManager::dp(ctx, 5.0f)),
                      IM_COL32(130, 232, 255, 220),
                      metaBuf);

        // Best score / rank badge or First Clear indicator
        const float badgeX = rowPos.x + std::max(UIManager::dp(ctx, 215.0f), cardW * 0.42f);
        if (ctx.profile != nullptr) {
            const auto hsIt = ctx.profile->highScores.find(builtInIdKeys_[i]);
            if (hsIt != ctx.profile->highScores.end() && hsIt->second.bestScore > 0u) {
                char scoreBuf[96];
                std::snprintf(scoreBuf,
                              sizeof(scoreBuf),
                              "BEST %llu  ·  RANK %s  ·  %.0f%%",
                              static_cast<unsigned long long>(hsIt->second.bestScore),
                              hsIt->second.bestRank.c_str(),
                              hsIt->second.bestAccuracy * 100.0f);
                draw->AddText(body, baseFont * 0.90f, ImVec2(badgeX, textTopY + UIManager::dp(ctx, 2.0f)), IM_COL32(255, 216, 62, 255), scoreBuf);
            } else {
                draw->AddText(body, baseFont * 0.88f, ImVec2(badgeX, textTopY + UIManager::dp(ctx, 2.0f)), IM_COL32(165, 185, 215, 195), "NO SCORE YET");
            }

            if (!isBuiltInTrackCleared(ctx.profile, desc.idHash)) {
                const float pillY = textTopY + titlePx + UIManager::dp(ctx, 4.0f);
                const char* fcTxt = "FIRST CLEAR +200 CR";
                const float fcPx = baseFont * 0.74f;
                const ImVec2 fcSz = disp->CalcTextSizeA(fcPx, 256.0f, 0.0f, fcTxt);
                UIManager::drawPillBadge(draw,
                                         ImVec2(badgeX, pillY),
                                         ImVec2(badgeX + fcSz.x + UIManager::dp(ctx, 16.0f), pillY + UIManager::dp(ctx, 20.0f)),
                                         IM_COL32(16, 56, 44, 195),
                                         IM_COL32(60, 245, 175, 170),
                                         fcTxt,
                                         IM_COL32(130, 255, 205, 245),
                                         fcPx);
            }
        }

        // Interactive right-aligned buttons (>= 48dp)
        const float buttonsRightX = rowEnd.x - UIManager::dp(ctx, 12.0f);
        const float btnY = rowPos.y + (cardH - btnH) * 0.5f;

        ImGui::SetCursorScreenPos(ImVec2(buttonsRightX - selectBtnW - UIManager::dp(ctx, 8.0f) - previewBtnW, btnY));
        const char* prevLabel = (isSelected && ctx.audioPlaying) ? "PLAYING" : "PREVIEW";
        if (UIManager::neonButton(prevLabel, ImVec2(previewBtnW, btnH), false, true, NeonIcon::Music)) {
            ctx.previewBuiltInTrackRequested = true;
            ctx.previewBuiltInTrackIdx = static_cast<int32_t>(i);
            ctx.selectedBuiltInTrackIdx = static_cast<int32_t>(i);
            ctx.isBuiltInTrackSelected = true;
            ctx.youtubeModeActive = false;
            ctx.selectedTrackHash = desc.idHash;
            ctx.selectedTrackTitle = desc.title;
            ctx.selectedTrackSubtitle = metaBuf;
            ctx.activeTrackBpm = desc.bpm;
            ctx.trackDurationSec = static_cast<double>(desc.durationSec);
        }

        ImGui::SetCursorScreenPos(ImVec2(buttonsRightX - selectBtnW, btnY));
        if (UIManager::neonButton("SELECT", ImVec2(selectBtnW, btnH), true, true, NeonIcon::ForwardChevron)) {
            if (!isSelected) {
                ctx.previewBuiltInTrackRequested = true;
                ctx.previewBuiltInTrackIdx = static_cast<int32_t>(i);
            }
            ctx.selectedBuiltInTrackIdx = static_cast<int32_t>(i);
            ctx.isBuiltInTrackSelected = true;
            ctx.youtubeModeActive = false;
            ctx.selectedTrackHash = desc.idHash;
            ctx.selectedTrackTitle = desc.title;
            ctx.selectedTrackSubtitle = metaBuf;
            ctx.activeTrackBpm = desc.bpm;
            ctx.trackDurationSec = static_cast<double>(desc.durationSec);
            ctx.requestScreen(ScreenId::MapMode);
        }

        ImGui::SetCursorScreenPos(ImVec2(rowPos.x, rowEnd.y));
        ImGui::Dummy(ImVec2(cardW, UIManager::dp(ctx, 8.0f)));
        ImGui::PopID();
    }
}

void MusicHubScreen::renderDeviceMusicTab(ScreenContext& ctx, float availW, float /*availH*/) {
    const float btnH = UIManager::touchMinHeight(ctx);
    const float contentW = std::max(UIManager::dp(ctx, 260.0f), availW - UIManager::dp(ctx, 10.0f));
    ImFont* disp = UIManager::displayFont();
    ImFont* body = UIManager::bodyFont();
    const float baseFont = ImGui::GetFontSize();

    if (ctx.liveSpectrum != nullptr && !ctx.isBuiltInTrackSelected && !ctx.youtubeModeActive) {
        const float eqH = UIManager::dp(ctx, 40.0f);
        drawSpectrumStrip(ctx.liveSpectrum, contentW, eqH, UIManager::dp(ctx, 10.0f));
        ImGui::Spacing();
    }

    if (UIManager::neonButton("BROWSE LOCAL MUSIC (MP3 / WAV / OGG)",
                              ImVec2(contentW, btnH + UIManager::dp(ctx, 6.0f)),
                              true,
                              !ctx.trackLoading,
                              NeonIcon::Music)) {
        ctx.browseLocalMusicRequested = true;
    }

    ImGui::Spacing();
    if (ctx.trackLoading && !ctx.isBuiltInTrackSelected && !ctx.youtubeModeActive) {
        ImGui::TextColored(
            ImVec4(0.0f, 0.941f, 1.0f, 0.98f),
            "Decoding & analyzing audio BeatMap — please wait...");
    } else if (!ctx.localAudioStatusText.empty()) {
        ImGui::TextColored(
            ImVec4(0.55f, 0.98f, 0.78f, 0.95f),
            "%s",
            ctx.localAudioStatusText.c_str());
    } else {
        ImGui::TextColored(
            ImVec4(0.75f, 0.86f, 0.96f, 0.90f),
            "Imports device audio via Android SAF, detects BPM + beats, and caches BeatMaps locally.");
    }
    ImGui::Spacing();

    UIManager::drawNeonHeading("RECENT LOCAL TRACKS");

    if (ctx.profile == nullptr || ctx.profile->recentLocalTracks.empty()) {
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const float boxH = UIManager::dp(ctx, 74.0f);
        ImGui::Dummy(ImVec2(contentW, boxH));
        UIManager::drawGlassCard(ImGui::GetWindowDrawList(),
                                 p0,
                                 ImVec2(p0.x + contentW, p0.y + boxH),
                                 UIManager::dp(ctx, 12.0f),
                                 IM_COL32(18, 22, 48, 195),
                                 IM_COL32(10, 12, 28, 210),
                                 IM_COL32(115, 210, 255, 85),
                                 1.05f,
                                 false);
        ImGui::GetWindowDrawList()->AddText(
            body,
            baseFont * 0.94f,
            ImVec2(p0.x + UIManager::dp(ctx, 16.0f), p0.y + (boxH - baseFont) * 0.5f),
            IM_COL32(185, 205, 230, 220),
            "No local tracks imported yet. Tap Browse Local Music above to choose an audio file.");
        return;
    }

    const float rowH = std::max(btnH + UIManager::dp(ctx, 16.0f), UIManager::dp(ctx, 68.0f));
    const float selectW = UIManager::dp(ctx, 134.0f);
    const float radius = UIManager::dp(ctx, 12.0f);

    for (std::size_t i = 0; i < ctx.profile->recentLocalTracks.size(); ++i) {
        const RecentLocalTrack& track = ctx.profile->recentLocalTracks[i];
        const bool isSelected =
            !ctx.isBuiltInTrackSelected &&
            !ctx.youtubeModeActive &&
            ctx.selectedTrackHash == track.idHash;

        ImGui::PushID(static_cast<int>(i));
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const ImVec2 p1(p0.x + contentW, p0.y + rowH);
        ImDrawList* draw = ImGui::GetWindowDrawList();

        UIManager::drawGlassCard(draw,
                                 p0,
                                 p1,
                                 radius,
                                 isSelected ? IM_COL32(42, 22, 74, 224) : IM_COL32(20, 26, 54, 205),
                                 isSelected ? IM_COL32(20, 12, 44, 232) : IM_COL32(11, 14, 32, 220),
                                 isSelected ? IM_COL32(255, 52, 155, 225) : IM_COL32(115, 210, 255, 85),
                                 isSelected ? 1.55f : 1.05f,
                                 isSelected);

        const float textX = p0.x + UIManager::dp(ctx, 16.0f);
        const float topY = p0.y + UIManager::dp(ctx, 12.0f);
        const char* title = track.displayName.empty() ? "Local Audio Track" : track.displayName.c_str();
        draw->AddText(disp, baseFont * 0.98f, ImVec2(textX, topY), IM_COL32(244, 250, 255, 255), title);

        const int durSec = static_cast<int>(std::max(0.0, track.durationSec));
        char metaBuf[96];
        std::snprintf(metaBuf,
                      sizeof(metaBuf),
                      "%.0f BPM  ·  %d:%02d  ·  LOCAL AUDIO",
                      track.bpm > 1.0f ? track.bpm : 120.0f,
                      durSec / 60,
                      durSec % 60);
        draw->AddText(body,
                      baseFont * 0.88f,
                      ImVec2(textX, topY + baseFont + UIManager::dp(ctx, 5.0f)),
                      IM_COL32(130, 232, 255, 220),
                      metaBuf);

        const auto hsIt = ctx.profile->highScores.find(track.idHash);
        if (hsIt != ctx.profile->highScores.end() && hsIt->second.bestScore > 0u) {
            char hsBuf[64];
            std::snprintf(hsBuf,
                          sizeof(hsBuf),
                          "BEST %llu (%s)",
                          static_cast<unsigned long long>(hsIt->second.bestScore),
                          hsIt->second.bestRank.c_str());
            draw->AddText(body, baseFont * 0.90f, ImVec2(p0.x + contentW * 0.48f, topY), IM_COL32(255, 214, 56, 255), hsBuf);
        }

        ImGui::SetCursorScreenPos(ImVec2(p1.x - selectW - UIManager::dp(ctx, 12.0f),
                                         p0.y + (rowH - btnH) * 0.5f));
        if (UIManager::neonButton("SELECT", ImVec2(selectW, btnH), isSelected, true, NeonIcon::ForwardChevron)) {
            ctx.isBuiltInTrackSelected = false;
            ctx.youtubeModeActive = false;
            ctx.selectLocalTrackRequested = true;
            ctx.selectedLocalTrackIdx = static_cast<int32_t>(i);
            ctx.selectedTrackHash = track.idHash;
            ctx.selectedTrackTitle = title;
            ctx.selectedTrackSubtitle = metaBuf;
            ctx.activeTrackBpm = (track.bpm > 1.0f) ? track.bpm : 120.0f;
            ctx.trackDurationSec = track.durationSec;
            ctx.requestScreen(ScreenId::MapMode);
        }

        ImGui::SetCursorScreenPos(ImVec2(p0.x, p1.y));
        ImGui::Dummy(ImVec2(contentW, UIManager::dp(ctx, 8.0f)));
        ImGui::PopID();
    }
}

void MusicHubScreen::renderYouTubeTab(ScreenContext& ctx, float availW, float /*availH*/) {
    const float contentW = std::max(UIManager::dp(ctx, 260.0f), availW - UIManager::dp(ctx, 10.0f));
    const float btnH = UIManager::touchMinHeight(ctx);
    ImFont* body = UIManager::bodyFont();
    const float baseFont = ImGui::GetFontSize();

    if (ctx.liveSpectrum != nullptr) {
        const float eqH = UIManager::dp(ctx, 36.0f);
        drawSpectrumStrip(ctx.liveSpectrum, contentW, eqH, UIManager::dp(ctx, 10.0f));
        ImGui::Spacing();
    }

    // 1. Capture Mode Status Pill + Live BPM Readout
    const bool liveReady = ctx.audioCaptureActive && !ctx.youtubeTapBpmFallback;
    const ImU32 statusTop = liveReady ? IM_COL32(14, 62, 54, 215) : IM_COL32(64, 34, 16, 215);
    const ImU32 statusBot = liveReady ? IM_COL32(8, 36, 34, 225) : IM_COL32(36, 18, 10, 225);
    const ImU32 statusBorder = liveReady ? IM_COL32(40, 245, 175, 200) : IM_COL32(255, 180, 48, 200);
    const char* statusTitle = liveReady ? "LIVE AUDIO CAPTURE READY"
                                        : "TAP-BPM SYNC FALLBACK";

    const ImVec2 stP0 = ImGui::GetCursorScreenPos();
    const float stH = UIManager::dp(ctx, 40.0f);
    ImGui::Dummy(ImVec2(contentW, stH));
    UIManager::drawGlassCard(ImGui::GetWindowDrawList(),
                             stP0,
                             ImVec2(stP0.x + contentW, stP0.y + stH),
                             stH * 0.5f,
                             statusTop,
                             statusBot,
                             statusBorder,
                             1.2f,
                             false);

    const float shownBpm = liveReady ? ctx.activeTrackBpm : ctx.manualTapBpm;
    char statusLine[224];
    std::snprintf(statusLine,
                  sizeof(statusLine),
                  "%s (%.0f BPM)%s%s",
                  statusTitle,
                  shownBpm,
                  ctx.audioCaptureStatusReason.empty() ? "" : "  —  ",
                  ctx.audioCaptureStatusReason.empty() ? "" : ctx.audioCaptureStatusReason.c_str());
    ImGui::GetWindowDrawList()->AddText(
        body,
        baseFont * 0.94f,
        ImVec2(stP0.x + UIManager::dp(ctx, 16.0f),
               stP0.y + (stH - baseFont * 0.94f) * 0.5f),
        liveReady ? IM_COL32(130, 255, 205, 255) : IM_COL32(255, 218, 115, 255),
        statusLine);

    if (!ctx.youtubeVideoTitle.empty()) {
        ImGui::Spacing();
        const char* stateLabel = (ctx.youtubePlayerState == 1) ? "PLAYING"
                                 : (ctx.youtubePlayerState == 2) ? "PAUSED"
                                 : (ctx.youtubePlayerState == 3) ? "BUFFERING"
                                 : (ctx.youtubePlayerState == 0) ? "ENDED"
                                                                 : "READY";
        ImGui::TextColored(ImVec4(0.0f, 0.941f, 1.0f, 0.96f),
                           "PiP Video [%s]: %s",
                           stateLabel,
                           ctx.youtubeVideoTitle.c_str());
    }

    ImGui::Spacing();

    // 2. URL Paste Input Box + Launch YouTube Action
    const float clearW = UIManager::dp(ctx, 92.0f);
    const float launchW = UIManager::dp(ctx, 184.0f);
    const float inputW = std::max(UIManager::dp(ctx, 140.0f),
                                  contentW - clearW - launchW - UIManager::dp(ctx, 16.0f));

    ImGui::SetNextItemWidth(inputW);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(UIManager::dp(ctx, 12.0f), UIManager::dp(ctx, 12.0f)));
    ImGui::InputTextWithHint("##YtUrlInput",
                             "Paste YouTube URL (youtube.com / youtu.be / music.youtube.com)",
                             ytUrlBuffer_.data(),
                             ytUrlBuffer_.size());
    ImGui::PopStyleVar();

    ImGui::SameLine(0.0f, UIManager::dp(ctx, 8.0f));
    if (UIManager::neonButton("CLEAR", ImVec2(clearW, btnH), false, ytUrlBuffer_[0] != '\0')) {
        ytUrlBuffer_[0] = '\0';
    }

    ImGui::SameLine(0.0f, UIManager::dp(ctx, 8.0f));
    if (UIManager::neonButton("LAUNCH YT", ImVec2(launchW, btnH), true, true, NeonIcon::Play)) {
        ctx.openYouTubeRequested = true;
        ctx.requestedYouTubeUrl =
            (ytUrlBuffer_[0] != '\0') ? std::string(ytUrlBuffer_.data())
                                      : std::string("https://www.youtube.com");
        ctx.youtubeModeActive = true;
        ctx.isBuiltInTrackSelected = false;
    }

    ImGui::Spacing();

    // 3. Audio Capture Consent Card + Controls
    const float consentW = contentW;
    const ImVec2 conP0 = ImGui::GetCursorScreenPos();
    const float textBlockH = ImGui::GetTextLineHeightWithSpacing() * 2.4f;
    const float conH = textBlockH + btnH + UIManager::dp(ctx, 32.0f);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    UIManager::drawGlassCard(draw,
                             conP0,
                             ImVec2(conP0.x + consentW, conP0.y + conH),
                             UIManager::dp(ctx, 12.0f),
                             IM_COL32(20, 26, 54, 205),
                             IM_COL32(11, 14, 32, 220),
                             IM_COL32(115, 210, 255, 95),
                             1.1f,
                             false);

    ImGui::SetCursorScreenPos(ImVec2(conP0.x + UIManager::dp(ctx, 14.0f), conP0.y + UIManager::dp(ctx, 12.0f)));
    ImGui::PushTextWrapPos(conP0.x + consentW - UIManager::dp(ctx, 14.0f));
    ImGui::TextColored(
        ImVec4(0.84f, 0.92f, 1.0f, 0.95f),
        "Android Audio Capture Consent: Granting MediaProjection audio capture lets NEON VELOCITY "
        "sync beat orbs directly to YouTube audio in real time (nothing is saved or recorded). "
        "Declining or restricted ROMs seamlessly fall back to Tap-BPM Sync.");
    ImGui::PopTextWrapPos();

    const float actY = conP0.y + conH - btnH - UIManager::dp(ctx, 12.0f);
    const float capBtnW = UIManager::dp(ctx, 232.0f);
    const float tapToggleW = UIManager::dp(ctx, 200.0f);
    const float raceYtW = std::max(UIManager::dp(ctx, 150.0f),
                                   consentW - capBtnW - tapToggleW - UIManager::dp(ctx, 44.0f));

    ImGui::SetCursorScreenPos(ImVec2(conP0.x + UIManager::dp(ctx, 14.0f), actY));
    const char* capBtnLabel = ctx.audioCaptureActive ? "STOP AUDIO CAPTURE" : "GRANT CAPTURE";
    if (UIManager::neonButton(capBtnLabel, ImVec2(capBtnW, btnH), !ctx.audioCaptureActive, true)) {
        if (ctx.audioCaptureActive) {
            ctx.stopAudioCaptureRequested = true;
        } else {
            ctx.requestAudioCaptureRequested = true;
        }
    }

    ImGui::SetCursorScreenPos(ImVec2(conP0.x + UIManager::dp(ctx, 22.0f) + capBtnW, actY));
    if (UIManager::neonButton(ctx.youtubeTapBpmFallback ? "TAP-BPM: ON" : "USE TAP-BPM",
                              ImVec2(tapToggleW, btnH),
                              ctx.youtubeTapBpmFallback,
                              true)) {
        ctx.youtubeTapBpmFallback = !ctx.youtubeTapBpmFallback;
        if (ctx.youtubeTapBpmFallback) {
            ctx.activeTrackBpm = ctx.manualTapBpm;
        }
    }

    ImGui::SetCursorScreenPos(ImVec2(conP0.x + consentW - raceYtW - UIManager::dp(ctx, 14.0f), actY));
    if (UIManager::neonButton("SELECT MAP",
                              ImVec2(raceYtW, btnH),
                              true,
                              ctx.youtubeModeActive || ctx.youtubePipActive || ytUrlBuffer_[0] != '\0',
                              NeonIcon::ForwardChevron)) {
        ctx.youtubeModeActive = true;
        ctx.isBuiltInTrackSelected = false;
        ctx.activeTrackBpm =
            (ctx.audioCaptureActive && !ctx.youtubeTapBpmFallback) ? ctx.activeTrackBpm : ctx.manualTapBpm;
        ctx.selectedTrackTitle =
            !ctx.youtubeVideoTitle.empty() ? ctx.youtubeVideoTitle : std::string("YouTube Live Track");
        if (ytUrlBuffer_[0] != '\0' && !ctx.youtubePipActive) {
            ctx.openYouTubeRequested = true;
            ctx.requestedYouTubeUrl = std::string(ytUrlBuffer_.data());
        }
        ctx.requestScreen(ScreenId::MapMode);
    }

    ImGui::SetCursorScreenPos(ImVec2(conP0.x, conP0.y + conH + UIManager::dp(ctx, 12.0f)));

    // Tap-BPM Preset Slider when fallback is enabled
    if (ctx.youtubeTapBpmFallback || !ctx.audioCaptureActive) {
        ImGui::SetNextItemWidth(std::min(UIManager::dp(ctx, 280.0f), contentW * 0.55f));
        if (ImGui::SliderFloat("Fallback Tempo (BPM)##TapBpmSlider",
                               &ctx.manualTapBpm,
                               90.0f,
                               160.0f,
                               "%.0f BPM")) {
            ctx.manualTapBpm = std::clamp(ctx.manualTapBpm, 90.0f, 160.0f);
            if (ctx.youtubeModeActive) {
                ctx.activeTrackBpm = ctx.manualTapBpm;
            }
        }
        ImGui::Spacing();
    }

    // 4. Recent YouTube URL History List
    UIManager::drawNeonHeading("RECENT YOUTUBE URLS");
    if (ctx.profile == nullptr || ctx.profile->recentYouTubeUrls.empty()) {
        ImGui::TextColored(ImVec4(0.66f, 0.76f, 0.90f, 0.85f),
                           "No recent YouTube links yet. Paste a link above and tap Launch YT.");
        return;
    }

    for (std::size_t i = 0; i < ctx.profile->recentYouTubeUrls.size(); ++i) {
        const std::string& url = ctx.profile->recentYouTubeUrls[i];
        ImGui::PushID(static_cast<int>(i));
        char rowLabel[192];
        std::snprintf(rowLabel, sizeof(rowLabel), "%.150s##YtHist%zu", url.c_str(), i);
        if (UIManager::neonButton(rowLabel, ImVec2(contentW, btnH), false, true)) {
            std::snprintf(ytUrlBuffer_.data(), ytUrlBuffer_.size(), "%s", url.c_str());
        }
        ImGui::PopID();
    }
}

}  // namespace neon
