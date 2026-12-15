// LensDraw.cpp - see LensDraw.h.
#include "lens/LensDraw.h"
#include "Theme.h"

using namespace Gdiplus;

namespace {
const wchar_t* monoFamily() {
    static const wchar_t* chosen = nullptr;
    if (!chosen) {
        FontFamily cascadia(L"Cascadia Mono");
        chosen = cascadia.IsAvailable() ? L"Cascadia Mono" : L"Consolas";   // fallback: Consolas
    }
    return chosen;
}

void roundRect(GraphicsPath& p, const RectF& r, float rad) {
    const float d = rad * 2;
    p.AddArc(r.X, r.Y, d, d, 180, 90);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    p.CloseFigure();
}
} // namespace

LensDraw::LensDraw(Graphics& gr, float z, PointF m, std::vector<HitTarget>& h)
    : g(gr), zoom(z), mouse(m), hits(h) {
    FontFamily segoe(L"Segoe UI"), segoeSemi(L"Segoe UI Semibold"), mf(monoFamily());
    body = std::make_unique<Font>(&segoe, px(13), FontStyleRegular, UnitPixel);
    bold = std::make_unique<Font>(segoeSemi.IsAvailable() ? &segoeSemi : &segoe, px(13), FontStyleRegular, UnitPixel);
    title = std::make_unique<Font>(segoeSemi.IsAvailable() ? &segoeSemi : &segoe, px(17), FontStyleRegular, UnitPixel);
    mono = std::make_unique<Font>(&mf, px(12.5f), FontStyleRegular, UnitPixel);
    monoSmall = std::make_unique<Font>(&mf, px(11.5f), FontStyleRegular, UnitPixel);
    note = std::make_unique<Font>(&segoe, px(12), FontStyleRegular, UnitPixel);
}

SizeF LensDraw::measure(const std::wstring& s, const Font* f) const {
    RectF out;
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(fmt.GetFormatFlags() | StringFormatFlagsMeasureTrailingSpaces);
    g.MeasureString(s.c_str(), (INT)s.size(), f, PointF(0, 0), &fmt, &out);
    return SizeF(out.Width, out.Height);
}

void LensDraw::node(const RectF& r, const std::wstring& txt, NodeStyle s, const Font* f,
                    const NavEntry* nav, const std::wstring& tip) {
    bool hover = false;
    if (nav) {
        hits.push_back(HitTarget{r, *nav, tip});
        if (r.Contains(mouse)) { hover = true; hovered = (int)hits.size() - 1; }
    }
    GraphicsPath path;
    roundRect(path, r, px(6));
    unsigned fill = theme::lNode, textColor = theme::lText, stroke = theme::lStroke;
    if (s == NodeStyle::Current) { fill = theme::lCurrent; textColor = 0xFFFFFFFF; }
    else if (s == NodeStyle::Visited) fill = theme::lVisited;
    else if (s == NodeStyle::Empty) { fill = 0x00FFFFFF; stroke = theme::lEmpty; textColor = theme::lDim; }
    SolidBrush b{Color(fill)};
    g.FillPath(&b, &path);
    Pen p(Color(stroke), hover ? px(2.5f) : px(1.5f));
    if (s == NodeStyle::Empty) p.SetDashStyle(DashStyleDash);
    g.DrawPath(&p, &path);
    StringFormat fmt;
    fmt.SetAlignment(StringAlignmentCenter);
    fmt.SetLineAlignment(StringAlignmentCenter);
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    SolidBrush tb{Color(textColor)};
    g.DrawString(txt.c_str(), (INT)txt.size(), f, r, &fmt, &tb);
}

void LensDraw::arrow(PointF a, PointF b, bool head, bool dashed, unsigned argb) {
    Pen p(Color(argb ? argb : theme::lStroke), px(1.5f));
    if (dashed) p.SetDashStyle(DashStyleDash);
    if (head) {
        AdjustableArrowCap cap(px(3.5f), px(3.5f), TRUE);
        p.SetCustomEndCap(&cap);
        g.DrawLine(&p, a, b);
    } else {
        g.DrawLine(&p, a, b);
    }
}

void LensDraw::elbow(PointF a, PointF b, float midY, bool head) {
    Pen p(Color(theme::lStroke), px(1.5f));
    PointF pts[4] = {a, PointF(a.X, midY), PointF(b.X, midY), b};
    if (head) {
        AdjustableArrowCap cap(px(3.5f), px(3.5f), TRUE);
        p.SetCustomEndCap(&cap);
    }
    g.DrawLines(&p, pts, 4);
}

void LensDraw::pointer(const std::wstring& label, PointF at, bool above) {
    const SizeF sz = measure(label, monoSmall.get());
    const float gap = px(14);
    const float y = above ? at.Y - gap - sz.Height : at.Y + gap;
    const RectF r(at.X - sz.Width / 2 - px(12), y, sz.Width + px(24), sz.Height + px(2));
    SolidBrush b{Color(theme::lPointer)};
    StringFormat fmt;
    fmt.SetAlignment(StringAlignmentCenter);
    g.DrawString(label.c_str(), (INT)label.size(), monoSmall.get(), r, &fmt, &b);
    arrow(PointF(at.X, above ? y + sz.Height : y), PointF(at.X, above ? at.Y - px(1) : at.Y + px(1)), true, false, theme::lPointer);
}

void LensDraw::nullBox(const RectF& r) {
    node(r, L"null", NodeStyle::Empty, monoSmall.get());
}

void LensDraw::text(const std::wstring& s, const RectF& r, const Font* f, unsigned argb,
                    StringAlignment h, StringAlignment v) {
    StringFormat fmt;
    fmt.SetAlignment(h);
    fmt.SetLineAlignment(v);
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    if (r.Height < f->GetHeight(&g) * 2.75f) fmt.SetFormatFlags(fmt.GetFormatFlags() | StringFormatFlagsNoWrap);   // one-line boxes never wrap
    SolidBrush b{Color(argb)};
    g.DrawString(s.c_str(), (INT)s.size(), f, r, &fmt, &b);
}

void LensDraw::bar(const RectF& r, int value) {
    if (value < 0) value = 0;
    if (value > 100) value = 100;
    SolidBrush back{Color(theme::lRule)}, fill{Color(theme::lStroke)};
    g.FillRectangle(&back, r);
    g.FillRectangle(&fill, r.X, r.Y, r.Width * value / 100.0f, r.Height);
}

void LensDraw::rule(float x, float y, float w) {
    SolidBrush b{Color(theme::lRule)};
    g.FillRectangle(&b, x, y, w, 1.0f);
}

void LensDraw::emptyState(const RectF& area, const std::wstring& sentence) {
    text(sentence, area, body.get(), theme::lDim, StringAlignmentCenter, StringAlignmentCenter);
}

void LensDraw::polyline(const PointF* pts, int n, bool head) {
    Pen p(Color(theme::lStroke), px(1.5f));
    if (head) {
        AdjustableArrowCap cap(px(3.5f), px(3.5f), TRUE);
        p.SetCustomEndCap(&cap);
    }
    g.DrawLines(&p, pts, n);
}
