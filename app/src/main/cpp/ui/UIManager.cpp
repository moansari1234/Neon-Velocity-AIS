#include "ui/UIManager.hpp"

#include "core/InputManager.hpp"
#include "gameplay/VehicleController.hpp"

#ifdef __ANDROID__
#include <android/asset_manager.h>
#endif

#include <imgui.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace neon {

namespace {
constexpr const char* kLaneNames[3] = {"LEFT", "CENTER", "RIGHT"};

ImFont* gBodyFont = nullptr;
ImFont* gDisplayFont = nullptr;

const char* findRenderedTextEnd(const char* text) noexcept {
    if (!text) {
        return nullptr;
    }
    const char* p = text;
    while (*p != '\0') {
        if (p[0] == '#' && p[1] == '#') {
            return p;
        }
        ++p;
    }
    return p;
}

#ifdef __ANDROID__
ImFont* loadAssetFont(ImGuiIO& io,
                      AAssetManager* assetManager,
                      const char* assetPath,
                      float rasterPx,
                      float logicalPx) noexcept {
    if (!assetManager || !assetPath) {
        return nullptr;
    }
    AAsset* asset = AAssetManager_open(assetManager, assetPath, AASSET_MODE_BUFFER);
    if (!asset) {
        return nullptr;
    }
    const off_t len = AAsset_getLength(asset);
    if (len <= 0 || len > 8 * 1024 * 1024) {
        AAsset_close(asset);
        return nullptr;
    }

    void* buffer = IM_ALLOC(static_cast<size_t>(len));
    if (!buffer) {
        AAsset_close(asset);
        return nullptr;
    }
    const int bytesRead = AAsset_read(asset, buffer, static_cast<size_t>(len));
    AAsset_close(asset);
    if (bytesRead != static_cast<int>(len)) {
        IM_FREE(buffer);
        return nullptr;
    }

    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = true;
    cfg.OversampleH = 2;
    cfg.OversampleV = 2;
    cfg.PixelSnapH = false;
    ImFont* font = io.Fonts->AddFontFromMemoryTTF(buffer, static_cast<int>(len), rasterPx, &cfg);
    if (font != nullptr && rasterPx > 0.0f) {
        font->Scale = logicalPx / rasterPx;
    }
    return font;
}
#endif

ImU32 scaleAlpha(ImU32 col, float mult) noexcept {
    const float a = static_cast<float>((col >> IM_COL32_A_SHIFT) & 0xFFu);
    const auto newA = static_cast<ImU32>(std::clamp(a * mult, 0.0f, 255.0f));
    return (col & ~IM_COL32_A_MASK) | (newA << IM_COL32_A_SHIFT);
}

void formatCompactCredits(uint64_t val, char* buf, std::size_t cap) noexcept {
    if (!buf || cap == 0u) {
        return;
    }
    char raw[32];
    const int len = std::snprintf(raw, sizeof(raw), "%llu", static_cast<unsigned long long>(val));
    if (len <= 0) {
        std::snprintf(buf, cap, "0");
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
        buf[i] = rev[r - 1u - i];
    }
    buf[outLen] = '\0';
}

}  // namespace

UIManager::~UIManager() {
    shutdown();
}

void UIManager::loadFonts(AAssetManager* assetManager) noexcept {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    gBodyFont = nullptr;
    gDisplayFont = nullptr;

#ifdef __ANDROID__
    gBodyFont = loadAssetFont(io, assetManager, "fonts/rajdhani.ttf", 34.0f, 17.5f);
    gDisplayFont = loadAssetFont(io, assetManager, "fonts/orbitron.ttf", 48.0f, 18.0f);
#else
    (void)assetManager;
#endif

    if (gBodyFont == nullptr) {
        gBodyFont = io.Fonts->AddFontDefault();
    }
    if (gDisplayFont == nullptr) {
        gDisplayFont = gBodyFont;
    }
    io.FontDefault = gBodyFont;
}

bool UIManager::init(int32_t widthPx,
                     int32_t heightPx,
                     float densityScale,
                     AAssetManager* assetManager) {
    shutdown();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;  // Do not write imgui.ini to read-only cwd on Android
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_IsTouchScreen;

    loadFonts(assetManager);
    setViewport(widthPx, heightPx, densityScale);
    applySynthwaveTheme(densityScale_);

    if (!ImGui_ImplOpenGL3_Init("#version 300 es")) {
        gBodyFont = nullptr;
        gDisplayFont = nullptr;
        ImGui::DestroyContext();
        return false;
    }

    initialized_ = true;
    return true;
}

void UIManager::setViewport(int32_t widthPx, int32_t heightPx, float densityScale) noexcept {
    widthPx_ = std::max(1, widthPx);
    heightPx_ = std::max(1, heightPx);
    const float clampedDensity = std::clamp(densityScale, 0.75f, 4.0f);
    const bool densityChanged = std::fabs(clampedDensity - densityScale_) > 0.01f;
    densityScale_ = clampedDensity;

    if (ImGui::GetCurrentContext() != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(static_cast<float>(widthPx_), static_cast<float>(heightPx_));
        io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
        if (densityChanged && initialized_) {
            applySynthwaveTheme(densityScale_);
        }
    }
}

void UIManager::shutdown() noexcept {
    if (initialized_) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui::DestroyContext();
        initialized_ = false;
    }
    gBodyFont = nullptr;
    gDisplayFont = nullptr;
    hasEnteredInitialScreen_ = false;
    activeScreenId_ = ScreenId::Title;
    for (auto& rect : interactiveRects_) {
        rect.active = false;
    }
}

void UIManager::feedTouchEvent(float x, float y, bool down) noexcept {
    if (!initialized_) {
        return;
    }
    ImGuiIO& io = ImGui::GetIO();
    io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
    io.AddMousePosEvent(x, y);
    io.AddMouseButtonEvent(0, down);
}

bool UIManager::isPointInsideUi(float x, float y) const noexcept {
    for (const auto& rect : interactiveRects_) {
        if (rect.contains(x, y)) {
            return true;
        }
    }
    return false;
}

ImFont* UIManager::displayFont() noexcept {
    return gDisplayFont ? gDisplayFont : ImGui::GetFont();
}

ImFont* UIManager::bodyFont() noexcept {
    return gBodyFont ? gBodyFont : ImGui::GetFont();
}

void UIManager::applySynthwaveTheme(float densityScale) noexcept {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style = ImGuiStyle{};

    style.WindowRounding = 12.0f;
    style.ChildRounding = 10.0f;
    style.FrameRounding = 8.0f;
    style.GrabRounding = 8.0f;
    style.PopupRounding = 10.0f;
    style.ScrollbarRounding = 8.0f;
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.WindowPadding = ImVec2(14.0f, 12.0f);
    style.FramePadding = ImVec2(12.0f, 8.0f);
    style.ItemSpacing = ImVec2(10.0f, 8.0f);
    style.ScrollbarSize = 10.0f;

    const float scale = std::clamp(densityScale * 0.72f, 1.0f, 2.5f);
    style.ScaleAllSizes(scale);

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.039f, 0.051f, 0.118f, 0.84f);
    colors[ImGuiCol_ChildBg] = ImVec4(0.035f, 0.047f, 0.110f, 0.00f);
    colors[ImGuiCol_PopupBg] = ImVec4(0.047f, 0.059f, 0.137f, 0.96f);
    colors[ImGuiCol_Border] = ImVec4(0.45f, 0.82f, 1.00f, 0.34f);
    colors[ImGuiCol_Separator] = ImVec4(0.45f, 0.82f, 1.00f, 0.22f);
    colors[ImGuiCol_Text] = ImVec4(0.95f, 0.97f, 1.00f, 1.00f);
    colors[ImGuiCol_TextDisabled] = ImVec4(0.55f, 0.62f, 0.76f, 0.72f);
    colors[ImGuiCol_FrameBg] = ImVec4(0.07f, 0.09f, 0.20f, 0.85f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.12f, 0.16f, 0.32f, 0.92f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.18f, 0.12f, 0.34f, 0.95f);
    colors[ImGuiCol_Button] = ImVec4(0.11f, 0.13f, 0.28f, 0.90f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.96f, 0.12f, 0.54f, 0.82f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.00f, 0.90f, 1.00f, 0.82f);
    colors[ImGuiCol_SliderGrab] = ImVec4(0.00f, 0.941f, 1.00f, 0.95f);
    colors[ImGuiCol_SliderGrabActive] = ImVec4(1.00f, 0.08f, 0.54f, 1.00f);
    colors[ImGuiCol_CheckMark] = ImVec4(0.00f, 0.941f, 1.00f, 1.00f);
    colors[ImGuiCol_Header] = ImVec4(1.00f, 0.08f, 0.54f, 0.58f);
    colors[ImGuiCol_HeaderHovered] = ImVec4(1.00f, 0.08f, 0.54f, 0.80f);
    colors[ImGuiCol_HeaderActive] = ImVec4(0.00f, 0.941f, 1.00f, 0.78f);
    colors[ImGuiCol_TitleBgActive] = ImVec4(0.08f, 0.05f, 0.18f, 0.95f);
    colors[ImGuiCol_ScrollbarBg] = ImVec4(0.04f, 0.05f, 0.12f, 0.35f);
    colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.00f, 0.941f, 1.00f, 0.38f);
    colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(1.00f, 0.08f, 0.54f, 0.72f);

    ImGui::GetIO().FontGlobalScale = scale;
}

