#include "pch.h"
#include "ExtSettings.h"

#include <cmath>

#include "ExtConfig.h"
#include "GeekIconLibrary.h"
#include "QuickViewExt.h"

extern AppConfig g_config;

namespace QuickView::Ext {
namespace {

namespace Icons = GeekIcons;

// Slider mirrors: the settings widgets bind floats, the config stores ints.
float s_topBarHeight = 32.0f;
float s_statusBarHeight = 22.0f;
float s_revealGraceMs = 260.0f;

bool PrefersChinese() {
  int lang = g_config.Language;
  if (lang == 0) {
    const LANGID uiLang = ::GetUserDefaultUILanguage();
    return PRIMARYLANGID(uiLang) == LANG_CHINESE;
  }
  return lang == 2 || lang == 3; // 2 = zh-CN, 3 = zh-TW
}

void AddLabel(SettingsTab &tab, std::wstring_view text, OptionType type) {
  SettingsItem item;
  item.label.assign(text);
  item.type = type;
  tab.items.push_back(std::move(item));
}

void AddHeader(SettingsTab &tab, std::wstring_view text) {
  AddLabel(tab, text, OptionType::Header);
}

void AddInfo(SettingsTab &tab, std::wstring_view text) {
  AddLabel(tab, text, OptionType::InfoLabel);
}

void AddSeparator(SettingsTab &tab) { AddLabel(tab, L"", OptionType::Separator); }

void AddToggle(SettingsTab &tab, std::wstring_view text, bool *value,
               const wchar_t *tooltip) {
  SettingsItem item;
  item.label.assign(text);
  item.type = OptionType::Toggle;
  item.pBoolVal = value;
  item.tooltipText = tooltip;
  item.onChange = [](SettingsOverlay *, SettingsItem *) { PersistAndApply(); };
  tab.items.push_back(std::move(item));
}

void AddSlider(SettingsTab &tab, std::wstring_view text, float *value,
               float lo, float hi, float step, const wchar_t *format,
               const wchar_t *tooltip,
               void (*commit)(SettingsOverlay *, SettingsItem *)) {
  SettingsItem item;
  item.label.assign(text);
  item.type = OptionType::Slider;
  item.pFloatVal = value;
  item.minVal = lo;
  item.maxVal = hi;
  item.step = step;
  item.displayFormat = format;
  item.tooltipText = tooltip;
  item.onChange = commit;
  tab.items.push_back(std::move(item));
}

void AddInput(SettingsTab &tab, std::wstring_view text, std::wstring *value,
              const wchar_t *tooltip) {
  SettingsItem item;
  item.label.assign(text);
  item.type = OptionType::Input;
  item.pStrVal = value;
  item.tooltipText = tooltip;
  item.onChange = [](SettingsOverlay *overlay, SettingsItem *item) {
    const bool ok = PersistAndApply();
    if (overlay == nullptr || item == nullptr) return;
    const bool zh = PrefersChinese();
    if (ok) {
      overlay->SetItemStatus(item->label, zh ? L"已应用" : L"Applied",
                             D2D1::ColorF(0.1f, 0.8f, 0.1f));
    } else {
      overlay->SetItemStatus(item->label,
                             zh ? L"包含未知名称，已还原" : L"Unknown names, reverted",
                             D2D1::ColorF(0.9f, 0.3f, 0.3f));
    }
  };
  tab.items.push_back(std::move(item));
}

void CommitTopBarHeight(SettingsOverlay *, SettingsItem *) {
  ExtConfig &cfg = Config();
  cfg.TopBarHeight = static_cast<int>(lroundf(s_topBarHeight));
  PersistAndApply();
}

void CommitStatusBarHeight(SettingsOverlay *, SettingsItem *) {
  ExtConfig &cfg = Config();
  cfg.StatusBarHeight = static_cast<int>(lroundf(s_statusBarHeight));
  PersistAndApply();
}

void CommitRevealGrace(SettingsOverlay *, SettingsItem *) {
  ExtConfig &cfg = Config();
  cfg.RevealGraceMs = static_cast<int>(lroundf(s_revealGraceMs));
  PersistAndApply();
}

} // namespace

void BuildSettingsTab(SettingsTab &tab) {
  ExtConfig &cfg = Config();
  const bool zh = PrefersChinese();

  tab.name = zh ? L"扩展" : L"Extensions";
  tab.icon = Icons::Advanced;
  tab.isNew = true;

  // Slider mirrors always start from the live config.
  s_topBarHeight = static_cast<float>(cfg.TopBarHeight);
  s_statusBarHeight = static_cast<float>(cfg.StatusBarHeight);
  s_revealGraceMs = static_cast<float>(cfg.RevealGraceMs);

  // ---------------------------------------------------------------- Top bar
  AddHeader(tab, zh ? L"顶部工具栏" : L"Top bar");
  AddToggle(tab, zh ? L"显示顶部工具栏" : L"Show top bar", &cfg.EnableTopBar,
            zh ? L"在图像上方浮动显示一排快捷按钮，不占用图像显示区域。"
               : L"Floats a row of quick buttons above the image without "
                 L"shrinking the viewport.");
  AddToggle(tab, zh ? L"常驻显示（关闭则悬停出现）" : L"Always visible (off = on hover)",
            &cfg.TopBarAlwaysVisible,
            zh ? L"关闭时：鼠标移到窗口顶部才会浮现，离开后自动淡出。"
               : L"When off, the bar only appears while the pointer is near "
                 L"the top edge.");
  AddSlider(tab, zh ? L"顶栏高度" : L"Top bar height", &s_topBarHeight, 24.0f,
            64.0f, 1.0f, L"%.0f px",
            zh ? L"按钮条的高度（会乘以界面缩放比例）。"
               : L"Height of the bar in DIP (scaled by the UI scale).",
            &CommitTopBarHeight);
  AddInput(tab, zh ? L"顶栏按钮" : L"Top bar buttons", &cfg.TopBarButtonsCsv,
           zh ? L"逗号分隔，顺序即显示顺序；未知名称会被忽略。"
              : L"Comma separated. Order defines the on-screen order; unknown "
                L"names are ignored.");

  AddSeparator(tab);

  // ------------------------------------------------------------- Status bar
  AddHeader(tab, zh ? L"底部状态栏" : L"Status bar");
  AddToggle(tab, zh ? L"显示底部状态栏" : L"Show status bar",
            &cfg.EnableStatusBar,
            zh ? L"在窗口底部显示文件名、尺寸、格式、缩放等信息。"
               : L"Shows file name, dimensions, format and zoom at the bottom "
                 L"edge.");
  AddToggle(tab, zh ? L"常驻显示（关闭则悬停出现）"
                    : L"Always visible (off = on hover)",
            &cfg.StatusBarAlwaysVisible, nullptr);
  AddSlider(tab, zh ? L"状态栏高度" : L"Status bar height", &s_statusBarHeight,
            16.0f, 48.0f, 1.0f, L"%.0f px", nullptr, &CommitStatusBarHeight);
  AddInput(tab, zh ? L"状态栏字段" : L"Status bar fields",
           &cfg.StatusBarFieldsCsv,
           zh ? L"逗号分隔，顺序即显示顺序；空值字段会自动隐藏。"
              : L"Comma separated. Empty fields are skipped automatically.");

  AddSeparator(tab);

  // ---------------------------------------------------------------- Behavior
  AddHeader(tab, zh ? L"行为" : L"Behavior");
  AddSlider(tab, zh ? L"悬停消失延迟" : L"Hover hide delay", &s_revealGraceMs,
            0.0f, 2000.0f, 20.0f, L"%.0f ms",
            zh ? L"鼠标离开感应区后，栏继续停留的时间。"
               : L"How long a hover-revealed bar stays after the pointer "
                 L"leaves.",
            &CommitRevealGrace);

  AddInfo(tab, zh ? L"顶栏按钮可用名称（逗号分隔，按顺序显示）："
                  : L"Top bar button names (comma separated, in display order):");
  AddInfo(tab, L"OpenFile, NavPrev, NavNext, ZoomIn, ZoomOut, Zoom100, ZoomFit,");
  AddInfo(tab, L"ZoomFitWindow, RotateCW, RotateCCW, FlipH, Gallery, InfoPanel,");
  AddInfo(tab, L"ExifPanel, Fullscreen, Compare, Slideshow, Settings, Help,");
  AddInfo(tab, L"AlwaysOnTop");
  AddInfo(tab, zh ? L"状态栏字段可用名称：" : L"Status bar field names:");
  AddInfo(tab, L"Index, Name, Dimensions, Format, ColorSpace, FileSize, Zoom,");
  AddInfo(tab, L"Page, Decoder, Date");

  AddSeparator(tab);
  SettingsItem itemReset = {};
  itemReset.label = zh ? L"恢复默认" : L"Reset to defaults";
  itemReset.type = OptionType::ActionButton;
  itemReset.buttonText = zh ? L"恢复默认设置" : L"Restore default settings";
  itemReset.isDestructive = true;
  itemReset.onChange = [](SettingsOverlay *overlay, [[maybe_unused]] SettingsItem *item) {
    Config().ResetDefaults();
    PersistAndApply();
    if (overlay != nullptr) {
      overlay->RequestRebuild();
    }
  };
  tab.items.push_back(std::move(itemReset));
}

} // namespace QuickView::Ext
