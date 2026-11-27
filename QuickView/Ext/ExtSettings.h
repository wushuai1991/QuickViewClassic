#pragma once
// ============================================================================
// QuickView/Ext/ExtSettings.h
//
// Builds the "Extensions" page of the settings overlay. The page content lives
// here (not in SettingsOverlay.cpp) so the core only needs one call site.
// ============================================================================

#include "SettingsOverlay.h"

namespace QuickView::Ext {

// Fills `tab` with the Extensions page (top bar + status bar options).
void BuildSettingsTab(SettingsTab& tab);

} // namespace QuickView::Ext
