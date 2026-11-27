#include "pch.h"
#include "ExtBars.h"

#include <algorithm>
#include <cmath>

#include "EditState.h"
#include "FileNavigator.h"
#include "GeekIconRenderer.h"
#include "ImageLoader.h"
#include "StringUtils.h"
#include "ThemePalette.h"

// --- Core globals (same access pattern the Toolbar uses) -------------------
extern AppConfig g_config;
extern RuntimeConfig g_runtime;
extern CImageLoader::ImageMetadata &g_currentMetadata;
extern std::wstring &g_imagePath;
extern FileNavigator &g_navigator;
extern int GetCurrentZoomPercent();
extern bool HandleHotkeyAction(HWND hwnd, HotkeyAction action);

namespace QuickView::Ext {
namespace {

namespace Icons = GeekIcons;

constexpr float kIconScale = 0.52f;
constexpr float kHoverRadius = 6.0f;

inline bool PtIn(float x, float y, const D2D1_RECT_F &r) {
  return r.right > r.left && r.bottom > r.top && x >= r.left && x <= r.right &&
         y >= r.top && y <= r.bottom;
}

// Frame-rate independent-ish easing: 0.28 per 16 ms tick.
inline float Approach(float current, float target) {
  const float delta = target - current;
  if (fabsf(delta) < 0.02f) {
    return target;
  }
  return current + delta * 0.28f;
}

Icons::IconGlyph IconForAction(BarAction action) {
  switch (action) {
  case BarAction::OpenFile:
    return Icons::Open;
  case BarAction::NavPrev:
    return Icons::ChevronLeft;
  case BarAction::NavNext:
    return Icons::Chevron;
  case BarAction::ZoomOut:
    return Icons::ZoomOut;
  case BarAction::ZoomIn:
    return Icons::ZoomIn;
  case BarAction::Zoom100:
    return Icons::Image;
  case BarAction::ZoomFit:
    return Icons::Restore;
  case BarAction::ZoomFitWindow:
    return Icons::Layout;
  case BarAction::RotateCCW:
  case BarAction::RotateCW:
    return Icons::Transform;
  case BarAction::FlipH:
    return Icons::Flip;
  case BarAction::Gallery:
    return Icons::Gallery;
  case BarAction::InfoPanel:
    return Icons::Info;
  case BarAction::ExifPanel:
    return Icons::List;
  case BarAction::Fullscreen:
    return Icons::Maximize;
  case BarAction::Compare:
    return Icons::CompareToggle;
  case BarAction::Slideshow:
    return Icons::Play;
  case BarAction::Settings:
    return Icons::Settings;
  case BarAction::Help:
    return Icons::Keyboard;
  case BarAction::AlwaysOnTop:
    return Icons::Pin;
  default:
    return nullptr;
  }
}

HotkeyAction HotkeyForAction(BarAction action) {
  switch (action) {
  case BarAction::OpenFile:
    return HotkeyAction::OpenFile;
  case BarAction::NavPrev:
    return HotkeyAction::NavPrev;
  case BarAction::NavNext:
    return HotkeyAction::NavNext;
  case BarAction::ZoomOut:
    return HotkeyAction::ZoomOut;
  case BarAction::ZoomIn:
    return HotkeyAction::ZoomIn;
  case BarAction::Zoom100:
    return HotkeyAction::Zoom100;
  case BarAction::ZoomFit:
    return HotkeyAction::ZoomFit;
  case BarAction::ZoomFitWindow:
    return HotkeyAction::ZoomFitWindow;
  case BarAction::RotateCCW:
    return HotkeyAction::RotateCCW;
  case BarAction::RotateCW:
    return HotkeyAction::RotateCW;
  case BarAction::FlipH:
    return HotkeyAction::FlipH;
  case BarAction::Gallery:
    return HotkeyAction::ToggleGallery;
  case BarAction::InfoPanel:
    return HotkeyAction::ToggleInfoPanel;
  case BarAction::ExifPanel:
    return HotkeyAction::ToggleExifPanel;
  case BarAction::Fullscreen:
    return HotkeyAction::ToggleFullscreen;
  case BarAction::Compare:
    return HotkeyAction::ToggleCompare;
  case BarAction::Slideshow:
    return HotkeyAction::ToggleSlideshow;
  case BarAction::Settings:
    return HotkeyAction::ToggleSettings;
  case BarAction::Help:
    return HotkeyAction::Help;
  case BarAction::AlwaysOnTop:
    return HotkeyAction::AlwaysOnTop;
  default:
    return HotkeyAction::None;
  }
}

// Only state that is cheaply readable from here participates in "toggled".
bool IsActionToggled(BarAction action) {
  switch (action) {
  case BarAction::InfoPanel:
    return g_runtime.ShowInfoPanel;
  case BarAction::AlwaysOnTop:
    return g_config.AlwaysOnTop;
  default:
    return false;
  }
}

std::wstring FmtUnsigned(uint64_t value) {
  wchar_t buf[32] = {};
  swprintf_s(buf, L"%llu", static_cast<unsigned long long>(value));
  return std::wstring(buf);
}

std::wstring FmtBytes(uint64_t bytes) {
  wchar_t buf[64] = {};
  constexpr double kKb = 1024.0;
  constexpr double kMb = 1024.0 * 1024.0;
  constexpr double kGb = 1024.0 * 1024.0 * 1024.0;
  const double value = static_cast<double>(bytes);
  if (value >= kGb) {
    swprintf_s(buf, L"%.2f GB", value / kGb);
  } else if (value >= kMb) {
    swprintf_s(buf, L"%.1f MB", value / kMb);
  } else if (value >= kKb) {
    swprintf_s(buf, L"%.0f KB", value / kKb);
  } else {
    swprintf_s(buf, L"%llu B", static_cast<unsigned long long>(bytes));
  }
  return std::wstring(buf);
}

std::wstring BuildFieldText(StatusField field) {
  const CImageLoader::ImageMetadata &meta = g_currentMetadata;
  switch (field) {
  case StatusField::Index: {
    const int index = g_navigator.Index();
    const size_t count = g_navigator.Count();
    if (index < 0 || count == 0) return {};
    wchar_t buf[64] = {};
    swprintf_s(buf, L"%d / %llu", index + 1,
               static_cast<unsigned long long>(count));
    return std::wstring(buf);
  }
  case StatusField::Name:
    return std::wstring(QuickView::FileNameView(g_imagePath));
  case StatusField::Dimensions: {
    if (meta.Width == 0 || meta.Height == 0) return {};
    wchar_t buf[64] = {};
    swprintf_s(buf, L"%u x %u", meta.Width, meta.Height);
    std::wstring text(buf);
    if (meta.HasSr && meta.SrScale > 1.0f) {
      text += L" (SR)";
    }
    return text;
  }
  case StatusField::Format: {
    if (meta.Format.empty()) return {};
    if (meta.FormatDetails.empty()) return meta.Format;
    return meta.Format + L" (" + meta.FormatDetails + L")";
  }
  case StatusField::ColorSpace:
    return meta.ColorSpace;
  case StatusField::FileSize:
    return meta.FileSize > 0 ? FmtBytes(meta.FileSize) : std::wstring();
  case StatusField::Zoom: {
    const int percent = GetCurrentZoomPercent();
    if (percent <= 0) return {};
    return FmtUnsigned(static_cast<uint64_t>(percent)) + L"%";
  }
  case StatusField::Page: {
    if (meta.PageCount <= 1) return {};
    wchar_t buf[64] = {};
    swprintf_s(buf, L"p%u/%u", meta.CurrentPage + 1, meta.PageCount);
    return std::wstring(buf);
  }
  case StatusField::Decoder:
    return meta.LoaderName;
  case StatusField::Date:
    return meta.Date;
  default:
    return {};
  }
}

} // namespace

// ===========================================================================
// TopBar
// ===========================================================================

void TopBar::SetConfig(const ExtConfig &cfg) {
  m_cfg = cfg;
  RebuildButtons();
}

void TopBar::RebuildButtons() {
  m_buttons.clear();
  m_buttons.reserve(m_cfg.TopBarButtons.size());
  for (BarAction action : m_cfg.TopBarButtons) {
    BarButton button;
    button.action = action;
    button.icon = IconForAction(action);
    m_buttons.push_back(button);
  }
}

void TopBar::SetScale(float scale) {
  const float clamped = (scale > 0.5f && scale < 4.0f) ? scale : 1.0f;
  if (fabsf(clamped - m_scale) < 0.01f) {
    return;
  }
  m_scale = clamped;
  Layout(m_winW, m_winH);
}

void TopBar::Layout(float winW, float winH) {
  m_winW = winW;
  m_winH = winH;

  const float s = m_scale;
  const float button = 28.0f * s;
  const float gap = 4.0f * s;
  const float paddingX = 7.0f * s;
  const float height = static_cast<float>(m_cfg.TopBarHeight) * s;
  const float marginX = 8.0f * s;
  // Vertically aligned with the window-control capsule at the top right.
  const float marginY = 6.0f * s;
  // Keep clear of the window controls (4 x 28dp buttons + paddings).
  const float rightLimit = winW - (132.0f * s);

  float cursor = marginX + paddingX;
  float barRight = marginX + paddingX;
  const float buttonTop = marginY + (height - button) * 0.5f;

  for (auto &btn : m_buttons) {
    if (cursor + button + paddingX > rightLimit) {
      btn.rect = D2D1::RectF(0.0f, 0.0f, 0.0f, 0.0f);
      continue;
    }
    btn.rect = D2D1::RectF(cursor, buttonTop, cursor + button,
                           buttonTop + button);
    cursor += button + gap;
    barRight = btn.rect.right + paddingX;
    btn.toggled = IsActionToggled(btn.action);
  }

  if (barRight <= marginX + paddingX) {
    m_barRect = D2D1::RectF(0.0f, 0.0f, 0.0f, 0.0f);
    m_hoverRect = D2D1::RectF(0.0f, 0.0f, 0.0f, 0.0f);
    m_radius = 0.0f;
    return;
  }

  m_barRect = D2D1::RectF(marginX, marginY, barRight, marginY + height);
  m_radius = height * 0.5f;
  m_hoverRect = D2D1::RectF(0.0f, 0.0f, winW, m_barRect.bottom + 8.0f * s);
}

void TopBar::ResolveTarget(uint64_t nowMs) {
  if (!m_cfg.EnableTopBar) {
    m_target = 0.0f;
    return;
  }
  if (m_cfg.TopBarAlwaysVisible || m_hoverZone) {
    m_target = 1.0f;
    return;
  }
  if (m_hideDeadline != 0 && nowMs < m_hideDeadline) {
    m_target = 1.0f;
    return;
  }
  m_target = 0.0f;
}

bool TopBar::Tick(uint64_t nowMs) {
  ResolveTarget(nowMs);
  const float previous = m_opacity;
  m_opacity = Approach(m_opacity, m_target);
  for (auto &btn : m_buttons) {
    btn.toggled = IsActionToggled(btn.action);
  }
  return fabsf(previous - m_opacity) > 0.001f;
}

bool TopBar::NeedsTimer(uint64_t nowMs) const {
  if (fabsf(m_opacity - m_target) > 0.001f) return true;
  if (m_hideDeadline != 0 && nowMs < m_hideDeadline) return true;
  return false;
}

bool TopBar::OnMouseMove(float x, float y, uint64_t nowMs) {
  if (!m_cfg.EnableTopBar) return false;

  bool changed = false;

  for (auto &btn : m_buttons) {
    const bool hovered = PtIn(x, y, btn.rect);
    if (hovered != btn.hovered) {
      btn.hovered = hovered;
      changed = true;
    }
  }

  const bool inZone = PtIn(x, y, m_hoverRect);
  if (inZone != m_hoverZone) {
    m_hoverZone = inZone;
    changed = true;
    if (inZone) {
      m_hideDeadline = 0;
    } else if (!m_cfg.TopBarAlwaysVisible) {
      m_hideDeadline = nowMs + static_cast<uint64_t>(m_cfg.RevealGraceMs);
    }
  }

  if (changed) {
    ResolveTarget(nowMs);
  }
  return changed;
}

bool TopBar::OnLButtonDown(float x, float y, HWND hwnd) {
  if (!m_cfg.EnableTopBar || m_opacity <= 0.15f) return false;
  for (const auto &btn : m_buttons) {
    if (!PtIn(x, y, btn.rect)) continue;
    const HotkeyAction action = HotkeyForAction(btn.action);
    if (action != HotkeyAction::None && hwnd != nullptr) {
      HandleHotkeyAction(hwnd, action);
    }
    return true;
  }
  return false;
}

bool TopBar::HitTest(float x, float y) const {
  if (m_opacity <= 0.15f) return false;
  for (const auto &btn : m_buttons) {
    if (PtIn(x, y, btn.rect)) return true;
  }
  return false;
}

void TopBar::ForceHide() {
  m_opacity = 0.0f;
  m_target = 0.0f;
  m_hoverZone = false;
  m_hideDeadline = 0;
  for (auto &btn : m_buttons) {
    btn.hovered = false;
  }
}

void TopBar::Reassert() {
  if (!m_cfg.EnableTopBar) {
    m_opacity = 0.0f;
    m_target = 0.0f;
    return;
  }
  if (m_cfg.TopBarAlwaysVisible) {
    m_opacity = 1.0f;
    m_target = 1.0f;
  } else {
    m_opacity = 0.0f;
    m_target = 0.0f;
    m_hoverZone = false;
    m_hideDeadline = 0;
  }
}

void TopBar::Render(ID2D1DeviceContext *dc, HWND hwnd,
                    const BarFrameInput &input) {
  (void)hwnd;
  if (!dc || m_opacity <= 0.004f) return;
  if (m_barRect.right <= m_barRect.left) return;

  const float s = m_scale;

  ComPtr<ID2D1Layer> layer;
  bool useLayer = false;
  if (SUCCEEDED(dc->CreateLayer(&layer)) && layer) {
    D2D1_LAYER_PARAMETERS params = D2D1::LayerParameters();
    params.contentBounds = m_barRect;
    const float shadowMargin = 50.0f * s;
    params.contentBounds.left -= shadowMargin;
    params.contentBounds.top -= shadowMargin;
    params.contentBounds.right += shadowMargin;
    params.contentBounds.bottom += shadowMargin;
    params.opacity = m_opacity;
    dc->PushLayer(params, layer.Get());
    useLayer = true;
  }

  bool glassDrawn = false;
  if (input.bgCommandList != nullptr && g_config.EnableGeekGlass) {
    QuickView::UI::GeekGlass::GeekGlassConfig config =
        QuickView::UI::GeekGlass::GetGlobalThemeConfig();
    config.panelBounds = m_barRect;
    config.cornerRadius = m_radius;
    config.pBackgroundCommandList = input.bgCommandList;
    config.backgroundTransform = input.bgTransform;
    config.opacity = g_config.GlassPanelsOpacity / 100.0f;
    m_glass.InitializeResources(dc);
    m_glass.DrawGeekGlassPanel(dc, config);
    m_glass.DrawGeekGlassToppings(dc, config);
    glassDrawn = true;
  }

  if (!glassDrawn) {
    const bool isLight = IsLightThemeActive();
    const D2D1_COLOR_F fill =
        isLight ? D2D1::ColorF(0.96f, 0.96f, 0.98f, 0.92f)
                : D2D1::ColorF(0.09f, 0.09f, 0.11f, 0.88f);
    ComPtr<ID2D1SolidColorBrush> bgBrush;
    if (SUCCEEDED(dc->CreateSolidColorBrush(fill, bgBrush.GetAddressOf()))) {
      dc->FillRoundedRectangle(
          D2D1::RoundedRect(m_barRect, m_radius, m_radius),
          bgBrush.Get());
    }
  }

  const auto &palette = QuickView::UI::Theme::GetThemePalette();
  ComPtr<ID2D1SolidColorBrush> hoverBrush;
  ComPtr<ID2D1SolidColorBrush> iconBrush;
  ComPtr<ID2D1SolidColorBrush> activeBrush;
  D2D1_COLOR_F hoverColor = palette.hoverTint;
  hoverColor.a = 0.75f;
  dc->CreateSolidColorBrush(hoverColor, hoverBrush.GetAddressOf());
  dc->CreateSolidColorBrush(palette.text, iconBrush.GetAddressOf());
  dc->CreateSolidColorBrush(palette.accentText, activeBrush.GetAddressOf());

  for (const auto &btn : m_buttons) {
    if (btn.rect.right <= btn.rect.left) continue;

    if (btn.hovered && hoverBrush) {
      dc->FillRoundedRectangle(
          D2D1::RoundedRect(btn.rect, kHoverRadius * s, kHoverRadius * s),
          hoverBrush.Get());
    }

    if (btn.icon == nullptr) continue;
    ID2D1Brush *brush = btn.toggled ? activeBrush.Get() : iconBrush.Get();
    if (brush == nullptr) continue;

    const float width = btn.rect.right - btn.rect.left;
    const float height = btn.rect.bottom - btn.rect.top;
    const float side = (std::min)(width, height) * kIconScale;
    const float cx = (btn.rect.left + btn.rect.right) * 0.5f;
    const float cy = (btn.rect.top + btn.rect.bottom) * 0.5f;
    const D2D1_RECT_F iconRect = D2D1::RectF(
        cx - side * 0.5f, cy - side * 0.5f, cx + side * 0.5f, cy + side * 0.5f);
    QuickView::UI::GeekIconRenderer::DrawVectorIcon(dc, *btn.icon, iconRect,
                                                    brush);
  }

  if (useLayer) {
    dc->PopLayer();
  }
}

// ===========================================================================
// StatusBar
// ===========================================================================

void StatusBar::SetConfig(const ExtConfig &cfg) { m_cfg = cfg; }

void StatusBar::SetScale(float scale) {
  const float clamped = (scale > 0.5f && scale < 4.0f) ? scale : 1.0f;
  if (fabsf(clamped - m_scale) < 0.01f) {
    return;
  }
  m_scale = clamped;
  m_fmtScale = -1.0f;
  Layout(m_winW, m_winH);
}

void StatusBar::Layout(float winW, float winH) {
  m_winW = winW;
  m_winH = winH;
  const float s = m_scale;
  const float height = static_cast<float>(m_cfg.StatusBarHeight) * s;
  m_rect = D2D1::RectF(0.0f, winH - height, winW, winH);
  m_hoverRect = D2D1::RectF(0.0f, winH - height - 8.0f * s, winW, winH);
}

void StatusBar::ResolveTarget(uint64_t nowMs) {
  if (!m_cfg.EnableStatusBar) {
    m_target = 0.0f;
    return;
  }
  if (m_cfg.StatusBarAlwaysVisible || m_hoverZone) {
    m_target = 1.0f;
    return;
  }
  if (m_hideDeadline != 0 && nowMs < m_hideDeadline) {
    m_target = 1.0f;
    return;
  }
  m_target = 0.0f;
}

bool StatusBar::Tick(uint64_t nowMs) {
  ResolveTarget(nowMs);
  const float previous = m_opacity;
  m_opacity = Approach(m_opacity, m_target);
  return fabsf(previous - m_opacity) > 0.001f;
}

bool StatusBar::NeedsTimer(uint64_t nowMs) const {
  if (fabsf(m_opacity - m_target) > 0.001f) return true;
  if (m_hideDeadline != 0 && nowMs < m_hideDeadline) return true;
  return false;
}

bool StatusBar::OnMouseMove(float x, float y, uint64_t nowMs) {
  if (!m_cfg.EnableStatusBar) return false;
  const bool inZone = PtIn(x, y, m_hoverRect);
  if (inZone == m_hoverZone) return false;

  m_hoverZone = inZone;
  if (inZone) {
    m_hideDeadline = 0;
  } else if (!m_cfg.StatusBarAlwaysVisible) {
    m_hideDeadline = nowMs + static_cast<uint64_t>(m_cfg.RevealGraceMs);
  }
  ResolveTarget(nowMs);
  return true;
}

bool StatusBar::HitTest(float x, float y) const {
  return m_opacity > 0.15f && PtIn(x, y, m_rect);
}

void StatusBar::ForceHide() {
  m_opacity = 0.0f;
  m_target = 0.0f;
  m_hoverZone = false;
  m_hideDeadline = 0;
}

void StatusBar::Reassert() {
  if (!m_cfg.EnableStatusBar) {
    m_opacity = 0.0f;
    m_target = 0.0f;
    return;
  }
  if (m_cfg.StatusBarAlwaysVisible) {
    m_opacity = 1.0f;
    m_target = 1.0f;
  } else {
    m_opacity = 0.0f;
    m_target = 0.0f;
    m_hoverZone = false;
    m_hideDeadline = 0;
  }
}

void StatusBar::EnsureText(float scale) {
  if (!m_dw) {
    ComPtr<IUnknown> factory;
    if (SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,
                                      __uuidof(IDWriteFactory),
                                      factory.GetAddressOf())) &&
        factory) {
      factory.As(&m_dw);
    }
  }
  if (!m_dw) return;
  if (m_fmt && fabsf(m_fmtScale - scale) < 0.01f) return;

  m_fmt.Reset();
  const float fontSize = 12.0f * scale;
  if (FAILED(m_dw->CreateTextFormat(L"Segoe UI", nullptr,
                                    DWRITE_FONT_WEIGHT_NORMAL,
                                    DWRITE_FONT_STYLE_NORMAL,
                                    DWRITE_FONT_STRETCH_NORMAL, fontSize, L"",
                                    m_fmt.GetAddressOf()))) {
    return;
  }
  m_fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  m_fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
  m_fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
  m_fmtScale = scale;
}

