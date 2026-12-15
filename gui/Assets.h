// Assets.h - loads the third-party art once at startup: Kenney CC0 tiles (data/sprites), Fluent UI
//          System Icons MIT (data/icons, PNG), Cascadia Mono OFL (data/fonts, AddFontResourceEx).
//          Missing file -> nullptr: the map falls back to procedural tiles, buttons to their text.
//          Sprites are GDI+ Bitmaps (proper PNG alpha); icons are alpha HICONs for CMFCButton::SetImage.
// Complexity: init O(files); lookups O(1) sprites, O(icons) linear over 24 names.
// Who uses it: MainFrame (init), MapView (tiles, characters), WorldPane + LensPane (icons).
// Idea from: FINISH_PLAN.md section 8 (Kenney, Fluent UI System Icons, Cascadia Mono rows).
#pragma once
#include <afxwin.h>
#include <objidl.h>
#include <gdiplus.h>
#include <memory>
#include <string>

namespace assets {

bool init(const std::wstring& dataDir);          // fonts + icons + sprites; true when sprites exist
void shutdown();                                 // free GDI+ objects BEFORE GdiplusShutdown (App)
bool haveSprites();
Gdiplus::Bitmap* town(int i);                    // tile index in the Tiny Town pack, nullptr if absent
Gdiplus::Bitmap* farm(int i);                    // tile index in the Tiny Farm pack
HICON icon(const wchar_t* name);                 // e.g. L"play_E6E1D6_20"; nullptr if absent

// The six villager sprites: {pack, tile index}. 0 = town, 1 = farm.
struct Character { int pack; int idx; };
const Character* characters(int& count);

} // namespace assets