void UIManager::recordCurrentWindowRect(std::size_t slot) noexcept {
    if (slot >= interactiveRects_.size()) {
        return;
    }
    const ImVec2 pos = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    interactiveRects_[slot] = UiRect{
        .x0 = pos.x,
        .y0 = pos.y,
        .x1 = pos.x + size.x,
        .y1 = pos.y + size.y,
        .active = true,
    };
}

IScreen* UIManager::screenForId(ScreenId id) noexcept {
    switch (id) {
        case ScreenId::Title:
            return &titleScreen_;
        case ScreenId::MainMenu:
            return &mainMenuScreen_;
        case ScreenId::MusicHub:
            return &musicHubScreen_;
        case ScreenId::Garage:
            return &garageScreen_;
        case ScreenId::MapMode:
            return &mapModeScreen_;
        case ScreenId::Settings:
            return &settingsScreen_;
        case ScreenId::Playing:
            return &hudScreen_;
        case ScreenId::Paused:
            return &pauseScreen_;
        case ScreenId::Results:
            return &resultsScreen_;
    }
    return &titleScreen_;
}

void UIManager::beginFrame(float dtSec) noexcept {
    if (!initialized_) {
        return;
    }
    ImGuiIO& io = ImGui::GetIO();
    io.DeltaTime = (dtSec > 0.0f) ? dtSec : (1.0f / 60.0f);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();

    for (auto& rect : interactiveRects_) {
        rect.active = false;
    }
}

void UIManager::renderScreen(ScreenContext& ctx) noexcept {
    if (!initialized_) {
        return;
    }

    ctx.clearInteractiveRects();

    if (!hasEnteredInitialScreen_) {
        activeScreenId_ = ctx.activeScreen;
        if (IScreen* initial = screenForId(activeScreenId_)) {
            initial->onEnter(ctx);
        }
        hasEnteredInitialScreen_ = true;
    } else if (ctx.activeScreen != activeScreenId_) {
        if (IScreen* prev = screenForId(activeScreenId_)) {
            prev->onExit(ctx);
        }
        activeScreenId_ = ctx.activeScreen;
        if (IScreen* next = screenForId(activeScreenId_)) {
            next->onEnter(ctx);
        }
    }

    if (IScreen* current = screenForId(activeScreenId_)) {
        current->render(ctx);
    }

    for (std::size_t i = 0; i < interactiveRects_.size(); ++i) {
        interactiveRects_[i] = ctx.interactiveRects[i];
    }
}

float UIManager::uiScale(const ScreenContext& ctx) noexcept {
    const float density = std::isfinite(ctx.densityScale) ? ctx.densityScale : 2.0f;
    return std::clamp(density * 0.72f, 1.0f, 2.5f);
}

float UIManager::dp(const ScreenContext& ctx, float dpVal) noexcept {
    const float density = std::isfinite(ctx.densityScale) ? std::clamp(ctx.densityScale, 0.75f, 4.0f) : 2.0f;
    return dpVal * density;
}

float UIManager::touchMinHeight(const ScreenContext& ctx) noexcept {
    return dp(ctx, 48.0f);
}

void UIManager::recordWindowInteractive(ScreenContext& ctx) noexcept {
    const ImVec2 pos = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    ctx.addInteractiveRect(pos.x, pos.y, pos.x + size.x, pos.y + size.y);
}

void UIManager::drawVectorIcon(ImDrawList* draw,
                               NeonIcon icon,
                               const ImVec2& center,
                               float radius,
                               ImU32 color,
                               float thickness) noexcept {
    if (!draw || icon == NeonIcon::None || radius <= 1.0f) {
        return;
    }
    const float r = radius;
    switch (icon) {
        case NeonIcon::None:
            break;

        case NeonIcon::Play: {
            const ImVec2 a(center.x - r * 0.42f, center.y - r * 0.62f);
            const ImVec2 b(center.x + r * 0.68f, center.y);
            const ImVec2 c(center.x - r * 0.42f, center.y + r * 0.62f);
            draw->AddTriangleFilled(a, b, c, color);
            break;
        }

        case NeonIcon::BackChevron: {
            const ImVec2 pts[3] = {
                ImVec2(center.x + r * 0.30f, center.y - r * 0.58f),
                ImVec2(center.x - r * 0.36f, center.y),
                ImVec2(center.x + r * 0.30f, center.y + r * 0.58f),
            };
            draw->AddPolyline(pts, 3, color, 0, thickness * 1.15f);
            break;
        }

        case NeonIcon::ForwardChevron: {
            const ImVec2 pts[3] = {
                ImVec2(center.x - r * 0.28f, center.y - r * 0.55f),
                ImVec2(center.x + r * 0.36f, center.y),
                ImVec2(center.x - r * 0.28f, center.y + r * 0.55f),
            };
            draw->AddPolyline(pts, 3, color, 0, thickness * 1.15f);
            break;
        }

        case NeonIcon::Car: {
            const ImVec2 hull[6] = {
                ImVec2(center.x - r * 0.85f, center.y + r * 0.18f),
                ImVec2(center.x - r * 0.72f, center.y - r * 0.22f),
                ImVec2(center.x - r * 0.28f, center.y - r * 0.52f),
                ImVec2(center.x + r * 0.34f, center.y - r * 0.52f),
                ImVec2(center.x + r * 0.84f, center.y - r * 0.12f),
                ImVec2(center.x + r * 0.84f, center.y + r * 0.18f),
            };
            draw->AddPolyline(hull, 6, color, ImDrawFlags_Closed, thickness);
            draw->AddCircleFilled(ImVec2(center.x - r * 0.45f, center.y + r * 0.30f), r * 0.22f, color, 12);
            draw->AddCircleFilled(ImVec2(center.x + r * 0.48f, center.y + r * 0.30f), r * 0.22f, color, 12);
            break;
        }

        case NeonIcon::Globe: {
            draw->AddCircle(center, r * 0.76f, color, 20, thickness);
            draw->AddEllipse(center, ImVec2(r * 0.36f, r * 0.76f), color, 0.0f, 18, thickness * 0.85f);
            draw->AddLine(ImVec2(center.x - r * 0.72f, center.y),
                          ImVec2(center.x + r * 0.72f, center.y),
                          color,
                          thickness * 0.85f);
            break;
        }

        case NeonIcon::Gear: {
            draw->AddCircle(center, r * 0.38f, color, 16, thickness);
            for (int i = 0; i < 6; ++i) {
                const float ang = static_cast<float>(i) * 1.0471975f;
                const ImVec2 pA(center.x + std::cos(ang) * r * 0.48f,
                                center.y + std::sin(ang) * r * 0.48f);
                const ImVec2 pB(center.x + std::cos(ang) * r * 0.78f,
                                center.y + std::sin(ang) * r * 0.78f);
                draw->AddLine(pA, pB, color, thickness * 1.2f);
            }
            break;
        }

        case NeonIcon::Music: {
            const float stemX = center.x + r * 0.16f;
            draw->AddCircleFilled(ImVec2(stemX - r * 0.28f, center.y + r * 0.38f), r * 0.26f, color, 14);
            draw->AddLine(ImVec2(stemX - r * 0.06f, center.y + r * 0.36f),
                          ImVec2(stemX - r * 0.06f, center.y - r * 0.56f),
                          color,
                          thickness * 1.05f);
            const ImVec2 flag[3] = {
                ImVec2(stemX - r * 0.06f, center.y - r * 0.56f),
                ImVec2(stemX + r * 0.46f, center.y - r * 0.32f),
                ImVec2(stemX + r * 0.34f, center.y - r * 0.05f),
            };
            draw->AddPolyline(flag, 3, color, 0, thickness * 1.05f);
            break;
        }

        case NeonIcon::Pause: {
            const float barW = std::max(2.2f, r * 0.28f);
            const float gap = r * 0.24f;
            draw->AddRectFilled(
                ImVec2(center.x - gap - barW, center.y - r * 0.58f),
                ImVec2(center.x - gap, center.y + r * 0.58f),
                color,
                1.5f);
            draw->AddRectFilled(
                ImVec2(center.x + gap, center.y - r * 0.58f),
                ImVec2(center.x + gap + barW, center.y + r * 0.58f),
                color,
                1.5f);
            break;
        }

        case NeonIcon::Check: {
            const ImVec2 pts[3] = {
                ImVec2(center.x - r * 0.55f, center.y + r * 0.02f),
                ImVec2(center.x - r * 0.14f, center.y + r * 0.46f),
                ImVec2(center.x + r * 0.60f, center.y - r * 0.42f),
            };
            draw->AddPolyline(pts, 3, color, 0, thickness * 1.25f);
            break;
        }

        case NeonIcon::Lock: {
            draw->AddRect(
                ImVec2(center.x - r * 0.48f, center.y - r * 0.05f),
                ImVec2(center.x + r * 0.48f, center.y + r * 0.62f),
                color,
                2.0f,
                0,
                thickness);
            draw->PathArcTo(ImVec2(center.x, center.y - r * 0.08f), r * 0.34f, 3.14159f, 6.28318f, 12);
            draw->PathStroke(color, 0, thickness);
            break;
        }

        case NeonIcon::Sparkle: {
            const ImVec2 pts[4] = {
                ImVec2(center.x, center.y - r * 0.72f),
                ImVec2(center.x + r * 0.54f, center.y),
                ImVec2(center.x, center.y + r * 0.72f),
                ImVec2(center.x - r * 0.54f, center.y),
            };
            draw->AddConvexPolyFilled(pts, 4, color);
            break;
        }

        case NeonIcon::Restart: {
            draw->PathArcTo(center, r * 0.62f, 0.45f, 5.45f, 18);
            draw->PathStroke(color, 0, thickness);
            const ImVec2 tip(center.x + std::cos(5.45f) * r * 0.62f,
                             center.y + std::sin(5.45f) * r * 0.62f);
            draw->AddTriangleFilled(
                ImVec2(tip.x - r * 0.30f, tip.y - r * 0.10f),
                ImVec2(tip.x + r * 0.22f, tip.y + r * 0.12f),
                ImVec2(tip.x + r * 0.04f, tip.y - r * 0.36f),
                color);
            break;
        }

        case NeonIcon::Sliders: {
            for (int row = -1; row <= 1; ++row) {
                const float y = center.y + static_cast<float>(row) * r * 0.46f;
                draw->AddLine(ImVec2(center.x - r * 0.68f, y),
                              ImVec2(center.x + r * 0.68f, y),
                              color,
                              thickness * 0.9f);
                const float knobX = center.x + ((row == 0) ? r * 0.25f : -r * 0.24f);
                draw->AddCircleFilled(ImVec2(knobX, y), r * 0.18f, color, 10);
            }
            break;
        }
    }
}

