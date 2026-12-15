// LensTypes.h - what the Lens is showing: a view + its subject (a person, an event).
// NavEntry is what the Back/Forward stacks hold (core/dsa/Stack.h).
// Who uses it: every gui/lens file.
#pragma once
#include "core/common/Types.h"

enum class View : int { Home = 0, Person, Events, Family, Causes, Hash, Wealth, Heaps, Path, Actions, Memory, Grid, Sorting, Lab, Empires, Wars, COUNT };

// Lens pane control IDs (shared: LensPane handlers and the MainFrame --uitest harness).
const UINT IDC_LENS_TABS = 34001;
const UINT IDC_LBACK = 34010, IDC_LFWD = 34011, IDC_LFIRST = 34012, IDC_LPREV = 34013, IDC_LPLAY = 34014,
           IDC_LNEXT = 34015, IDC_LLAST = 34016, IDC_LSPEED = 34017, IDC_LFIND = 34018;

struct NavEntry {
    View view = View::Home;
    tge::HumanId person = -1;
    tge::EventId event = -1;
    int aux = 0;                  // Heaps: 0 = max-heap (hungriest), 1 = min-heap (weakest)
    bool operator==(const NavEntry& o) const {
        return view == o.view && person == o.person && event == o.event && aux == o.aux;
    }
    bool operator!=(const NavEntry& o) const { return !(*this == o); }
};

inline const wchar_t* viewName(View v) {
    switch (v) {
        case View::Home: return L"Home";
        case View::Person: return L"Person";
        case View::Events: return L"Events";
        case View::Family: return L"Family";
        case View::Causes: return L"Causes";
        case View::Hash: return L"Hash";
        case View::Wealth: return L"Wealth";
        case View::Heaps: return L"Heaps";
        case View::Path: return L"Path";
        case View::Actions: return L"Actions";
        case View::Memory: return L"Memory";
        case View::Grid: return L"Grid";
        case View::Sorting: return L"Sorting";
        case View::Lab: return L"Complexity Lab";
        case View::Empires: return L"Empires";
        case View::Wars: return L"Wars";
        default: return L"?";
    }
}

// The tab strip's label: the view name, shortened where one row of tabs needs the room.
// One-line plain-language subtext under each tab label: what this view is for (beginner aid).
inline const wchar_t* tabInfo(View v) {
    switch (v) {
        case View::Home: return L"system overview";
        case View::Person: return L"needs & traits";
        case View::Events: return L"life story";
        case View::Family: return L"parents & kids";
        case View::Causes: return L"why it happened";
        case View::Hash: return L"name buckets";
        case View::Wealth: return L"richest first";
        case View::Heaps: return L"hungriest first";
        case View::Path: return L"3-algo race";
        case View::Actions: return L"today's choices";
        case View::Memory: return L"grudges & rumours";
        case View::Grid: return L"neighbour cells";
        case View::Sorting: return L"merge sort race";
        case View::Lab: return L"big-O curves";
        case View::Empires: return L"kings & tech";
        case View::Wars: return L"fronts & battles";
        default: return L"";
    }
}

// The always-visible tab strip is curated (Phase 14): the five pure-algorithm demos (Wealth,
// Heaps, Path, Grid, Sorting) live in View > Algorithms and the Home map links instead, so the
// strip stays short. The views themselves still exist and are graded.
inline const View* curatedTabs(int& n) {
    static const View t[] = {View::Home, View::Person, View::Events, View::Family, View::Causes,
                             View::Hash, View::Actions, View::Memory, View::Empires, View::Wars, View::Lab};
    n = 11;
    return t;
}
inline int curatedIndex(View v) {
    int n; const View* t = curatedTabs(n);
    for (int i = 0; i < n; ++i) if (t[i] == v) return i;
    return -1;                       // not on the curated strip (opened via menu / Home link)
}

inline const wchar_t* tabLabel(View v) { return v == View::Lab ? L"Lab" : viewName(v); }
