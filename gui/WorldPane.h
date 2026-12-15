// WorldPane.h - the left half, "The World": a 44 px header (run, pause, step, 1x/5x/20x as themed
//          MFC CMFCButtons + "Day N · M alive"), the map (CMapView) and the narrator feed (CFeedList).
// Commands from the buttons go to the main frame (WM_COMMAND), which owns the clock.
// Selections from the map or the feed arrive as WM_APP_SELECT and are forwarded to the frame.
// Who uses it: MainFrame.
#pragma once
#include <afxwin.h>
#include <afxbutton.h>
#include "MapView.h"
#include "FeedList.h"
#include "SimHost.h"

enum : UINT {
    ID_SIM_RUN = 32801, ID_SIM_PAUSE, ID_SIM_STEP, ID_SIM_SPEED1, ID_SIM_SPEED5, ID_SIM_SPEED20,
    ID_VIEW_PROJECTOR, ID_VIEW_CODE, ID_GOD_FIRE, ID_GOD_FOOD, ID_GOD_EDIT, IDC_MAP = 33001, IDC_FEED
};

class CWorldPane : public CWnd {
    SimHost* host_ = nullptr;
    CMFCButton run_, pause_, step_, s1_, s5_, s20_, save_, load_;
    int textLeft_ = 0;                    // the header text starts right of the last button
    CFont uiFont_, symFont_;
    int speed_ = 1;
    bool running_ = false;
    void styleButton(CMFCButton& b, bool active);
public:
    CMapView map;                      // the feed now lives in the Lens pane (right), not here

    BOOL create(CWnd* parent, SimHost* host);
    void setClock(bool running, int speed);
    void refreshStatus();                 // header text + feed count (cheap)
    void layout();
protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC*) { return TRUE; }
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg LRESULT OnAppSelect(WPARAM w, LPARAM l);
    afx_msg LRESULT OnAppTile(WPARAM w, LPARAM l) { return GetParent()->SendMessage(WM_APP_TILE, w, l); }
    afx_msg BOOL OnCommand(WPARAM w, LPARAM l);
    DECLARE_MESSAGE_MAP()
};