void UIManager::drawGlassCard(ImDrawList* draw,
                              const ImVec2& p0,
                              const ImVec2& p1,
                              float radius,
                              ImU32 topCol,
                              ImU32 botCol,
                              ImU32 borderCol,
                              float thickness,
                              bool glowHalo) noexcept {
    if (!draw) {
        return;
    }
    const float w = p1.x - p0.x;
    const float h = p1.y - p0.y;
    if (w <= 2.0f || h <= 2.0f) {
        return;
    }
    const float r = std::clamp(radius, 0.0f, std::min(w, h) * 0.45f);

    if (glowHalo && (borderCol & IM_COL32_A_MASK) != 0u) {
        draw->AddRect(
            ImVec2(p0.x - 1.5f, p0.y - 1.5f),
            ImVec2(p1.x + 1.5f, p1.y + 1.5f),
            scaleAlpha(borderCol, 0.20f),
            r + 1.5f,
            0,
            thickness + 3.0f);
    }

    if ((topCol & IM_COL32_A_MASK) != 0u || (botCol & IM_COL32_A_MASK) != 0u) {
        draw->AddRectFilled(p0, p1, botCol, r);
        const float sheenH = std::min(h * 0.52f, r * 2.2f + 16.0f);
        if (sheenH > 2.0f) {
            draw->AddRectFilled(p0, ImVec2(p1.x, p0.y + sheenH), topCol, r, ImDrawFlags_RoundCornersTop);
        }
        // Subtle frosted top specular edge
        const float inset = std::max(4.0f, r * 0.72f);
        if (p1.x - p0.x > inset * 2.0f) {
            draw->AddLine(
                ImVec2(p0.x + inset, p0.y + 1.25f),
                ImVec2(p1.x - inset, p0.y + 1.25f),
                IM_COL32(210, 244, 255, 42),
                1.0f);
        }
    }

    if ((borderCol & IM_COL32_A_MASK) != 0u && thickness > 0.0f) {
        draw->AddRect(p0, p1, borderCol, r, 0, thickness);
    }
}

void UIManager::drawChamferedRect(ImDrawList* draw,
                                  const ImVec2& p0,
                                  const ImVec2& p1,
                                  float chamfer,
                                  ImU32 fillCol,
                                  ImU32 borderCol,
                                  float thickness) noexcept {
    // Unified frosted glass geometry across the codebase for clean anti-aliased polish.
    const ImU32 topTint = scaleAlpha(fillCol, 1.06f);
    drawGlassCard(draw, p0, p1, chamfer, topTint, fillCol, borderCol, thickness, thickness >= 1.65f);
}

bool UIManager::beginNeonPanel(const char* windowId,
                               const ImVec2& pos,
                               const ImVec2& size,
                               const ImVec2& pivot,
                               int windowFlags,
                               ScreenContext& ctx,
                               bool interactive,
                               ImU32 borderCol) noexcept {
    ImGui::SetNextWindowPos(pos, ImGuiCond_Always, pivot);
    ImGuiWindowFlags finalFlags = static_cast<ImGuiWindowFlags>(windowFlags) |
                                  ImGuiWindowFlags_NoDecoration |
                                  ImGuiWindowFlags_NoSavedSettings |
                                  ImGuiWindowFlags_NoMove |
                                  ImGuiWindowFlags_NoFocusOnAppearing |
                                  ImGuiWindowFlags_NoNav;

    if (size.x > 0.0f && size.y > 0.0f) {
        ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    } else {
        if (size.x > 0.0f || size.y > 0.0f) {
            ImGui::SetNextWindowSize(size, ImGuiCond_Always);
        }
        finalFlags |= ImGuiWindowFlags_AlwaysAutoResize;
    }

    if (!interactive) {
        finalFlags |= ImGuiWindowFlags_NoInputs;
    }

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);

    const bool open = ImGui::Begin(windowId ? windowId : "##NeonPanel", nullptr, finalFlags);
    if (open) {
        const ImVec2 wPos = ImGui::GetWindowPos();
        const ImVec2 wSize = ImGui::GetWindowSize();
        if ((finalFlags & ImGuiWindowFlags_NoBackground) == 0 &&
            wSize.x > 2.0f && wSize.y > 2.0f) {
            const float radius = std::clamp(dp(ctx, 14.0f), 6.0f, std::min(wSize.x, wSize.y) * 0.28f);
            const ImU32 subtleBorder = scaleAlpha(borderCol, 0.62f);
            drawGlassCard(ImGui::GetWindowDrawList(),
                          wPos,
                          ImVec2(wPos.x + wSize.x, wPos.y + wSize.y),
                          radius,
                          IM_COL32(18, 24, 52, 206),
                          IM_COL32(9, 11, 26, 224),
                          subtleBorder,
                          std::max(1.1f, dp(ctx, 1.0f)),
                          true);
        }
        if (interactive) {
            recordWindowInteractive(ctx);
        }
    }
    return open;
}

void UIManager::endNeonPanel() noexcept {
    ImGui::End();
    ImGui::PopStyleVar(1);
    ImGui::PopStyleColor(2);
}