std::wstring StatusBar::BuildText() const {
  std::wstring text;
  for (StatusField field : m_cfg.StatusBarFields) {
    std::wstring part = BuildFieldText(field);
    if (part.empty()) continue;
    if (!text.empty()) text += L"   \u00B7   ";
    text += part;
  }
  return text;
}

void StatusBar::Render(ID2D1DeviceContext *dc, HWND hwnd) {
  (void)hwnd;
  if (!dc || m_opacity <= 0.004f) return;
  if (m_rect.right <= m_rect.left) return;
  if (g_imagePath.empty()) return;

  const float s = m_scale;
  EnsureText(s);

  ComPtr<ID2D1Layer> layer;
  bool useLayer = false;
  if (SUCCEEDED(dc->CreateLayer(&layer)) && layer) {
    D2D1_LAYER_PARAMETERS params = D2D1::LayerParameters();
    params.contentBounds = m_rect;
    params.opacity = m_opacity;
    dc->PushLayer(params, layer.Get());
    useLayer = true;
  }

  const auto &palette = QuickView::UI::Theme::GetThemePalette();
  const bool isLight = IsLightThemeActive();

  ComPtr<ID2D1SolidColorBrush> bgBrush;
  const D2D1_COLOR_F bgFill =
      isLight ? D2D1::ColorF(0.95f, 0.95f, 0.97f, 0.90f)
              : D2D1::ColorF(0.06f, 0.06f, 0.08f, 0.78f);
  if (SUCCEEDED(dc->CreateSolidColorBrush(bgFill, bgBrush.GetAddressOf()))) {
    dc->FillRectangle(m_rect, bgBrush.Get());
  }

  ComPtr<ID2D1SolidColorBrush> lineBrush;
  D2D1_COLOR_F lineColor = palette.border;
  lineColor.a = 0.5f;
  if (SUCCEEDED(dc->CreateSolidColorBrush(lineColor, lineBrush.GetAddressOf()))) {
    dc->DrawLine(D2D1::Point2F(m_rect.left, m_rect.top + 0.5f),
                 D2D1::Point2F(m_rect.right, m_rect.top + 0.5f), lineBrush.Get(),
                 1.0f);
  }

  const std::wstring text = BuildText();
  if (text.empty() || !m_fmt) {
    if (useLayer) dc->PopLayer();
    return;
  }

  ComPtr<ID2D1SolidColorBrush> textBrush;
  D2D1_COLOR_F textColor = palette.text;
  textColor.a = 0.86f;
  if (SUCCEEDED(dc->CreateSolidColorBrush(textColor, textBrush.GetAddressOf()))) {
    const D2D1_RECT_F textRect =
        D2D1::RectF(m_rect.left + 12.0f * s, m_rect.top,
                    m_rect.right - 12.0f * s, m_rect.bottom);
    dc->DrawText(text.c_str(), static_cast<UINT32>(text.size()), m_fmt.Get(),
                 textRect, textBrush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
  }

  if (useLayer) {
    dc->PopLayer();
  }
}

} // namespace QuickView::Ext
