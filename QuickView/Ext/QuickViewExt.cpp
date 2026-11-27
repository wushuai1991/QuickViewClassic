#include "pch.h"
#include "QuickViewExt.h"

#include "ExtBars.h"
#include "ExtConfig.h"

#include "AppContext.h"
#include "GalleryOverlay.h"
#include "HelpOverlay.h"
#include "ImageTypes.h"   // PaintLayer values
#include "SettingsOverlay.h"

#include <cmath>

extern GalleryOverlay g_gallery;
extern SettingsOverlay g_settingsOverlay;
extern HelpOverlay g_helpOverlay;

namespace QuickView::Ext {
namespace {

// Own timer id, disjoint from the ones the core uses (997, 3003, ...).
constexpr UINT_PTR kAnimTimerId = 0xE701;
constexpr UINT kAnimTimerIntervalMs = 16;

struct ExtState {
    ExtConfig config;
    TopBar topBar;
    StatusBar statusBar;

    HWND hwnd = nullptr;
    unsigned width = 0;
    unsigned height = 0;
    float scale = 1.0f;

    bool initialized = false;
    bool timerActive = false;
    bool suppressed = false;
};

ExtState g_ext;

bool WantsSuppression() {
    const AppContext &app = AppContext::GetInstance();
    if (app.IsFullScreen) return true;
    if (app.Dialog.IsVisible) return true;
    if (g_settingsOverlay.IsVisible()) return true;
    if (g_helpOverlay.IsVisible()) return true;
    if (g_gallery.IsVisible()) return true;
    return false;
}

void SyncScaleFromApp() {
    const float scale = (g_uiScale > 0.5f) ? g_uiScale : 1.0f;
    if (fabsf(scale - g_ext.scale) < 0.01f) return;
    g_ext.scale = scale;
    g_ext.topBar.SetScale(scale);
    g_ext.statusBar.SetScale(scale);
}

void Relayout() {
    g_ext.topBar.Layout(static_cast<float>(g_ext.width),
                        static_cast<float>(g_ext.height));
    g_ext.statusBar.Layout(static_cast<float>(g_ext.width),
                           static_cast<float>(g_ext.height));
}

void SyncTimer(uint64_t nowMs) {
    const bool needed = g_ext.topBar.NeedsTimer(nowMs) ||
                        g_ext.statusBar.NeedsTimer(nowMs);
    if (needed && !g_ext.timerActive && g_ext.hwnd != nullptr) {
        if (::SetTimer(g_ext.hwnd, kAnimTimerId, kAnimTimerIntervalMs, nullptr) != 0) {
            g_ext.timerActive = true;
        }
    } else if (!needed && g_ext.timerActive) {
        ::KillTimer(g_ext.hwnd, kAnimTimerId);
        g_ext.timerActive = false;
    }
}

void ApplyConfig() {
    g_ext.topBar.SetConfig(g_ext.config);
    g_ext.statusBar.SetConfig(g_ext.config);
    Relayout();
    g_ext.topBar.Reassert();
    g_ext.statusBar.Reassert();
}

} // namespace

ExtConfig &Config() { return g_ext.config; }

bool PersistAndApply() {
    const bool ok = g_ext.config.SyncListsFromCsv();
    g_ext.config.Save();
    ApplyConfig();
    if (g_ext.initialized) {
        RequestRepaint(PaintLayer::Static);
    }
    return ok;
}

void Initialize(HWND hwnd) {
    if (g_ext.initialized) return;

    g_ext.hwnd = hwnd;
    g_ext.config.Load();
    g_ext.scale = (g_uiScale > 0.5f) ? g_uiScale : 1.0f;

    g_ext.topBar.SetScale(g_ext.scale);
    g_ext.statusBar.SetScale(g_ext.scale);

    RECT rc = {};
    if (hwnd != nullptr && ::GetClientRect(hwnd, &rc)) {
        g_ext.width = static_cast<unsigned>(rc.right - rc.left);
        g_ext.height = static_cast<unsigned>(rc.bottom - rc.top);
    }

    ApplyConfig();
    g_ext.initialized = true;
}

void Shutdown() {
    if (g_ext.timerActive && g_ext.hwnd != nullptr) {
        ::KillTimer(g_ext.hwnd, kAnimTimerId);
    }
    g_ext.timerActive = false;
    g_ext.initialized = false;
    g_ext.hwnd = nullptr;
}

void ReloadConfig() {
    g_ext.config.Load();
    ApplyConfig();
    RequestRepaint(PaintLayer::Static);
}

void OnResize(unsigned width, unsigned height) {
    if (!g_ext.initialized) return;
    g_ext.width = width;
    g_ext.height = height;
    SyncScaleFromApp();
    Relayout();
}

void Render(ID2D1DeviceContext *dc, HWND hwnd,
            ID2D1CommandList *bgCommandList,
            const D2D1_MATRIX_3X2_F &bgTransform) {
    (void)hwnd;
    if (!g_ext.initialized || dc == nullptr) return;

    SyncScaleFromApp();

    const bool suppressed = WantsSuppression();
    if (suppressed) {
        if (!g_ext.suppressed) {
            g_ext.topBar.ForceHide();
            g_ext.statusBar.ForceHide();
            g_ext.suppressed = true;
        }
        return;
    }
    if (g_ext.suppressed) {
        g_ext.suppressed = false;
        g_ext.topBar.Reassert();
        g_ext.statusBar.Reassert();
    }

    BarFrameInput input;
    input.bgCommandList = bgCommandList;
    input.bgTransform = bgTransform;

    g_ext.topBar.Render(dc, hwnd, input);
    g_ext.statusBar.Render(dc, hwnd);
}

bool OnMouseMove(float x, float y) {
    if (!g_ext.initialized) return false;

    const uint64_t now = ::GetTickCount64();
    bool changed = false;
    changed |= g_ext.topBar.OnMouseMove(x, y, now);
    changed |= g_ext.statusBar.OnMouseMove(x, y, now);

    if (changed) {
        SyncTimer(now);
    }
    return changed;
}

bool OnLButtonDown(float x, float y, HWND hwnd) {
    if (!g_ext.initialized) return false;
    if (WantsSuppression()) return false;
    return g_ext.topBar.OnLButtonDown(x, y, hwnd);
}

bool OnTimer(UINT_PTR timerId) {
    if (timerId != kAnimTimerId) return false;
    if (!g_ext.initialized) {
        if (g_ext.hwnd != nullptr) ::KillTimer(g_ext.hwnd, kAnimTimerId);
        g_ext.timerActive = false;
        return false;
    }

    const uint64_t now = ::GetTickCount64();
    bool changed = false;
    changed |= g_ext.topBar.Tick(now);
    changed |= g_ext.statusBar.Tick(now);

    if (changed) {
        RequestRepaint(PaintLayer::Static);
    }

    SyncTimer(now);
    return true;
}

bool HitTest(float x, float y) {
    if (!g_ext.initialized) return false;
    if (g_ext.suppressed) return false;
    return g_ext.topBar.HitTest(x, y) || g_ext.statusBar.HitTest(x, y);
}

} // namespace QuickView::Ext