void UIManager::drawNeonHeading(const char* text, const ImVec4& color) noexcept {
    if (!text || text[0] == '\0') {
        return;
    }
    ImFont* disp = displayFont();
    const float headingSize = ImGui::GetFontSize() * 1.08f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 textSize = disp->CalcTextSizeA(headingSize, 2048.0f, 0.0f, text);
    ImDrawList* draw = ImGui::GetWindowDrawList();

    const ImU32 mainCol = ImGui::ColorConvertFloat4ToU32(color);
    const ImU32 glowCol = ImGui::ColorConvertFloat4ToU32(
        ImVec4(color.x, color.y, color.z, color.w * 0.24f));

    draw->AddText(disp, headingSize, ImVec2(pos.x + 1.0f, pos.y + 1.0f), glowCol, text);
    draw->AddText(disp, headingSize, pos, mainCol, text);

    const float availW = std::max(textSize.x, ImGui::GetContentRegionAvail().x);
    const float lineW = std::min(availW, textSize.x + 28.0f);
    const float lineY = pos.y + textSize.y + 3.0f;
    const ImU32 fadeCol = ImGui::ColorConvertFloat4ToU32(
        ImVec4(color.x, color.y, color.z, 0.0f));
    draw->AddRectFilledMultiColor(
        ImVec2(pos.x, lineY),
        ImVec2(pos.x + lineW, lineY + 2.0f),
        mainCol,
        fadeCol,
        fadeCol,
        mainCol);

    ImGui::Dummy(ImVec2(textSize.x, textSize.y + 8.0f));
}

bool UIManager::neonButton(const char* label,
                           const ImVec2& size,
                           bool primary,
                           bool enabled,
                           NeonIcon icon) noexcept {
    const char* safeLabel = (label && label[0] != '\0') ? label : "##NeonBtn";
    const char* textEnd = findRenderedTextEnd(safeLabel);
    ImFont* disp = displayFont();
    const float labelPx = ImGui::GetFontSize() * 0.94f;
    const ImVec2 textSize = (textEnd > safeLabel)
                                ? disp->CalcTextSizeA(labelPx, 2048.0f, 0.0f, safeLabel, textEnd)
                                : ImVec2(0.0f, labelPx);
    const ImGuiStyle& style = ImGui::GetStyle();

    const float iconSpan = (icon != NeonIcon::None) ? (labelPx * 1.15f) : 0.0f;
    const float iconGap = (icon != NeonIcon::None && textEnd > safeLabel) ? (labelPx * 0.35f) : 0.0f;
    const float w = (size.x > 0.0f)
                        ? size.x
                        : std::max(textSize.x + iconSpan + iconGap + style.FramePadding.x * 2.4f, 64.0f);
    const float h = (size.y > 0.0f)
                        ? size.y
                        : std::max(textSize.y + style.FramePadding.y * 2.1f, 48.0f);

    if (!enabled) {
        ImGui::BeginDisabled(true);
    }
    const bool clicked = ImGui::InvisibleButton(safeLabel, ImVec2(w, h));
    if (!enabled) {
        ImGui::EndDisabled();
    }

    const bool hovered = enabled && ImGui::IsItemHovered();
    const bool held = enabled && ImGui::IsItemActive();
    const ImVec2 p0 = ImGui::GetItemRectMin();
    const ImVec2 p1 = ImGui::GetItemRectMax();
    ImDrawList* draw = ImGui::GetWindowDrawList();

    ImU32 topCol = IM_COL32(28, 36, 74, 218);
    ImU32 botCol = IM_COL32(16, 20, 46, 232);
    ImU32 borderCol = IM_COL32(115, 215, 255, 130);
    ImU32 textCol = IM_COL32(236, 245, 255, 255);
    ImU32 iconCol = IM_COL32(0, 240, 255, 245);

    if (!enabled) {
        topCol = IM_COL32(18, 20, 38, 165);
        botCol = IM_COL32(12, 14, 26, 175);
        borderCol = IM_COL32(95, 110, 140, 80);
        textCol = IM_COL32(145, 156, 182, 135);
        iconCol = textCol;
    } else if (primary) {
        if (held) {
            topCol = IM_COL32(0, 168, 210, 245);
            botCol = IM_COL32(14, 110, 175, 245);
            borderCol = IM_COL32(140, 250, 255, 255);
            iconCol = IM_COL32(255, 255, 255, 255);
        } else if (hovered) {
            topCol = IM_COL32(245, 28, 136, 240);
            botCol = IM_COL32(128, 18, 108, 240);
            borderCol = IM_COL32(255, 140, 210, 255);
            iconCol = IM_COL32(255, 255, 255, 255);
        } else {
            topCol = IM_COL32(198, 20, 114, 232);
            botCol = IM_COL32(94, 14, 92, 238);
            borderCol = IM_COL32(255, 72, 168, 225);
            iconCol = IM_COL32(255, 245, 252, 250);
        }
    } else {
        if (held) {
            topCol = IM_COL32(120, 24, 104, 235);
            botCol = IM_COL32(62, 14, 72, 235);
            borderCol = IM_COL32(255, 72, 168, 240);
            iconCol = IM_COL32(255, 130, 205, 255);
        } else if (hovered) {
            topCol = IM_COL32(42, 54, 108, 230);
            botCol = IM_COL32(24, 30, 68, 235);
            borderCol = IM_COL32(0, 245, 255, 235);
            iconCol = IM_COL32(0, 250, 255, 255);
        }
    }

    const float radius = std::clamp(h * 0.24f, 6.0f, 13.0f);
    drawGlassCard(draw,
                  p0,
                  p1,
                  radius,
                  topCol,
                  botCol,
                  borderCol,
                  held ? 1.8f : (primary ? 1.55f : 1.15f),
                  primary || hovered || held);

    const float contentW = iconSpan + iconGap + ((textEnd > safeLabel) ? textSize.x : 0.0f);
    float cursorX = p0.x + (w - contentW) * 0.5f;
    const float centerY = p0.y + h * 0.5f;

    if (icon != NeonIcon::None) {
        drawVectorIcon(draw,
                       icon,
                       ImVec2(cursorX + iconSpan * 0.5f, centerY),
                       iconSpan * 0.44f,
                       iconCol,
                       1.9f);
        cursorX += iconSpan + iconGap;
    }

    if (textEnd > safeLabel) {
        const ImVec2 textPos(cursorX, p0.y + (h - textSize.y) * 0.5f);
        draw->AddText(disp,
                      labelPx,
                      ImVec2(textPos.x + 1.0f, textPos.y + 1.0f),
                      IM_COL32(4, 6, 14, 165),
                      safeLabel,
                      textEnd);
        draw->AddText(disp, labelPx, textPos, textCol, safeLabel, textEnd);
    }

    return enabled && clicked;
}

