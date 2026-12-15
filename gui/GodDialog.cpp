// GodDialog.cpp - see GodDialog.h.
#include "GodDialog.h"
#include "resource.h"

using namespace tge;

namespace {
struct AttrChoice { const wchar_t* name; int selector; };
const AttrChoice CHOICES[] = {
    {L"Hunger", 0}, {L"Health", 1}, {L"Happiness", 3}, {L"Greed (trait)", 4}, {L"Empathy (trait)", 5}, {L"Honesty (trait)", 6},
};
const int CHOICE_COUNT = (int)(sizeof(CHOICES) / sizeof(CHOICES[0]));

int valueOf(const Human& h, int selector) {
    switch (selector) {
        case 0: return h.hunger;
        case 1: return h.health;
        case 3: return h.happiness;
        case 4: return h.greed;
        case 5: return h.empathy;
        case 6: return h.honesty;
        default: return 0;
    }
}
} // namespace

BEGIN_MESSAGE_MAP(CGodEditDlg, CDialog)
    ON_CBN_SELCHANGE(IDC_GOD_ATTR, &CGodEditDlg::OnAttrChange)
END_MESSAGE_MAP()

CGodEditDlg::CGodEditDlg(const Human& h, const std::wstring& label, CWnd* parent)
    : CDialog(IDD_GOD_EDIT, parent), h_(h), label_(label) {}

BOOL CGodEditDlg::OnInitDialog() {
    CDialog::OnInitDialog();
    SetDlgItemText(IDC_GOD_WHO, (L"Person: " + label_).c_str());
    CComboBox* box = (CComboBox*)GetDlgItem(IDC_GOD_ATTR);
    for (int i = 0; i < CHOICE_COUNT; ++i) box->AddString(CHOICES[i].name);
    box->SetCurSel(3);                                   // greed: the trait that drives theft
    SetDlgItemText(IDC_GOD_AMOUNT, L"30");
    showNow();
    return TRUE;
}

void CGodEditDlg::showNow() {
    const int sel = ((CComboBox*)GetDlgItem(IDC_GOD_ATTR))->GetCurSel();
    if (sel < 0 || sel >= CHOICE_COUNT) return;
    SetDlgItemText(IDC_GOD_NOW, (L"now " + std::to_wstring(valueOf(h_, CHOICES[sel].selector))).c_str());
}

void CGodEditDlg::OnAttrChange() { showNow(); }

void CGodEditDlg::OnOK() {
    const int sel = ((CComboBox*)GetDlgItem(IDC_GOD_ATTR))->GetCurSel();
    BOOL ok = FALSE;
    const int v = (int)GetDlgItemInt(IDC_GOD_AMOUNT, &ok, TRUE);
    if (sel < 0 || sel >= CHOICE_COUNT || !ok || v < -100 || v > 100 || v == 0) {
        AfxMessageBox(L"Type a change between -100 and 100 (not 0).", MB_ICONINFORMATION);
        return;
    }
    selector = CHOICES[sel].selector;
    amount = v;
    CDialog::OnOK();
}
