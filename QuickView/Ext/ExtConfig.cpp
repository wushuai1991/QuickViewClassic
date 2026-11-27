#include "pch.h"
#include "ExtConfig.h"

#include "EditState.h"     // GetConfigPath()
#include "StringUtils.h"   // QuickView::SplitAndTrimCSV()

namespace QuickView::Ext {
namespace {

constexpr const wchar_t* kSection = L"QuickViewExt";

// ---------------------------------------------------------------------------
// Token tables (single source of truth for both parsing and serialization)
// ---------------------------------------------------------------------------
struct ActionTokenRow {
    BarAction action;
    const wchar_t* token;
};

constexpr ActionTokenRow kActionTokens[] = {
    {BarAction::OpenFile,       L"OpenFile"},
    {BarAction::NavPrev,        L"NavPrev"},
    {BarAction::NavNext,        L"NavNext"},
    {BarAction::ZoomOut,        L"ZoomOut"},
    {BarAction::ZoomIn,         L"ZoomIn"},
    {BarAction::Zoom100,        L"Zoom100"},
    {BarAction::ZoomFit,        L"ZoomFit"},
    {BarAction::ZoomFitWindow,  L"ZoomFitWindow"},
    {BarAction::RotateCCW,      L"RotateCCW"},
    {BarAction::RotateCW,       L"RotateCW"},
    {BarAction::FlipH,          L"FlipH"},
    {BarAction::Gallery,        L"Gallery"},
    {BarAction::InfoPanel,      L"InfoPanel"},
    {BarAction::ExifPanel,      L"ExifPanel"},
    {BarAction::Fullscreen,     L"Fullscreen"},
    {BarAction::Compare,        L"Compare"},
    {BarAction::Slideshow,      L"Slideshow"},
    {BarAction::Settings,       L"Settings"},
    {BarAction::Help,           L"Help"},
    {BarAction::AlwaysOnTop,    L"AlwaysOnTop"},
};

struct FieldTokenRow {
    StatusField field;
    const wchar_t* token;
};

constexpr FieldTokenRow kFieldTokens[] = {
    {StatusField::Index,      L"Index"},
    {StatusField::Name,       L"Name"},
    {StatusField::Dimensions, L"Dimensions"},
    {StatusField::Format,     L"Format"},
    {StatusField::ColorSpace, L"ColorSpace"},
    {StatusField::FileSize,   L"FileSize"},
    {StatusField::Zoom,       L"Zoom"},
    {StatusField::Page,       L"Page"},
    {StatusField::Decoder,    L"Decoder"},
    {StatusField::Date,       L"Date"},
};

// ---------------------------------------------------------------------------
// INI helpers
// ---------------------------------------------------------------------------
int ReadInt(const wchar_t* ini, const wchar_t* key, int fallback) {
    return static_cast<int>(::GetPrivateProfileIntW(kSection, key, fallback, ini));
}

std::wstring ReadStr(const wchar_t* ini, const wchar_t* key, const wchar_t* fallback) {
    wchar_t buf[2048] = {};
    ::GetPrivateProfileStringW(kSection, key, fallback, buf, 2048, ini);
    return std::wstring(buf);
}

void WriteInt(const wchar_t* ini, const wchar_t* key, int value) {
    wchar_t buf[32] = {};
    swprintf_s(buf, L"%d", value);
    ::WritePrivateProfileStringW(kSection, key, buf, ini);
}

void WriteBool(const wchar_t* ini, const wchar_t* key, bool value) {
    ::WritePrivateProfileStringW(kSection, key, value ? L"1" : L"0", ini);
}

void WriteStr(const wchar_t* ini, const wchar_t* key, const std::wstring& value) {
    ::WritePrivateProfileStringW(kSection, key, value.c_str(), ini);
}

// Joins tokens back into a CSV list.
std::wstring JoinActions(const std::vector<BarAction>& values) {
    std::wstring out;
    for (BarAction value : values) {
        const wchar_t* token = ExtConfig::ActionToken(value);
        if (!token) continue;
        if (!out.empty()) out += L',';
        out += token;
    }
    return out;
}

std::wstring JoinFields(const std::vector<StatusField>& values) {
    std::wstring out;
    for (StatusField value : values) {
        const wchar_t* token = ExtConfig::FieldToken(value);
        if (!token) continue;
        if (!out.empty()) out += L',';
        out += token;
    }
    return out;
}

} // namespace

// ---------------------------------------------------------------------------
// Token conversion
// ---------------------------------------------------------------------------
const wchar_t* ExtConfig::ActionToken(BarAction action) noexcept {
    for (const auto& row : kActionTokens) {
        if (row.action == action) return row.token;
    }
    return nullptr;
}

BarAction ExtConfig::ParseAction(std::wstring_view token) noexcept {
    for (const auto& row : kActionTokens) {
        if (token == row.token) return row.action;
    }
    return BarAction::None;
}

const wchar_t* ExtConfig::FieldToken(StatusField field) noexcept {
    for (const auto& row : kFieldTokens) {
        if (row.field == field) return row.token;
    }
    return nullptr;
}

StatusField ExtConfig::ParseField(std::wstring_view token) noexcept {
    for (const auto& row : kFieldTokens) {
        if (token == row.token) return row.field;
    }
    return StatusField::None;
}

// ---------------------------------------------------------------------------
// Defaults / load / save
// ---------------------------------------------------------------------------
void ExtConfig::ResetDefaults() {
    EnableTopBar = true;
    TopBarAlwaysVisible = false;   // hover reveal by default
    EnableStatusBar = true;
    StatusBarAlwaysVisible = true; // status bar stays visible by default

    TopBarHeight = 32;
    StatusBarHeight = 22;
    RevealGraceMs = 260;

    TopBarButtons = {
        BarAction::OpenFile,
        BarAction::NavPrev,
        BarAction::NavNext,
        BarAction::ZoomOut,
        BarAction::ZoomIn,
        BarAction::Zoom100,
        BarAction::ZoomFit,
        BarAction::RotateCCW,
        BarAction::RotateCW,
        BarAction::Gallery,
        BarAction::InfoPanel,
        BarAction::Fullscreen,
        BarAction::Settings,
    };

    StatusBarFields = {
        StatusField::Index,
        StatusField::Name,
        StatusField::Dimensions,
        StatusField::Format,
        StatusField::ColorSpace,
        StatusField::FileSize,
        StatusField::Zoom,
    };

    TopBarButtonsCsv = JoinActions(TopBarButtons);
    StatusBarFieldsCsv = JoinFields(StatusBarFields);
}

bool ExtConfig::SyncListsFromCsv() {
    bool ok = true;

    std::vector<BarAction> buttons;
    for (const auto& token : QuickView::SplitAndTrimCSV(TopBarButtonsCsv, L',')) {
        const BarAction action = ParseAction(token);
        if (action != BarAction::None) buttons.push_back(action);
    }
    if (buttons.empty()) {
        ok = false; // keep the previous list, the mirror is reverted below
    } else {
        TopBarButtons = std::move(buttons);
    }
    TopBarButtonsCsv = JoinActions(TopBarButtons);

    std::vector<StatusField> fields;
    for (const auto& token : QuickView::SplitAndTrimCSV(StatusBarFieldsCsv, L',')) {
        const StatusField field = ParseField(token);
        if (field != StatusField::None) fields.push_back(field);
    }
    if (fields.empty()) {
        ok = false;
    } else {
        StatusBarFields = std::move(fields);
    }
    StatusBarFieldsCsv = JoinFields(StatusBarFields);

    return ok;
}

void ExtConfig::Load() {
    ResetDefaults();

    const std::wstring iniPath = GetConfigPath(false);
    if (iniPath.empty()) return;
    const wchar_t* ini = iniPath.c_str();

    EnableTopBar = ReadInt(ini, L"EnableTopBar", EnableTopBar ? 1 : 0) != 0;
    TopBarAlwaysVisible = ReadInt(ini, L"TopBarAlwaysVisible", TopBarAlwaysVisible ? 1 : 0) != 0;
    EnableStatusBar = ReadInt(ini, L"EnableStatusBar", EnableStatusBar ? 1 : 0) != 0;
    StatusBarAlwaysVisible = ReadInt(ini, L"StatusBarAlwaysVisible", StatusBarAlwaysVisible ? 1 : 0) != 0;

    TopBarHeight = ReadInt(ini, L"TopBarHeight", TopBarHeight);
    StatusBarHeight = ReadInt(ini, L"StatusBarHeight", StatusBarHeight);
    RevealGraceMs = ReadInt(ini, L"RevealGraceMs", RevealGraceMs);

    if (TopBarHeight < 24) TopBarHeight = 24;
    if (TopBarHeight > 64) TopBarHeight = 64;
    if (StatusBarHeight < 16) StatusBarHeight = 16;
    if (StatusBarHeight > 48) StatusBarHeight = 48;
    if (RevealGraceMs < 0) RevealGraceMs = 0;
    if (RevealGraceMs > 2000) RevealGraceMs = 2000;

    const std::wstring defaultButtons = JoinActions(TopBarButtons);
    const std::wstring defaultFields = JoinFields(StatusBarFields);
    TopBarButtonsCsv = ReadStr(ini, L"TopBarButtons", defaultButtons.c_str());
    StatusBarFieldsCsv = ReadStr(ini, L"StatusBarFields", defaultFields.c_str());
    SyncListsFromCsv();

    // Materialize the section once so users can discover and hand-edit the keys.
    wchar_t probe[8] = {};
    if (::GetPrivateProfileStringW(kSection, L"EnableTopBar", L"", probe, 8, ini) == 0) {
        Save();
    }
}

void ExtConfig::Save() const {
    const std::wstring iniPath = GetConfigPath(false);
    if (iniPath.empty()) return;
    const wchar_t* ini = iniPath.c_str();

    WriteBool(ini, L"EnableTopBar", EnableTopBar);
    WriteBool(ini, L"TopBarAlwaysVisible", TopBarAlwaysVisible);
    WriteBool(ini, L"EnableStatusBar", EnableStatusBar);
    WriteBool(ini, L"StatusBarAlwaysVisible", StatusBarAlwaysVisible);
    WriteInt(ini, L"TopBarHeight", TopBarHeight);
    WriteInt(ini, L"StatusBarHeight", StatusBarHeight);
    WriteInt(ini, L"RevealGraceMs", RevealGraceMs);

    WriteStr(ini, L"TopBarButtons", JoinActions(TopBarButtons));
    WriteStr(ini, L"StatusBarFields", JoinFields(StatusBarFields));
}

} // namespace QuickView::Ext