bool UIManager::neonSegmentedTab(const char* label,
                                 const ImVec2& size,
                                 bool active,
                                 bool enabled,
                                 NeonIcon icon) noexcept {
    const char* safeLabel = (label && label[0] != '\0') ? label : "##SegTab";
    const char* textEnd = findRenderedTextEnd(safeLabel);
    ImFont* disp = displayFont();
    const float labelPx = ImGui::GetFontSize() * 0.90f;
    const ImVec2 textSize = (textEnd > safeLabel)
                                ? disp->CalcTextSizeA(labelPx, 2048.0f, 0.0f, safeLabel, textEnd)
                                : ImVec2(0.0f, labelPx);

    const float w = std::max(size.x, 72.0f);
    const float h = std::max(size.y, 48.0f);

    if (!enabled) {
        ImGui::BeginDisabled(true);
    }
    const bool clicked = ImGui::InvisibleButton(safeLabel, ImVec2(w, h));
    if (!enabled) {
        ImGui::EndDisabled();
    }

    const bool hovered = enabled && ImGui::IsItemHovered();
    const ImVec2 p0 = ImGui::GetItemRectMin();
    const ImVec2 p1 = ImGui::GetItemRectMax();
    ImDrawList* draw = ImGui::GetWindowDrawList();

    const float radius = std::clamp(h * 0.24f, 6.0f, 12.0f);
    if (active) {
        drawGlassCard(draw,
                      p0,
                      p1,
                      radius,
                      IM_COL32(34, 48, 96, 232),
                      IM_COL32(18, 24, 58, 240),
                      IM_COL32(0, 240, 255, 225),
                      1.5f,
                      true);
        const float barInset = std::max(10.0f, w * 0.16f);
        draw->AddRectFilledMultiColor(
            ImVec2(p0.x + barInset, p1.y - 3.5f),
            ImVec2(p1.x - barInset, p1.y - 1.0f),
            IM_COL32(0, 240, 255, 245),
            IM_COL32(255, 36, 142, 245),
            IM_COL32(255, 36, 142, 245),
            IM_COL32(0, 240, 255, 245));
    } else {
        drawGlassCard(draw,
                      p0,
                      p1,
                      radius,
                      hovered ? IM_COL32(28, 34, 68, 200) : IM_COL32(14, 18, 40, 165),
                      hovered ? IM_COL32(18, 22, 48, 210) : IM_COL32(10, 12, 28, 175),
                      hovered ? IM_COL32(130, 215, 255, 135) : IM_COL32(115, 165, 220, 58),
                      1.0f,
                      false);
    }

    const float iconSpan = (icon != NeonIcon::None) ? (labelPx * 1.12f) : 0.0f;
    const float iconGap = (icon != NeonIcon::None && textEnd > safeLabel) ? (labelPx * 0.34f) : 0.0f;
    const float contentW = iconSpan + iconGap + ((textEnd > safeLabel) ? textSize.x : 0.0f);
    float cursorX = p0.x + (w - contentW) * 0.5f;
    const float centerY = p0.y + h * 0.5f;

    const ImU32 fgCol = active
                            ? IM_COL32(246, 252, 255, 255)
                            : (hovered ? IM_COL32(215, 232, 250, 240) : IM_COL32(165, 184, 212, 215));
    const ImU32 icCol = active ? IM_COL32(0, 244, 255, 255) : fgCol;

    if (icon != NeonIcon::None) {
        drawVectorIcon(draw, icon, ImVec2(cursorX + iconSpan * 0.5f, centerY), iconSpan * 0.42f, icCol, 1.75f);
        cursorX += iconSpan + iconGap;
    }
    if (textEnd > safeLabel) {
        draw->AddText(disp,
                      labelPx,
                      ImVec2(cursorX, p0.y + (h - textSize.y) * 0.5f),
                      fgCol,
                      safeLabel,
                      textEnd);
    }

    return enabled && clicked;
}

void UIManager::drawPillBadge(ImDrawList* draw,
                              const ImVec2& p0,
                              const ImVec2& p1,
                              ImU32 fillCol,
                              ImU32 borderCol,
                              const char* text,
                              ImU32 textCol,
                              float fontSize) noexcept {
    if (!draw) {
        return;
    }
    const float h = p1.y - p0.y;
    const float r = std::max(2.0f, h * 0.5f);
    draw->AddRectFilled(p0, p1, fillCol, r);
    draw->AddRect(p0, p1, borderCol, r, 0, 1.1f);
    if (text && text[0] != '\0') {
        ImFont* font = ImGui::GetFont();
        const float px = (fontSize > 0.0f) ? fontSize : (ImGui::GetFontSize() * 0.82f);
        const ImVec2 sz = font->CalcTextSizeA(px, 1024.0f, 0.0f, text);
        draw->AddText(font,
                      px,
                      ImVec2(p0.x + (p1.x - p0.x - sz.x) * 0.5f, p0.y + (h - sz.y) * 0.5f),
                      textCol,
                      text);
    }
}

void UIManager::drawNeonProgressBar(float fraction01,
                                    const ImVec2& size,
                                    ImU32 colLeft,
                                    ImU32 colRight,
                                    const char* overlayText) noexcept {
    const float f = std::isfinite(fraction01) ? std::clamp(fraction01, 0.0f, 1.0f) : 0.0f;
    const float w = (size.x > 0.0f) ? size.x : std::max(80.0f, ImGui::GetContentRegionAvail().x);
    const float h = (size.y > 0.0f) ? size.y : std::max(10.0f, ImGui::GetFrameHeight() * 0.65f);

    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(w, h));
    const ImVec2 p1(p0.x + w, p0.y + h);
    ImDrawList* draw = ImGui::GetWindowDrawList();

    const float r = h * 0.5f;
    draw->AddRectFilled(p0, p1, IM_COL32(10, 14, 30, 220), r);
    draw->AddRect(p0, p1, IM_COL32(115, 215, 255, 95), r, 0, 1.0f);

    const float innerPad = 2.0f;
    const float innerW = std::max(0.0f, w - innerPad * 2.0f);
    const float fillW = innerW * f;
    if (fillW > 2.0f && h > innerPad * 2.0f + 1.0f) {
        const ImVec2 fp0(p0.x + innerPad, p0.y + innerPad);
        const ImVec2 fp1(p0.x + innerPad + fillW, p1.y - innerPad);
        const float innerR = (fp1.y - fp0.y) * 0.5f;
        draw->AddRectFilled(fp0, fp1, colLeft, innerR);
        if (fillW > innerR * 2.0f) {
            draw->AddRectFilledMultiColor(
                ImVec2(fp0.x + innerR * 0.5f, fp0.y),
                ImVec2(fp1.x - innerR * 0.5f, fp1.y),
                colLeft,
                colRight,
                colRight,
                colLeft);
        }
        draw->AddCircleFilled(
            ImVec2(std::max(fp0.x + innerR, fp1.x - innerR), (fp0.y + fp1.y) * 0.5f),
            innerR,
            IM_COL32(255, 255, 255, 190),
            12);
    }

    if (overlayText && overlayText[0] != '\0') {
        const char* textEnd = findRenderedTextEnd(overlayText);
        const float txtPx = std::min(ImGui::GetFontSize() * 0.85f, h * 0.78f);
        ImFont* font = ImGui::GetFont();
        const ImVec2 textSize = font->CalcTextSizeA(txtPx, 1024.0f, 0.0f, overlayText, textEnd);
        const ImVec2 textPos(p0.x + (w - textSize.x) * 0.5f, p0.y + (h - textSize.y) * 0.5f);
        draw->AddText(font,
                      txtPx,
                      ImVec2(textPos.x + 1.0f, textPos.y + 1.0f),
                      IM_COL32(4, 6, 14, 215),
                      overlayText,
                      textEnd);
        draw->AddText(font, txtPx, textPos, IM_COL32(245, 250, 255, 255), overlayText, textEnd);
    }
}

