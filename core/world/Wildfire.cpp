// Wildfire.cpp - see Wildfire.h.
#include "core/world/Wildfire.h"
#include "core/history/History.h"
#include "core/sim/SimContext.h"
#include <vector>

namespace tge {

namespace {
const int DX4[4] = {1, -1, 0, 0};
const int DY4[4] = {0, 0, 1, -1};
const int WDX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
const int WDY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
} // namespace

int Wildfire::windDir(Tick tick) const {
    const int period = tune_.fireWindPeriod > 0 ? tune_.fireWindPeriod : 30;
    const long long t = tick < 0 ? 0 : (long long)tick;
    return (int)((t / period) % 8);
}
int Wildfire::windDx(int dir) { return WDX[((dir % 8) + 8) % 8]; }
int Wildfire::windDy(int dir) { return WDY[((dir % 8) + 8) % 8]; }

int Wildfire::spreadChance(const Tile& to, int dx, int dy, Tick tick) const {
    if (to.fire > 0 || to.vegetation == 0) return 0;
    const int w = windDir(tick);
    const int dot = dx * windDx(w) + dy * windDy(w);
    const int wind = dot > 0 ? 200 : (dot == 0 ? 100 : 50);
    const int dry = 100 - (int)to.moisture;
    long long c = (long long)tune_.fireSpreadBasePct * to.vegetation * (dry < 0 ? 0 : dry) * wind / (100LL * 100 * 100);
    if (c > 95) c = 95;
    return (int)c;
}

EventId Wildfire::originOf(const World& w, const History& h, TileCoord c) const {
    if (!w.contains(c)) return -1;
    const size_t i = (size_t)c.y * (size_t)w.width() + (size_t)c.x;
    if (i < origin_.size() && origin_[i] >= 0) return origin_[i];
    for (size_t k = h.size(); k-- > 0;) {                    // the Fire event recorded at this very tile
        const EventRecord& e = h.get((EventId)k);
        if (e.type == EventType::Fire && e.where == c) return e.id;
    }
    return -1;
}

void Wildfire::onTick(SimContext& ctx) {
    World& w = *ctx.worldObj;
    const int W = w.width(), H = w.height();
    const size_t V = (size_t)W * (size_t)H;
    if (origin_.size() != V) {
        origin_.clear();
        for (size_t i = 0; i < V; ++i) origin_.push_back(-1);
    }

    // 1) who burns at the start of the day
    std::vector<int> burning;
    for (int i = 0; i < (int)V; ++i)
        if (w.tile(TileCoord{(int16_t)(i % W), (int16_t)(i / W)}).fire > 0) burning.push_back(i);
    if (burning.empty()) { stats_.burningNow = 0; return; }   // no fire: no RNG, no change
    for (int i : burning)
        if (origin_[(size_t)i] < 0) origin_[(size_t)i] = originOf(w, *ctx.history, TileCoord{(int16_t)(i % W), (int16_t)(i / W)});

    // 2) spread
    for (int i : burning) {
        const int x = i % W, y = i / W;
        for (int d = 0; d < 4; ++d) {
            const TileCoord n{(int16_t)(x + DX4[d]), (int16_t)(y + DY4[d])};
            if (!w.contains(n)) continue;
            const int chance = spreadChance(w.tile(n), DX4[d], DY4[d], ctx.tick);
            if (chance <= 0) continue;
            if (ctx.world->range(1, 100) > chance) continue;
            Tile& t = w.tileMut(n);
            t.fire = (uint8_t)(tune_.fireBurnDays > 0 ? tune_.fireBurnDays : 1);
            origin_[(size_t)n.y * W + n.x] = origin_[(size_t)i];
            ++stats_.ignited;
        }
    }

    // 3) burn down
    for (int i : burning) {
        const TileCoord c{(int16_t)(i % W), (int16_t)(i / W)};
        Tile& t = w.tileMut(c);
        if (t.fire > 0) --t.fire;
        if (t.fire == 0) {
            w.burnOut(c);
            origin_[(size_t)i] = -1;
            ++stats_.burntOut;
        }
    }

    // 4) people standing in fire
    DynArray<Human>& humans = *ctx.humans;
    for (size_t k = 0; k < humans.size(); ++k) {
        Human& h = humans[k];
        if (!h.alive || !w.contains(h.pos) || w.tile(h.pos).fire == 0) continue;
        h.setAttr(Attr::Health, h.health - tune_.fireDamage);
        if (h.health > 0) continue;
        std::vector<EventId> causes;
        const EventId origin = origin_[(size_t)h.pos.y * W + h.pos.x];
        if (origin >= 0) causes.push_back(origin);
        ctx.history->record(EventType::Death, ctx.tick, {h.id}, h.pos, (int)DeathCause::Fire, causes, EF_VERIFIED);
        h.alive = false;
        h.action = ActionType::Idle;
        h.target = {-1, -1};
        ++ctx.metrics->deaths;
        ++stats_.deaths;
    }

    int now = 0;
    for (size_t i = 0; i < V; ++i)
        if (w.tile(TileCoord{(int16_t)(i % W), (int16_t)(i / W)}).fire > 0) ++now;
    stats_.burningNow = now;
}

} // namespace tge
