#pragma once
// ============================================================================
// QuickView/Ext/ExtConfig.h
//
// Configuration for the optional UI extension layer (top bar + status bar).
//
// Design rule for this whole folder: it is ADDITIVE. No core module depends on
// it; the core only calls a handful of one-line hooks marked with "[EXT]" so
// that rebasing onto upstream QuickView stays cheap.
//
// Persistence: the main QuickView.ini, section [QuickViewExt]. Keys are written
// on first load (so they become discoverable) and can be edited by hand.
//
//   [QuickViewExt]
//   EnableTopBar=1                  ; 0/1
//   TopBarAlwaysVisible=0           ; 0 = reveal on hover, 1 = always pinned
//   TopBarButtons=OpenFile,NavPrev,NavNext,ZoomOut,ZoomIn,Zoom100,ZoomFit,
//                 RotateCCW,RotateCW,FlipH,Gallery,InfoPanel,Fullscreen,
//                 Compare,Settings,Help
//   EnableStatusBar=1               ; 0/1
//   StatusBarAlwaysVisible=1        ; 0 = reveal on hover, 1 = always pinned
//   StatusBarFields=Index,Name,Dimensions,Format,ColorSpace,FileSize,Zoom
//   TopBarHeight=32                 ; DIP, scaled by the app UI scale
//   StatusBarHeight=22              ; DIP
//   RevealGraceMs=260               ; hide delay after the pointer leaves
//
// Both CSV lists are order-sensitive: the on-screen order follows the list.
// Unknown tokens are ignored; an empty result falls back to the defaults.
// ============================================================================

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace QuickView::Ext {

// Top bar button identities. Tokens in the INI are these names verbatim.
enum class BarAction : uint8_t {
    None = 0,
    OpenFile,
    NavPrev,
    NavNext,
    ZoomOut,
    ZoomIn,
    Zoom100,
    ZoomFit,
    ZoomFitWindow,
    RotateCCW,
    RotateCW,
    FlipH,
    Gallery,
    InfoPanel,
    ExifPanel,
    Fullscreen,
    Compare,
    Slideshow,
    Settings,
    Help,
    AlwaysOnTop,
};

// Status bar fields. Tokens in the INI are these names verbatim.
enum class StatusField : uint8_t {
    None = 0,
    Index,       // 12 / 340
    Name,        // file name
    Dimensions,  // 1920 x 1080
    Format,      // JPEG (4:2:0)
    ColorSpace,  // sRGB
    FileSize,    // 2.4 MB
    Zoom,        // 100%
    Page,        // p2/8
    Decoder,     // TurboJPEG
    Date,        // capture / modified date
};

struct ExtConfig {
    bool EnableTopBar = true;
    bool TopBarAlwaysVisible = false;
    bool EnableStatusBar = true;
    bool StatusBarAlwaysVisible = true;

    int TopBarHeight = 32;      // DIP
    int StatusBarHeight = 22;   // DIP
    int RevealGraceMs = 260;

    std::vector<BarAction> TopBarButtons;
    std::vector<StatusField> StatusBarFields;

    // Raw CSV mirrors bound to the settings-page text inputs. Always kept in
    // normalized form after SyncListsFromCsv() so the UI shows what is applied.
    std::wstring TopBarButtonsCsv;
    std::wstring StatusBarFieldsCsv;

    ExtConfig() { ResetDefaults(); }

    void ResetDefaults();

    // Parses the CSV mirrors into the vector lists. When a list cannot be
    // parsed (unknown tokens only), the existing list is kept and the mirror is
    // reverted to it; returns false in that case.
    bool SyncListsFromCsv();

    // Reads [QuickViewExt] from the active QuickView.ini. Missing keys keep the
    // compiled defaults, then the merged result is written back once so the
    // section is present for hand editing.
    void Load();

    // Writes the current values back to [QuickViewExt].
    void Save() const;

    static const wchar_t* ActionToken(BarAction action) noexcept;
    static BarAction ParseAction(std::wstring_view token) noexcept;
    static const wchar_t* FieldToken(StatusField field) noexcept;
    static StatusField ParseField(std::wstring_view token) noexcept;
};

} // namespace QuickView::Ext