void UIManager::drawBackHeader(ScreenContext& ctx,
                               const char* title,
                               ScreenId backTarget) noexcept {
    const float margin = dp(ctx, 14.0f);
    const float btnH = touchMinHeight(ctx);
    const float headerH = btnH + dp(ctx, 8.0f);
    const float headerW = std::max(dp(ctx, 300.0f), ctx.viewportWidth - margin * 2.0f);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    if (beginNeonPanel("##BackHeaderBar",
                       ImVec2(margin, margin),
                       ImVec2(headerW, headerH),
                       ImVec2(0.0f, 0.0f),
                       ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar |
                           ImGuiWindowFlags_NoScrollWithMouse,
                       ctx,
                       true)) {
        const ImVec2 wPos = ImGui::GetWindowPos();
        ImDrawList* draw = ImGui::GetWindowDrawList();

        const float backW = dp(ctx, 114.0f);
        ImGui::SetCursorPos(ImVec2(0.0f, (headerH - btnH) * 0.5f));
        if (neonButton("BACK", ImVec2(backW, btnH), false, true, NeonIcon::BackChevron)) {
            ctx.requestScreen(backTarget);
        }

        // Crisp floating Orbitron title with glowing accent underline
        ImFont* disp = displayFont();
        const float titlePx = ImGui::GetFontSize() * 1.28f;
        const char* safeTitle = title ? title : "";
        const ImVec2 titleSz = disp->CalcTextSizeA(titlePx, 2048.0f, 0.0f, safeTitle);
        const float titleX = wPos.x + backW + dp(ctx, 18.0f);
        const float titleY = wPos.y + (headerH - titleSz.y) * 0.5f - dp(ctx, 2.0f);
        draw->AddText(disp, titlePx, ImVec2(titleX + 1.5f, titleY + 1.5f), IM_COL32(0, 0, 0, 175), safeTitle);
        draw->AddText(disp, titlePx, ImVec2(titleX, titleY), IM_COL32(246, 252, 255, 255), safeTitle);
        draw->AddRectFilledMultiColor(
            ImVec2(titleX, titleY + titleSz.y + dp(ctx, 3.0f)),
            ImVec2(titleX + std::min(titleSz.x + dp(ctx, 14.0f), dp(ctx, 240.0f)),
                   titleY + titleSz.y + dp(ctx, 5.5f)),
            IM_COL32(0, 240, 255, 235),
            IM_COL32(255, 36, 142, 0),
            IM_COL32(255, 36, 142, 0),
            IM_COL32(0, 240, 255, 235));

        if (ctx.profile != nullptr) {
            char credNum[32];
            formatCompactCredits(ctx.profile->credits, credNum, sizeof(credNum));
            char credBuf[48];
            std::snprintf(credBuf, sizeof(credBuf), "%s CR", credNum);

            char lvlBuf[32];
            std::snprintf(lvlBuf, sizeof(lvlBuf), "LV %u", ctx.profile->level);

            const float pillPx = ImGui::GetFontSize() * 0.90f;
            const float pillH = dp(ctx, 36.0f);
            const float pillY0 = wPos.y + (headerH - pillH) * 0.5f;
            const float pillY1 = pillY0 + pillH;

            const ImVec2 credSz = disp->CalcTextSizeA(pillPx, 1024.0f, 0.0f, credBuf);
            const float credW = credSz.x + dp(ctx, 38.0f);
            const float credX1 = wPos.x + headerW;
            const float credX0 = credX1 - credW;
            drawGlassCard(draw,
                          ImVec2(credX0, pillY0),
                          ImVec2(credX1, pillY1),
                          pillH * 0.5f,
                          IM_COL32(36, 28, 16, 205),
                          IM_COL32(18, 14, 14, 220),
                          IM_COL32(255, 210, 62, 165),
                          1.2f,
                          false);
            drawVectorIcon(draw,
                           NeonIcon::Sparkle,
                           ImVec2(credX0 + dp(ctx, 16.0f), (pillY0 + pillY1) * 0.5f),
                           dp(ctx, 6.5f),
                           IM_COL32(255, 214, 58, 255));
            draw->AddText(disp,
                          pillPx,
                          ImVec2(credX0 + dp(ctx, 27.0f), pillY0 + (pillH - credSz.y) * 0.5f),
                          IM_COL32(255, 224, 96, 255),
                          credBuf);

            const ImVec2 lvlSz = disp->CalcTextSizeA(pillPx, 1024.0f, 0.0f, lvlBuf);
            const float lvlW = lvlSz.x + dp(ctx, 26.0f);
            const float lvlX1 = credX0 - dp(ctx, 8.0f);
            const float lvlX0 = lvlX1 - lvlW;
            drawGlassCard(draw,
                          ImVec2(lvlX0, pillY0),
                          ImVec2(lvlX1, pillY1),
                          pillH * 0.5f,
                          IM_COL32(22, 30, 62, 205),
                          IM_COL32(12, 16, 36, 220),
                          IM_COL32(0, 240, 255, 140),
                          1.15f,
                          false);
            draw->AddText(disp,
                          pillPx,
                          ImVec2(lvlX0 + (lvlW - lvlSz.x) * 0.5f, pillY0 + (pillH - lvlSz.y) * 0.5f),
                          IM_COL32(0, 242, 255, 255),
                          lvlBuf);
        }
    }
    endNeonPanel();
    ImGui::PopStyleVar();
}

void UIManager::renderPhase1Overlay(const FrameTimingStats& stats,
                                    VehicleController& vehicle,
                                    InputManager& input,
                                    const char* vehicleName) noexcept {
    if (!initialized_) {
        return;
    }

    const float pad = 14.0f * std::clamp(densityScale_ * 0.5f, 0.8f, 1.6f);
    const float buttonH = 38.0f * std::clamp(densityScale_ * 0.6f, 0.9f, 1.6f);

    // Top-Left Telemetry & FPS Pill (non-interactive display)
    ImGui::SetNextWindowPos(ImVec2(pad, pad), ImGuiCond_Always);
    constexpr ImGuiWindowFlags kHudFlags = ImGuiWindowFlags_NoDecoration |
                                           ImGuiWindowFlags_AlwaysAutoResize |
                                           ImGuiWindowFlags_NoSavedSettings |
                                           ImGuiWindowFlags_NoFocusOnAppearing |
                                           ImGuiWindowFlags_NoNav |
                                           ImGuiWindowFlags_NoMove;

    if (ImGui::Begin("##Phase1Telemetry", nullptr, kHudFlags)) {
        const int32_t laneIdx = std::clamp(vehicle.targetLane(), 0, 2);
        char line1[64];
        char line2[64];
        std::snprintf(line1, sizeof(line1), "NEON VELOCITY  |  %.0f FPS (%.2f ms)",
                      stats.fps, stats.frameTimeMs);
        std::snprintf(line2, sizeof(line2), "%s  |  LANE: %s  |  %.1f u/s",
                      vehicleName ? vehicleName : "VECTOR-84",
                      kLaneNames[laneIdx],
                      vehicle.forwardSpeed());

        ImGui::TextColored(ImVec4(0.0f, 0.941f, 1.0f, 1.0f), "%s", line1);
        ImGui::TextColored(ImVec4(1.0f, 0.28f, 0.68f, 1.0f), "%s", line2);
    }
    ImGui::End();

    // Top-Right Touch Scheme Switcher (interactive buttons)
    ImGui::SetNextWindowPos(ImVec2(static_cast<float>(widthPx_) - pad, pad),
                            ImGuiCond_Always,
                            ImVec2(1.0f, 0.0f));
    if (ImGui::Begin("##Phase1Controls", nullptr, kHudFlags)) {
        const ControlScheme current = input.controlScheme();

        auto schemeButton = [&](const char* label, ControlScheme scheme) {
            const bool selected = (current == scheme);
            if (selected) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.0f, 0.498f, 0.90f));
            }
            if (ImGui::Button(label, ImVec2(0.0f, buttonH))) {
                input.setControlScheme(scheme);
            }
            if (selected) {
                ImGui::PopStyleColor();
            }
        };

        schemeButton("SWIPE", ControlScheme::Swipe);
        ImGui::SameLine();
        schemeButton("TAP", ControlScheme::SplitTap);
        ImGui::SameLine();
        schemeButton("DRAG", ControlScheme::DirectDrag);
        ImGui::SameLine();
        if (ImGui::Button("RESET", ImVec2(0.0f, buttonH))) {
            vehicle.reset(1);
        }

        recordCurrentWindowRect(0);
    }
    ImGui::End();

    // Subtle bottom lane-guide bar when Direct 3-Lane Drag mode is active
    if (input.controlScheme() == ControlScheme::DirectDrag) {
        const float barHeight = 52.0f * std::clamp(densityScale_ * 0.55f, 0.9f, 1.5f);
        const float barWidth = static_cast<float>(widthPx_) * 0.76f;
        ImGui::SetNextWindowPos(
            ImVec2(static_cast<float>(widthPx_) * 0.5f,
                   static_cast<float>(heightPx_) - pad),
            ImGuiCond_Always,
            ImVec2(0.5f, 1.0f));
        ImGui::SetNextWindowSize(ImVec2(barWidth, barHeight), ImGuiCond_Always);
        if (ImGui::Begin("##DirectDragGuide", nullptr, kHudFlags | ImGuiWindowFlags_NoInputs)) {
            const float third = barWidth / 3.0f;
            const int32_t lane = vehicle.targetLane();
            ImDrawList* draw = ImGui::GetWindowDrawList();
            const ImVec2 winPos = ImGui::GetWindowPos();
            for (int i = 0; i < 3; ++i) {
                const float xA = winPos.x + static_cast<float>(i) * third + 6.0f;
                const float xB = winPos.x + static_cast<float>(i + 1) * third - 6.0f;
                const ImU32 fill = (i == lane) ? IM_COL32(255, 0, 127, 130) : IM_COL32(0, 240, 255, 35);
                const ImU32 border = (i == lane) ? IM_COL32(255, 0, 127, 240) : IM_COL32(0, 240, 255, 140);
                draw->AddRectFilled(ImVec2(xA, winPos.y + 6.0f), ImVec2(xB, winPos.y + barHeight - 6.0f), fill, 6.0f);
                draw->AddRect(ImVec2(xA, winPos.y + 6.0f), ImVec2(xB, winPos.y + barHeight - 6.0f), border, 6.0f, 0, 1.5f);
            }
        }
        ImGui::End();
    }
}

