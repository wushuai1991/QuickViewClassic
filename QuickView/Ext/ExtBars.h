#pragma once
// ============================================================================
// QuickView/Ext/ExtBars.h
//
// Overlay top bar and bottom status bar. Both are drawn on the existing static
// UI layer, so they never change the image viewport or the window client rect.
//
// Reveal behaviour per bar:
//   AlwaysVisible = true   -> pinned, only fading in once at startup
//   AlwaysVisible = false  -> revealed by hovering the screen edge band,
//                             hidden again after RevealGraceMs
// ============================================================================

#include "pch.h"

#include "ExtConfig.h"
#include "GeekGlass.h"
#include "GeekIconLibrary.h"

namespace QuickView::Ext {

struct BarButton {
    BarAction action = BarAction::None;
    GeekIcons::IconGlyph icon = nullptr;
    D2D1_RECT_F rect{};
    bool hovered = false;
    bool toggled = false;
};

// Per-frame inputs supplied by the core hook (background capture for glass).
struct BarFrameInput {
    ID2D1CommandList* bgCommandList = nullptr;
    D2D1_MATRIX_3X2_F bgTransform = D2D1::Matrix3x2F::Identity();
};

class TopBar {
public:
    void SetConfig(const ExtConfig& cfg);
    void SetScale(float scale);
    void Layout(float winW, float winH);

    void Render(ID2D1DeviceContext* dc, HWND hwnd, const BarFrameInput& input);

    // Returns true when hover/opacity state changed (caller should repaint).
    bool OnMouseMove(float x, float y, uint64_t nowMs);
    // Returns true when the click was consumed by a bar button.
    bool OnLButtonDown(float x, float y, HWND hwnd);

    // Advances the reveal animation. Returns true when opacity changed.
    bool Tick(uint64_t nowMs);
    bool NeedsTimer(uint64_t nowMs) const;
    bool IsVisible() const { return m_opacity > 0.004f; }
    bool HitTest(float x, float y) const;
    void ForceHide();
    // Re-applies the configured reveal rule (used when a modal overlay closes).
    void Reassert();

private:
    void RebuildButtons();
    void ResolveTarget(uint64_t nowMs);

    ExtConfig m_cfg{};
    std::vector<BarButton> m_buttons;

    float m_scale = 1.0f;
    float m_winW = 0.0f;
    float m_winH = 0.0f;

    float m_opacity = 0.0f;
    float m_target = 0.0f;
    bool m_hoverZone = false;
    uint64_t m_hideDeadline = 0;

    D2D1_RECT_F m_barRect{};
    D2D1_RECT_F m_hoverRect{};
    float m_radius = 0.0f;

    QuickView::UI::GeekGlass::GeekGlassEngine m_glass;
};

class StatusBar {
public:
    void SetConfig(const ExtConfig& cfg);
    void SetScale(float scale);
    void Layout(float winW, float winH);

    void Render(ID2D1DeviceContext* dc, HWND hwnd);

    bool OnMouseMove(float x, float y, uint64_t nowMs);
    bool Tick(uint64_t nowMs);
    bool NeedsTimer(uint64_t nowMs) const;
    bool IsVisible() const { return m_opacity > 0.004f; }
    bool HitTest(float x, float y) const;
    void ForceHide();
    void Reassert();

private:
    void EnsureText(float scale);
    void ResolveTarget(uint64_t nowMs);
    std::wstring BuildText() const;

    ExtConfig m_cfg{};
    float m_scale = 1.0f;
    float m_winW = 0.0f;
    float m_winH = 0.0f;

    float m_opacity = 0.0f;
    float m_target = 0.0f;
    bool m_hoverZone = false;
    uint64_t m_hideDeadline = 0;

    D2D1_RECT_F m_rect{};
    D2D1_RECT_F m_hoverRect{};

    ComPtr<IDWriteFactory> m_dw;
    ComPtr<IDWriteTextFormat> m_fmt;
    float m_fmtScale = -1.0f;
};

} // namespace QuickView::Ext
