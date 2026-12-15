// GodDialog.h - God Mode "edit a person" dialog (MFC CDialog from the IDD_GOD_EDIT template).
// Purpose: pick an attribute (hunger, health, happiness, greed, empathy, honesty), see its current value,
//          type a signed change. The dialog changes NOTHING itself: on OK the caller pushes one
//          EditAttribute Command (rule 4: the GUI never mutates sim state).
// Complexity: O(1). Who uses it: CMainFrame::OnGodEdit.
#pragma once
#include <afxwin.h>
#include <string>
#include "core/humans/Human.h"

class CGodEditDlg : public CDialog {
public:
    CGodEditDlg(const tge::Human& h, const std::wstring& label, CWnd* parent);
    int selector = 0;      // EditAttribute selector (Command.h: 0 hunger, 1 health, 3 happiness, 4..6 traits)
    int amount = 0;        // signed change, -100..100

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    afx_msg void OnAttrChange();
    DECLARE_MESSAGE_MAP()

private:
    const tge::Human& h_;
    std::wstring label_;
    void showNow();
};