void UIManager::renderPhase2AudioOverlay(const AudioOverlayState& audioState,
                                         AudioOverlayActions& outActions) noexcept {
    outActions = AudioOverlayActions{};
    if (!initialized_) {
        return;
    }

    const float pad = 14.0f * std::clamp(densityScale_ * 0.5f, 0.8f, 1.6f);
    const float buttonH = 34.0f * std::clamp(densityScale_ * 0.55f, 0.85f, 1.45f);
    constexpr ImGuiWindowFlags kHudFlags = ImGuiWindowFlags_NoDecoration |
                                           ImGuiWindowFlags_AlwaysAutoResize |
                                           ImGuiWindowFlags_NoSavedSettings |
                                           ImGuiWindowFlags_NoFocusOnAppearing |
                                           ImGuiWindowFlags_NoNav |
                                           ImGuiWindowFlags_NoMove;

    ImGui::SetNextWindowPos(ImVec2(pad, pad * 6.0f), ImGuiCond_Always);
    if (ImGui::Begin("##Phase2AudioDeck", nullptr, kHudFlags)) {
        const int curSec = static_cast<int>(audioState.playbackTimeSec);
        const int totSec = static_cast<int>(audioState.durationSec);
        char line[128];
        if (audioState.isLoading) {
            std::snprintf(line, sizeof(line), "SYNTH ENGINE  |  Generating %s...",
                          audioState.trackTitle ? audioState.trackTitle : "Track");
        } else {
            std::snprintf(line, sizeof(line), "%s (%s)  |  %.1f BPM  |  %d:%02d / %d:%02d",
                          audioState.trackTitle ? audioState.trackTitle : "Track",
                          audioState.musicalKey ? audioState.musicalKey : "",
                          audioState.detectedBpm,
                          curSec / 60, curSec % 60,
                          totSec / 60, totSec % 60);
        }
        ImGui::TextColored(ImVec4(0.0f, 0.941f, 1.0f, 1.0f), "%s", line);

        char mapInfo[96];
        std::snprintf(mapInfo, sizeof(mapInfo), "BeatMap: %zu orbs  |  %zu barriers",
                      audioState.beatCount, audioState.obstacleCount);
        ImGui::TextColored(ImVec4(0.75f, 0.82f, 0.95f, 0.90f), "%s", mapInfo);

        if (ImGui::Button("<<", ImVec2(0.0f, buttonH))) {
            outActions.trackStepDelta = -1;
        }
        ImGui::SameLine();
        if (ImGui::Button(audioState.isPlaying ? "PAUSE" : "PLAY", ImVec2(0.0f, buttonH))) {
            outActions.togglePlayPause = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(">>", ImVec2(0.0f, buttonH))) {
            outActions.trackStepDelta = +1;
        }
        ImGui::SameLine();
        if (ImGui::Button("+15s", ImVec2(0.0f, buttonH))) {
            outActions.seekRequested = true;
            outActions.seekTargetSec = audioState.playbackTimeSec + 15.0;
        }
        ImGui::SameLine();
        if (ImGui::Button("ORB", ImVec2(0.0f, buttonH))) {
            outActions.triggerOrbSfx = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("CRASH", ImVec2(0.0f, buttonH))) {
            outActions.triggerCrashSfx = true;
        }

        // 32-band KissFFT equalizer strip rendered cleanly via DrawList
        if (audioState.spectrum != nullptr) {
            const float eqW = 240.0f * std::clamp(densityScale_ * 0.55f, 0.9f, 1.5f);
            const float eqH = 34.0f * std::clamp(densityScale_ * 0.55f, 0.9f, 1.5f);
            const ImVec2 p0 = ImGui::GetCursorScreenPos();
            ImGui::Dummy(ImVec2(eqW, eqH));
            ImDrawList* draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(p0, ImVec2(p0.x + eqW, p0.y + eqH), IM_COL32(8, 10, 24, 180), 4.0f);
            const float barSlot = eqW / static_cast<float>(FFTConstants::kNumBands);
            for (std::size_t b = 0; b < FFTConstants::kNumBands; ++b) {
                const float level = std::clamp(audioState.spectrum->bands[b], 0.02f, 1.0f);
                const float bx0 = p0.x + static_cast<float>(b) * barSlot + 1.0f;
                const float bx1 = bx0 + std::max(2.0f, barSlot - 2.0f);
                const float by1 = p0.y + eqH - 2.0f;
                const float by0 = by1 - level * (eqH - 4.0f);
                const ImU32 col = (b < 8u)
                                      ? IM_COL32(255, 0, 127, 235)
                                      : IM_COL32(0, 240, 255, 225);
                draw->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx1, by1), col, 1.5f);
            }
        }

        recordCurrentWindowRect(1);
    }
    ImGui::End();
}

