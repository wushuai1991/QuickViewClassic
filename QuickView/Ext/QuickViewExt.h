#pragma once
// ============================================================================
// QuickView/Ext/QuickViewExt.h
//
// Entry points for the optional UI extension layer. The core calls exactly
// these functions, and every call site is marked with "[EXT]" in the core file
// so that a rebase onto upstream QuickView is a handful of lines to re-apply.
//
// Core hooks:
//   wWinMain (after UIRenderer::Initialize)   -> Initialize(hwnd)
//   UIRenderer::OnResize                     -> OnResize(w, h)
//   UIRenderer::RenderStaticLayer            -> Render(dc, hwnd, bgList, bgXf)
//   WndProc WM_MOUSEMOVE                     -> OnMouseMove(x, y)
//   WndProc WM_LBUTTONDOWN                   -> OnLButtonDown(x, y, hwnd)
//   WndProc WM_TIMER                         -> OnTimer(wParam)
// ============================================================================

#include "pch.h"

#include "ExtConfig.h"

namespace QuickView::Ext {

void Initialize(HWND hwnd);
void Shutdown();

// Live configuration. Bind settings widgets to its fields, then call
// PersistAndApply() so the change is stored and reflected immediately.
ExtConfig& Config();

// Re-parses the CSV lists, persists to QuickView.ini and re-applies to the
// bars. Returns false when a CSV list contained only unknown names (the list
// then stays unchanged and the text is reverted).
bool PersistAndApply();

void OnResize(unsigned width, unsigned height);

// Draws both bars onto the static UI layer surface.
void Render(ID2D1DeviceContext* dc, HWND hwnd,
            ID2D1CommandList* bgCommandList,
            const D2D1_MATRIX_3X2_F& bgTransform);

// Returns true when hover/reveal state changed and a static repaint is needed.
bool OnMouseMove(float x, float y);

// Returns true when the click was consumed by a bar button.
bool OnLButtonDown(float x, float y, HWND hwnd);

// Returns true when the timer id belongs to this layer.
bool OnTimer(UINT_PTR timerId);

// Re-reads [QuickViewExt] from QuickView.ini and re-applies it live.
void ReloadConfig();

// True when the pointer is over an interactive extension surface.
bool HitTest(float x, float y);

} // namespace QuickView::Ext
