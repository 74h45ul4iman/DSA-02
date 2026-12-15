// Theme.h - the two palettes of FINISH_PLAN.md section 3 (binding) and the layout sizes.
// Left half "The World": dark. Right half "The DSA Lens": white + light blue, one orange for pointers.
// Who uses it: every gui file. Plain constants; no logic.
#pragma once
#include <afxwin.h>

namespace theme {

// ---- left: The World (GDI COLORREF) ----
const COLORREF wBg    = RGB(0x14, 0x16, 0x1A);
const COLORREF wPanel = RGB(0x1C, 0x1F, 0x24);
const COLORREF wLine  = RGB(0x2E, 0x33, 0x3B);
const COLORREF wText  = RGB(0xE6, 0xE1, 0xD6);
const COLORREF wDim   = RGB(0x8C, 0x8A, 0x84);
const COLORREF wSel   = RGB(0xD9, 0xA4, 0x41);
const COLORREF wGood  = RGB(0x7F, 0xB0, 0x69);   // share / rescue
const COLORREF wBad   = RGB(0xC8, 0x55, 0x3D);   // theft / death
const COLORREF wInfo  = RGB(0x5B, 0x8F, 0xB9);   // rumor / water / hunger

// ---- right: The DSA Lens (ARGB for GDI+) ----
const unsigned lBg       = 0xFFFAFBFC;   // soft off-white: less glare than pure white
const unsigned lNode     = 0x668EC5F0;   // #8EC5F0 at 40% alpha: calmer fills
const unsigned lStroke   = 0xFF4A90C8;
const unsigned lText     = 0xFF1B2733;
const unsigned lDim      = 0xFF6B7C8F;
const unsigned lCurrent  = 0xFF2F7DC1;
const unsigned lVisited  = 0xFF8EC5F0;
const unsigned lEmpty    = 0xFFB8C7D6;
const unsigned lPointer  = 0xFFE8A33D;
const unsigned lRule     = 0xFFE6ECF3;
const COLORREF lBgRef    = RGB(0xFA, 0xFB, 0xFC);
const COLORREF lTextRef  = RGB(0x1B, 0x27, 0x33);
const COLORREF lDimRef   = RGB(0x6B, 0x7C, 0x8F);
const COLORREF lRuleRef  = RGB(0xE6, 0xEC, 0xF3);
const COLORREF lStrokeRef = RGB(0x4A, 0x90, 0xC8);
const COLORREF lCurrentRef = RGB(0x2F, 0x7D, 0xC1);

// ---- layout (pixels at 100%) ----
const int headerH = 48;    // both halves: toolbar / navigation header (more air)
const int tabsH   = 44;    // Lens tab row: label + info subtext (multiline wraps to two at 1280)
const int feedH   = 176;   // narrator feed docked in the Lens pane
const int footerH = 48;    // Lens step controls
const int factsH  = 34;    // Lens facts strip
const int grid    = 8;     // spacing grid
const int margin  = 18;    // canvas margins

} // namespace theme