void UIManager::renderPhase3RaceHud(const RaceHudState& hudState,
                                    RaceHudActions& outActions) noexcept {
    outActions = RaceHudActions{};
    if (!initialized_ || !hudState.score) {
        return;
    }

    const RaceScoreState& s = *hudState.score;
    const RaceModeConfig modeCfg = getRaceModeConfig(hudState.mode);
    const float pad = 14.0f * std::clamp(densityScale_ * 0.5f, 0.8f, 1.6f);
    const float buttonH = 34.0f * std::clamp(densityScale_ * 0.55f, 0.85f, 1.45f);

    constexpr ImGuiWindowFlags kHudFlags = ImGuiWindowFlags_NoDecoration |
                                           ImGuiWindowFlags_AlwaysAutoResize |
                                           ImGuiWindowFlags_NoSavedSettings |
                                           ImGuiWindowFlags_NoFocusOnAppearing |
                                           ImGuiWindowFlags_NoNav |
                                           ImGuiWindowFlags_NoMove;

    ImGui::SetNextWindowPos(ImVec2(static_cast<float>(widthPx_) * 0.5f, pad),
                            ImGuiCond_Always,
                            ImVec2(0.5f, 0.0f));
    if (ImGui::Begin("##Phase3TopCenter", nullptr, kHudFlags)) {
        const float barW = std::min(340.0f * std::clamp(densityScale_ * 0.55f, 0.9f, 1.45f),
                                    static_cast<float>(widthPx_) * 0.34f);

        const float progress = (s.trackDurationSec > 0.0)
                                   ? std::clamp(static_cast<float>(s.elapsedSec / s.trackDurationSec), 0.0f, 1.0f)
                                   : 0.0f;

        char scoreLine[96];
        if (s.isOverdrive) {
            std::snprintf(scoreLine, sizeof(scoreLine), "SCORE %llu  |  %ux OVERDRIVE (%u STREAK)",
                          static_cast<unsigned long long>(s.score),
                          s.multiplier,
                          s.combo);
            ImGui::TextColored(ImVec4(1.0f, 0.88f, 0.22f, 1.0f), "%s", scoreLine);
        } else {
            std::snprintf(scoreLine, sizeof(scoreLine), "SCORE %llu  |  x%u  |  %u STREAK",
                          static_cast<unsigned long long>(s.score),
                          s.multiplier,
                          s.combo);
            ImGui::TextColored(ImVec4(0.0f, 0.941f, 1.0f, 1.0f), "%s", scoreLine);
        }

        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.0f, 0.941f, 1.0f, 0.92f));
        ImGui::ProgressBar(progress, ImVec2(barW, 7.0f * std::clamp(densityScale_ * 0.5f, 0.9f, 1.4f)), "");
        ImGui::PopStyleColor();

        if (modeCfg.id == RaceModeId::Standard) {
            char shieldTxt[48];
            std::snprintf(shieldTxt, sizeof(shieldTxt), "SHIELD %.0f%%", s.shieldEnergy * 100.0f);
            const ImVec4 shieldCol = (s.shieldEnergy > 0.3f)
                                         ? ImVec4(0.15f, 0.95f, 0.58f, 0.95f)
                                         : ImVec4(1.0f, 0.22f, 0.16f, 0.95f);
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, shieldCol);
            ImGui::ProgressBar(s.shieldEnergy,
                               ImVec2(barW, 13.0f * std::clamp(densityScale_ * 0.5f, 0.9f, 1.4f)),
                               shieldTxt);
            ImGui::PopStyleColor();
        } else if (modeCfg.id == RaceModeId::Hardcore) {
            char hcTxt[64];
            float fill = s.shieldEnergy;
            if (s.shieldEnergy >= 0.5f) {
                std::snprintf(hcTxt, sizeof(hcTxt), "1-HIT SHIELD READY");
            } else {
                fill = (s.hardcoreRechargeTarget > 0)
                           ? static_cast<float>(s.hardcoreCleanBeats) /
                                 static_cast<float>(s.hardcoreRechargeTarget)
                           : 0.0f;
                std::snprintf(hcTxt, sizeof(hcTxt), "SHIELD BROKEN  %u / %u BEATS",
                              s.hardcoreCleanBeats, s.hardcoreRechargeTarget);
            }
            const ImVec4 hcCol = (s.shieldEnergy >= 0.5f)
                                     ? ImVec4(1.0f, 0.62f, 0.10f, 0.95f)
                                     : ImVec4(1.0f, 0.16f, 0.18f, 0.95f);
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, hcCol);
            ImGui::ProgressBar(std::clamp(fill, 0.0f, 1.0f),
                               ImVec2(barW, 13.0f * std::clamp(densityScale_ * 0.5f, 0.9f, 1.4f)),
                               hcTxt);
            ImGui::PopStyleColor();
        } else if (modeCfg.id == RaceModeId::Zen) {
            ImGui::TextColored(ImVec4(0.45f, 0.95f, 0.85f, 0.95f), "ZEN MODE  |  NO FAIL CRUISE");
        } else {
            ImGui::TextColored(ImVec4(0.95f, 0.75f, 1.0f, 0.95f), "CINEMATIC AUTO-PILOT");
        }

        auto modeButton = [&](const char* label, RaceModeId m) {
            const bool selected = (hudState.mode == m);
            if (selected) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 0.0f, 0.498f, 0.92f));
            }
            if (ImGui::Button(label, ImVec2(0.0f, buttonH))) {
                if (!selected) {
                    outActions.modeChangeRequested = true;
                    outActions.requestedMode = m;
                }
            }
            if (selected) {
                ImGui::PopStyleColor();
            }
        };

        modeButton("STD", RaceModeId::Standard);
        ImGui::SameLine();
        modeButton("ZEN", RaceModeId::Zen);
        ImGui::SameLine();
        modeButton("HC", RaceModeId::Hardcore);
        ImGui::SameLine();
        modeButton("CIN", RaceModeId::Cinematic);
        ImGui::SameLine();
        if (ImGui::Button("RESTART", ImVec2(0.0f, buttonH))) {
            outActions.restartRequested = true;
        }

        recordCurrentWindowRect(2);
    }
    ImGui::End();

    if (s.judgmentTimerSec > 0.0f && s.latestJudgment != HitJudgment::None &&
        !s.isFailed && !s.isFinished && !modeCfg.isMinimalHud) {
        ImGui::SetNextWindowPos(
            ImVec2(static_cast<float>(widthPx_) * 0.5f, static_cast<float>(heightPx_) * 0.72f),
            ImGuiCond_Always,
            ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowBgAlpha(0.0f);
        if (ImGui::Begin("##HitCallout", nullptr,
                         kHudFlags | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoBackground)) {
            const char* label = "PERFECT";
            ImVec4 col(0.0f, 1.0f, 0.92f, 1.0f);
            if (s.latestJudgment == HitJudgment::Good) {
                label = "GOOD";
                col = ImVec4(1.0f, 0.85f, 0.22f, 1.0f);
            } else if (s.latestJudgment == HitJudgment::Miss) {
                label = "MISS";
                col = ImVec4(1.0f, 0.25f, 0.35f, 1.0f);
            }
            if (s.isOverdrive && s.latestJudgment == HitJudgment::Perfect) {
                label = "OVERDRIVE PERFECT!";
                col = ImVec4(1.0f, 0.90f, 0.25f, 1.0f);
            }
            col.w = std::clamp(s.judgmentTimerSec * 2.2f, 0.0f, 1.0f);
            ImGui::TextColored(col, "%s", label);
        }
        ImGui::End();
    }

    if (s.isFailed || s.isFinished) {
        ImGui::SetNextWindowPos(
            ImVec2(static_cast<float>(widthPx_) * 0.5f, static_cast<float>(heightPx_) * 0.50f),
            ImGuiCond_Always,
            ImVec2(0.5f, 0.5f));
        if (ImGui::Begin("##RaceEndBanner", nullptr, kHudFlags)) {
            if (s.isFailed) {
                ImGui::TextColored(ImVec4(1.0f, 0.22f, 0.25f, 1.0f),
                                   "SHIELD DEPLETED  —  DNF (%s)", modeCfg.name);
            } else {
                ImGui::TextColored(ImVec4(0.0f, 0.98f, 0.72f, 1.0f),
                                   "RACE COMPLETE  —  %s (%s)",
                                   hudState.trackTitle ? hudState.trackTitle : "Track",
                                   modeCfg.name);
            }

            const float accPct = (s.totalOrbsSeen > 0)
                                     ? (100.0f * (static_cast<float>(s.perfectCount) +
                                                  0.6f * static_cast<float>(s.goodCount)) /
                                        static_cast<float>(s.totalOrbsSeen))
                                     : 0.0f;
            char statsBuf[128];
            std::snprintf(statsBuf, sizeof(statsBuf),
                          "Score: %llu  |  Acc: %.1f%%  |  Max Combo: %u  |  P:%u G:%u M:%u",
                          static_cast<unsigned long long>(s.score),
                          accPct,
                          s.maxCombo,
                          s.perfectCount,
                          s.goodCount,
                          s.missCount);
            ImGui::Text("%s", statsBuf);

            if (ImGui::Button("PLAY AGAIN", ImVec2(0.0f, buttonH * 1.15f))) {
                outActions.restartRequested = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("NEXT TRACK", ImVec2(0.0f, buttonH * 1.15f))) {
                outActions.nextTrackRequested = true;
            }

            recordCurrentWindowRect(3);
        }
        ImGui::End();
    }
}

void UIManager::renderPhase4RosterOverlay(const RosterOverlayState& rosterState,
                                          RosterOverlayActions& outActions) noexcept {
    outActions = RosterOverlayActions{};
    if (!initialized_) {
        return;
    }

    const float pad = 14.0f * std::clamp(densityScale_ * 0.5f, 0.8f, 1.6f);
    const float buttonH = 32.0f * std::clamp(densityScale_ * 0.55f, 0.85f, 1.40f);
    constexpr ImGuiWindowFlags kHudFlags = ImGuiWindowFlags_NoDecoration |
                                           ImGuiWindowFlags_AlwaysAutoResize |
                                           ImGuiWindowFlags_NoSavedSettings |
                                           ImGuiWindowFlags_NoFocusOnAppearing |
                                           ImGuiWindowFlags_NoNav |
                                           ImGuiWindowFlags_NoMove;

    ImGui::SetNextWindowPos(ImVec2(static_cast<float>(widthPx_) - pad, pad * 6.0f),
                            ImGuiCond_Always,
                            ImVec2(1.0f, 0.0f));
    if (ImGui::Begin("##Phase4RosterBar", nullptr, kHudFlags)) {
        const VehicleSpec& vSpec = Catalog::vehicle(rosterState.vehicleId);
        const MapSpec& mSpec = Catalog::map(rosterState.mapId);
        const PaletteSpec& pSpec = Catalog::palette(rosterState.paletteId);

        if (ImGui::Button("<##VehPrev", ImVec2(0.0f, buttonH))) {
            outActions.vehicleDelta = -1;
        }
        ImGui::SameLine();
        if (ImGui::Button(">##VehNext", ImVec2(0.0f, buttonH))) {
            outActions.vehicleDelta = +1;
        }
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.0f, 0.941f, 1.0f, 1.0f), "CAR: %s", vSpec.displayName);

        if (ImGui::Button("<##MapPrev", ImVec2(0.0f, buttonH))) {
            outActions.mapDelta = -1;
        }
        ImGui::SameLine();
        if (ImGui::Button(">##MapNext", ImVec2(0.0f, buttonH))) {
            outActions.mapDelta = +1;
        }
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.36f, 0.76f, 1.0f), "MAP: %s", mSpec.displayName);

        if (ImGui::Button("<##PalPrev", ImVec2(0.0f, buttonH))) {
            outActions.paletteDelta = -1;
        }
        ImGui::SameLine();
        if (ImGui::Button(">##PalNext", ImVec2(0.0f, buttonH))) {
            outActions.paletteDelta = +1;
        }
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.95f, 0.86f, 0.35f, 1.0f), "PAL: %s", pSpec.displayName);

        recordCurrentWindowRect(4);
    }
    ImGui::End();
}

void UIManager::endFrame() noexcept {
    if (!initialized_) {
        return;
    }
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

}  // namespace neon
