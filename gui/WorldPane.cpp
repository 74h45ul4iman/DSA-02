// WorldPane.cpp - see WorldPane.h.
#include "WorldPane.h"
#include "Assets.h"
#include "Theme.h"
#include <string>

BEGIN_MESSAGE_MAP(CWorldPane, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
    ON_MESSAGE(WM_APP_SELECT, &CWorldPane::OnAppSelect)
    ON_MESSAGE(WM_APP_TILE, &CWorldPane::OnAppTile)
END_MESSAGE_MAP()

BOOL CWorldPane::create(CWnd* parent, SimHost* host) {
    host_ = host;
    if (!CWnd::Create(AfxRegisterWndClass(CS_DBLCLKS, ::LoadCursor(nullptr, IDC_ARROW)), L"World",
                      WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, CRect(0, 0, 10, 10), parent, 1))
        return FALSE;
    uiFont_.CreatePointFont(95, L"Segoe UI");
    symFont_.CreatePointFont(95, L"Segoe UI Symbol");

    struct B { CMFCButton* b; const wchar_t* text; UINT id; const wchar_t* tip; const wchar_t* img; };
    B list[] = {
        {&run_, L"Run", ID_SIM_RUN, L"Run the world (Space)", L"play_E6E1D6_20"},
        {&pause_, L"Pause", ID_SIM_PAUSE, L"Pause the world (Space)", L"pause_E6E1D6_20"},
        {&step_, L"Step", ID_SIM_STEP, L"Advance one day (Right arrow while paused)", L"next_E6E1D6_20"},
        {&s1_, L"1x", ID_SIM_SPEED1, L"2 days per second", nullptr},
        {&s5_, L"5x", ID_SIM_SPEED5, L"10 days per second", nullptr},
        {&s20_, L"20x", ID_SIM_SPEED20, L"40 days per second", nullptr},
        {&save_, L"", ID_FILE_SAVE, L"Save the world to a .json file (Ctrl+S)", L"save_E6E1D6_20"},
        {&load_, L"", ID_FILE_OPEN, L"Load a saved world (Ctrl+O)", L"folder_open_E6E1D6_20"},
    };
    for (const B& b : list) {
        b.b->Create(b.text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, CRect(0, 0, 10, 10), this, b.id);
        b.b->SetFont(&uiFont_);
        b.b->SetTooltip(b.tip);
        styleButton(*b.b, false);
        if (b.img) {
            HICON dis = b.id == ID_SIM_STEP ? assets::icon(L"next_8C8A84_20") : nullptr;
            b.b->SetImage(assets::icon(b.img), FALSE, nullptr, dis, TRUE);
        }
    }
    map.attach(host);
    map.Create(AfxRegisterWndClass(CS_DBLCLKS, ::LoadCursor(nullptr, IDC_HAND)), L"Map",
               WS_CHILD | WS_VISIBLE, CRect(0, 0, 10, 10), this, IDC_MAP);
    setClock(false, 1);
    return TRUE;
}

void CWorldPane::styleButton(CMFCButton& b, bool active) {
    b.m_nFlatStyle = CMFCButton::BUTTONSTYLE_FLAT;
    b.m_bTransparent = FALSE;
    b.m_bDrawFocus = FALSE;
    b.SetFaceColor(active ? theme::wLine : theme::wPanel, TRUE);
    b.SetTextColor(active ? theme::wSel : theme::wText);
    b.SetTextHotColor(theme::wSel);
}

void CWorldPane::setClock(bool running, int speed) {
    running_ = running;
    speed_ = speed;
    styleButton(run_, running);
    styleButton(pause_, !running);
    // the active clock state wears the gold icon, the idle one the light icon
    run_.SetImage(assets::icon(running ? L"play_D9A441_20" : L"play_E6E1D6_20"), FALSE, nullptr, nullptr, TRUE);
    pause_.SetImage(assets::icon(!running ? L"pause_D9A441_20" : L"pause_E6E1D6_20"), FALSE, nullptr, nullptr, TRUE);
    styleButton(s1_, speed == 1);
    styleButton(s5_, speed == 5);
    styleButton(s20_, speed == 20);
    step_.EnableWindow(!running);
    Invalidate(FALSE);
    for (CMFCButton* b : {&run_, &pause_, &step_, &s1_, &s5_, &s20_, &save_, &load_}) b->Invalidate(FALSE);
}

void CWorldPane::layout() {
    CRect rc;
    GetClientRect(&rc);
    const int w = rc.Width() - 1;                      // the last column is the 1 px divider
    int x = theme::grid;
    const int top = 8, h = theme::headerH - 16;
    const int widths[] = {64, 76, 64, 36, 36, 42, 36, 36};
    CMFCButton* bs[] = {&run_, &pause_, &step_, &s1_, &s5_, &s20_, &save_, &load_};
    for (int i = 0; i < 8; ++i) {
        if (i == 3 || i == 6) x += theme::grid;      // gaps before the speeds and before save/load
        bs[i]->MoveWindow(x, top, widths[i], h);
        x += widths[i] + 4;
    }
    textLeft_ = x + theme::grid;
    map.MoveWindow(0, theme::headerH, w, rc.Height() - theme::headerH - 1);   // map fills the pane
}

void CWorldPane::OnSize(UINT type, int cx, int cy) {
    CWnd::OnSize(type, cx, cy);
    if (map.GetSafeHwnd()) layout();
}

void CWorldPane::refreshStatus() {
    CRect rc;
    GetClientRect(&rc);
    InvalidateRect(CRect(textLeft_, 0, rc.Width(), theme::headerH), FALSE);
}

void CWorldPane::OnPaint() {
    CPaintDC dc(this);
    CRect rc;
    GetClientRect(&rc);
    // header band + lines; the map and feed paint themselves
    dc.FillSolidRect(0, 0, rc.Width(), theme::headerH, theme::wPanel);
    dc.FillSolidRect(0, theme::headerH - 1, rc.Width(), 1, theme::wLine);
    dc.FillSolidRect(rc.Width() - 1, 0, 1, rc.Height(), theme::wLine);       // the divider
    if (!host_ || !host_->ready()) return;
    const std::wstring day = L"Day " + std::to_wstring(host_->sim().tick());
    const std::wstring mid = day + L" · " + std::to_wstring(host_->alive()) + L" alive";
    const std::wstring base = mid + L" · " + std::to_wstring(map.homeCount()) + L" homes";
    std::wstring s = running_ ? base : base + L" · paused";
    CFont* of = dc.SelectObject(&uiFont_);
    dc.SetBkMode(TRANSPARENT);
    dc.SetTextColor(theme::wText);
    CRect tr(textLeft_, 0, rc.Width() - 1 - theme::margin, theme::headerH);
    auto wide = [&]() { return dc.GetTextExtent(s.c_str(), (int)s.size()).cx > tr.Width(); };
    if (wide()) s = running_ ? mid : mid + L" · paused";   // narrow: drop the homes count first
    if (wide()) s = mid;                                   // the Pause button already says paused
    if (wide()) s = day;                                   // narrower: the status bar has the counts
    dc.DrawText(s.c_str(), (int)s.size(), &tr, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX | DT_END_ELLIPSIS);
    dc.SelectObject(of);
}

LRESULT CWorldPane::OnAppSelect(WPARAM w, LPARAM l) {
    return GetParent()->SendMessage(WM_APP_SELECT, w, l);
}

BOOL CWorldPane::OnCommand(WPARAM w, LPARAM l) {
    const UINT id = LOWORD(w);
    if ((id >= ID_SIM_RUN && id <= ID_SIM_SPEED20) || id == ID_FILE_SAVE || id == ID_FILE_OPEN) {
        GetParent()->SendMessage(WM_COMMAND, MAKEWPARAM(id, 0), 0);
        return TRUE;
    }
    return CWnd::OnCommand(w, l);
}
