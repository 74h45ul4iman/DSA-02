// LensView.cpp - shared helpers for the Lens views (labels read from the live sim).
#include "lens/LensView.h"
#include "core/history/EventType.h"

using namespace tge;

bool LensContext::personValid() const {
    return host && host->ready() && nav.person >= 0 && (size_t)nav.person < host->sim().humans().size();
}

bool LensContext::eventValid() const {
    return host && host->ready() && nav.event >= 0 && (size_t)nav.event < host->sim().history().size();
}

std::wstring personLabel(const SimHost& h, HumanId id) {
    if (id < 0 || (size_t)id >= h.sim().humans().size()) return L"?";
    return widen(h.sim().humans()[(size_t)id].name) + L" #" + std::to_wstring(id);
}

std::wstring dayText(Tick t) {
    if (t >= 0) return L"Day " + std::to_wstring(t);
    const long long before = -(long long)t;
    if (before >= 365) return std::to_wstring(before / 365) + L" y before";
    return std::to_wstring(before) + L" d before";
}

std::wstring eventShort(const SimHost& h, EventId id) {
    if (id < 0 || (size_t)id >= h.sim().history().size()) return L"?";
    const EventRecord& e = h.sim().history().get(id);
    return dayText(e.tick) + L" · " + widen(eventTypeName(e.type));
}
