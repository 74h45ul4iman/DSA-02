// Assets.cpp - see Assets.h.
#include "Assets.h"
#include <atlimage.h>
#include <cstdio>
#include <vector>

namespace assets {
namespace {

std::unique_ptr<Gdiplus::Bitmap> town_[132], farm_[132];
bool sprites_ = false;

struct Icon { wchar_t name[40]; HICON h = nullptr; };
Icon icons_[24];
int iconCount_ = 0;

// Town 95/104 look like figures at 16 px but are props (target, well); the farm pack has people.
const Character chars_[4] = {{1, 108}, {1, 109}, {1, 123}, {1, 124}};

std::unique_ptr<Gdiplus::Bitmap> loadPng(const std::wstring& path) {
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return nullptr;
    auto b = std::make_unique<Gdiplus::Bitmap>(path.c_str());
    if (b->GetLastStatus() != Gdiplus::Ok) return nullptr;
    return b;
}

// 32 bpp alpha bitmap -> HICON that DrawIconEx/CMFCButton(bAlphaBlend) blends correctly.
HICON alphaIcon(Gdiplus::Bitmap& bmp) {
    HBITMAP color = nullptr;
    if (bmp.GetHBITMAP(Gdiplus::Color(0, 0, 0, 0), &color) != Gdiplus::Ok || !color) return nullptr;
    BITMAP bm = {};
    GetObject(color, sizeof(bm), &bm);
    const int w = bm.bmWidth, h = bm.bmHeight;
    std::vector<unsigned char> mask((size_t)((w + 15) / 16) * 2 * (size_t)h, 0);
    HBITMAP mono = CreateBitmap(w, h, 1, 1, mask.data());
    ICONINFO ii = {};
    ii.fIcon = TRUE;
    ii.hbmColor = color;
    ii.hbmMask = mono;
    HICON ic = CreateIconIndirect(&ii);
    DeleteObject(mono);
    DeleteObject(color);
    return ic;
}

} // namespace

bool init(const std::wstring& dataDir) {
    const std::wstring font = dataDir + L"\\fonts\\CascadiaMono.ttf";
    if (GetFileAttributesW(font.c_str()) != INVALID_FILE_ATTRIBUTES)
        AddFontResourceExW(font.c_str(), FR_PRIVATE, nullptr);

    const wchar_t* names[] = {
        L"play_E6E1D6_20", L"play_D9A441_20", L"pause_E6E1D6_20", L"pause_D9A441_20",
        L"next_E6E1D6_20", L"next_8C8A84_20", L"save_E6E1D6_20", L"folder_open_E6E1D6_20",
        L"arrow_left_4A90C8_16", L"arrow_left_B8C7D6_16", L"arrow_right_4A90C8_16", L"arrow_right_B8C7D6_16",
        L"previous_4A90C8_16", L"previous_B8C7D6_16", L"next_4A90C8_16", L"next_B8C7D6_16",
        L"chevron_left_4A90C8_16", L"chevron_left_B8C7D6_16", L"chevron_right_4A90C8_16", L"chevron_right_B8C7D6_16",
        L"play_4A90C8_16", L"pause_4A90C8_16", L"search_6B7C8F_16",
    };
    for (const wchar_t* n : names) {
        auto b = loadPng(dataDir + L"\\icons\\" + n + L".png");
        if (!b) continue;
        HICON ic = alphaIcon(*b);
        if (!ic) continue;
        Icon& slot = icons_[iconCount_++];
        wcsncpy_s(slot.name, n, _TRUNCATE);
        slot.h = ic;
    }

    for (int i = 0; i < 132; ++i) {
        wchar_t tail[32];
        swprintf_s(tail, L"\\sprites\\town\\tile_%04d.png", i);
        town_[i] = loadPng(dataDir + tail);
        swprintf_s(tail, L"\\sprites\\farm\\tile_%04d.png", i);
        farm_[i] = loadPng(dataDir + tail);
    }
    sprites_ = town_[0] != nullptr && town_[25] != nullptr && farm_[108] != nullptr;
    return sprites_;
}

void shutdown() {
    for (int i = 0; i < 132; ++i) { town_[i].reset(); farm_[i].reset(); }
    for (int i = 0; i < iconCount_; ++i) if (icons_[i].h) DestroyIcon(icons_[i].h);
    iconCount_ = 0;
    sprites_ = false;
}

bool haveSprites() { return sprites_; }
Gdiplus::Bitmap* town(int i) { return i >= 0 && i < 132 ? town_[i].get() : nullptr; }
Gdiplus::Bitmap* farm(int i) { return i >= 0 && i < 132 ? farm_[i].get() : nullptr; }

HICON icon(const wchar_t* name) {
    if (!name) return nullptr;
    for (int i = 0; i < iconCount_; ++i)
        if (wcscmp(icons_[i].name, name) == 0) return icons_[i].h;
    return nullptr;
}

const Character* characters(int& count) { count = 4; return chars_; }

} // namespace assets
