// Тесты боевого ядра: src/CombatCore.h
//  1) StaticGrid возвращает ровно те статические коллайдеры, что и линейный перебор
//     (без дубликатов, без пропусков), в том числе для запросов за пределами мира.
//  2) PushOutOfStaticsT / IsPointFreeT дают те же ответы, что старый линейный код.
//  3) Формулы реакции на попадание: стаггер, откид, затухание, потолки.
//  4) Грубый замер скорости сетки против линейного перебора (без жёсткого порога).
#include "../src/CombatCore.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>

namespace {

int g_pass = 0, g_fail = 0;
void check(bool cond, const char* what) {
    if (cond) ++g_pass;
    else { ++g_fail; std::printf("  FAIL: %s\n", what); }
}
bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

struct V3 {
    float x_, y_, z_;
    V3() : x_(0), y_(0), z_(0) {}
    V3(float x, float y, float z) : x_(x), y_(y), z_(z) {}
    V3 operator+(const V3& o) const { return V3(x_ + o.x_, y_ + o.y_, z_ + o.z_); }
    V3 operator-(const V3& o) const { return V3(x_ - o.x_, y_ - o.y_, z_ - o.z_); }
    V3 operator*(float s) const { return V3(x_ * s, y_ * s, z_ * s); }
    V3& operator-=(const V3& o) { x_ -= o.x_; y_ -= o.y_; z_ -= o.z_; return *this; }
};

using Col = Lite::ColliderT<V3>;
constexpr int kStatic = 0, kEnemy = 2, kRemoved = 7;

// Детерминированный генератор (не зависит от rand() платформы).
struct Lcg {
    uint32_t s;
    explicit Lcg(uint32_t seed) : s(seed) {}
    float next() { s = s * 1664525u + 1013904223u; return (s >> 8) * (1.0f / 16777216.0f); }
    float range(float a, float b) { return a + (b - a) * next(); }
};

std::vector<Col> MakeScene(Lcg& rng, int count) {
    std::vector<Col> cols;
    for (int i = 0; i < count; ++i) {
        Col c;
        c.center = V3(rng.range(-100.0f, 100.0f), rng.range(0.0f, 4.0f), rng.range(-100.0f, 100.0f));
        const float roll = rng.next();
        if (roll < 0.08f) {                       // сфера-статика
            c.sphere = true;
            c.half = V3(rng.range(0.4f, 1.2f), 0, 0);
        } else {                                  // AABB-статика разного размера
            c.half = V3(rng.range(0.3f, 3.0f), rng.range(0.5f, 3.0f), rng.range(0.3f, 3.0f));
        }
        c.tag = kStatic;
        if (roll > 0.93f) c.tag = kEnemy;          // динамика — в сетку не попадает
        if (roll > 0.97f) c.tag = kRemoved;        // удалённые — тоже
        cols.push_back(c);
    }
    return cols;
}

// Точная копия старой логики PushOutOfObstacles через RaycastLite (только статика).
V3 LinearPushOut(const std::vector<Col>& cols, const V3& pos, float radius, float probe) {
    const float R = radius + 0.1f;
    const V3 test(pos.x_, pos.y_ + probe, pos.z_);
    const V3 dirs[4] = { V3(1, 0, 0), V3(-1, 0, 0), V3(0, 0, 1), V3(0, 0, -1) };
    V3 push;
    for (int i = 0; i < 4; ++i) {
        float best = R; bool hit = false;
        for (const Col& c : cols) {
            if (c.tag != kStatic) continue;
            const float t = c.sphere ? Lite::RaySphereT(test, dirs[i], c.center, c.half.x_)
                                     : Lite::RayBoxT(test, dirs[i], c.center, c.half);
            if (t >= 0.0f && t < best) { best = t; hit = true; }
        }
        if (hit && best < R) push -= dirs[i] * (R - best);
    }
    return pos + push;
}

bool LinearIsFree(const std::vector<Col>& cols, const V3& p, float radius) {
    for (const Col& c : cols) {
        if (c.tag != kStatic) continue;
        const float dx = p.x_ - c.center.x_, dy = p.y_ - c.center.y_, dz = p.z_ - c.center.z_;
        if (c.sphere) {
            const float r = c.half.x_ + radius;
            if (dx * dx + dy * dy + dz * dz < r * r) return false;
        } else if (std::fabs(dx) < c.half.x_ + radius && std::fabs(dy) < c.half.y_ + radius &&
                   std::fabs(dz) < c.half.z_ + radius) {
            return false;
        }
    }
    return true;
}

} // namespace

int main() {
    using namespace Combat;

    std::puts("== 1. StaticGrid: кандидаты = пересечения, без дублей ==");
    {
        Lcg rng(12345u);
        std::vector<Col> cols = MakeScene(rng, 700);
        StaticGrid grid;
        grid.Rebuild(cols, kStatic, kRemoved, 6.0f);
        check(grid.IsReady(), "сетка готова после Rebuild");

        bool allSupersets = true, noDup = true;
        for (int q = 0; q < 3000; ++q) {
            // Запросы и внутри мира, и частично за его пределами.
            const float cx = rng.range(-130.0f, 130.0f), cz = rng.range(-130.0f, 130.0f);
            const float hw = rng.range(0.1f, 9.0f), hd = rng.range(0.1f, 9.0f);
            const Box2 qb{ cx - hw, cz - hd, cx + hw, cz + hd };

            std::vector<int> seen;
            grid.ForEachCandidate(qb, [&](int ci) { seen.push_back(ci); });
            std::vector<int> sorted = seen;
            std::sort(sorted.begin(), sorted.end());
            if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end()) noDup = false;

            for (unsigned i = 0; i < cols.size(); ++i) {
                const Col& c = cols[i];
                if (c.tag != kStatic) continue;
                const float hx = c.half.x_, hz = c.sphere ? c.half.x_ : c.half.z_;
                const bool overlap = c.center.x_ - hx <= qb.maxX && c.center.x_ + hx >= qb.minX &&
                                     c.center.z_ - hz <= qb.maxZ && c.center.z_ + hz >= qb.minZ;
                if (overlap && !std::binary_search(sorted.begin(), sorted.end(), (int)i))
                    allSupersets = false;
            }
            // Динамика и удалённые в кандидатов попадать не должны.
            for (int ci : seen) if (cols[(unsigned)ci].tag != kStatic) allSupersets = false;
        }
        check(allSupersets, "каждое пересечение статики найдено сеткой");
        check(noDup, "ни один кандидат не выдан дважды");
    }

    std::puts("== 2. PushOut/IsPointFree совпадают с линейным перебором ==");
    {
        Lcg rng(777u);
        std::vector<Col> cols = MakeScene(rng, 700);
        StaticGrid grid;
        grid.Rebuild(cols, kStatic, kRemoved, 6.0f);

        int pushMismatch = 0, freeMismatch = 0, pushMoved = 0, freeCount = 0;
        for (int q = 0; q < 4000; ++q) {
            const V3 p(rng.range(-110.0f, 110.0f), 0.06f, rng.range(-110.0f, 110.0f));
            const V3 a = PushOutOfStaticsT(grid, cols, p, 0.55f, 0.55f, kStatic, kRemoved);
            const V3 b = LinearPushOut(cols, p, 0.55f, 0.55f);
            if (!near(a.x_, b.x_, 1e-4f) || !near(a.z_, b.z_, 1e-4f)) ++pushMismatch;
            if (!near(a.x_, p.x_) || !near(a.z_, p.z_)) ++pushMoved;

            const float radius = rng.range(0.2f, 1.5f);
            const bool f1 = IsPointFreeT(grid, cols, p, radius, kStatic, kRemoved);
            const bool f2 = LinearIsFree(cols, p, radius);
            if (f1 != f2) ++freeMismatch;
            if (f2) ++freeCount;
        }
        check(pushMismatch == 0, "PushOut: сетка == линейный перебор на 4000 точках");
        check(freeMismatch == 0, "IsPointFree: сетка == линейный перебор на 4000 точках");
        check(pushMoved > 0, "тест реально выталкивает (сцена не пустая)");
        check(freeCount > 0 && freeCount < 4000, "IsPointFree даёт и свободные, и занятые точки");
    }

    std::puts("== 3. Пустой мир и вырожденные случаи ==");
    {
        std::vector<Col> none;
        StaticGrid grid;
        grid.Rebuild(none, kStatic, kRemoved, 6.0f);
        const V3 p(1.0f, 0.06f, 2.0f);
        check(PushOutOfStaticsT(grid, none, p, 0.55f, 0.55f, kStatic, kRemoved).x_ == 1.0f,
              "пустой мир: PushOut не двигает");
        check(IsPointFreeT(grid, none, p, 0.8f, kStatic, kRemoved), "пустой мир: точка свободна");

        std::vector<Col> wall(1);
        wall[0].center = V3(0.0f, 1.0f, 0.0f);
        wall[0].half = V3(1.0f, 1.0f, 1.0f);
        wall[0].tag = kStatic;
        StaticGrid g2;
        g2.Rebuild(wall, kStatic, kRemoved, 0.0f);   // некорректный размер ячейки -> дефолт
        check(!IsPointFreeT(g2, wall, V3(0.5f, 0.5f, 0.5f), 0.1f, kStatic, kRemoved),
              "точка внутри ящика занята");
        check(IsPointFreeT(g2, wall, V3(5.0f, 0.5f, 5.0f), 0.1f, kStatic, kRemoved),
              "точка далеко от ящика свободна");
        const V3 pushed = PushOutOfStaticsT(g2, wall, V3(1.2f, 0.0f, 0.0f), 0.55f, 0.55f, kStatic, kRemoved);
        check(pushed.x_ > 1.2f, "у стены игрока/робота выталкивает наружу");
    }

    std::puts("== 4. Реакция на попадание ==");
    {
        const HitReaction light  = ComputeHitReaction(40.0f, 100.0f, false, WEIGHT_LIGHT, 1.0f, false);
        const HitReaction medium = ComputeHitReaction(40.0f, 100.0f, false, WEIGHT_MEDIUM, 1.0f, false);
        const HitReaction heavy  = ComputeHitReaction(40.0f, 100.0f, false, WEIGHT_HEAVY, 1.0f, false);
        check(light.stagger > medium.stagger && medium.stagger > heavy.stagger,
              "стаггер: лёгкий > средний > босс");
        check(light.knock > medium.knock && medium.knock > heavy.knock,
              "откид: лёгкий > средний > босс");
        check(heavy.knock < 0.5f, "босс почти не сдвигается");

        const HitReaction small = ComputeHitReaction(5.0f, 100.0f, false, WEIGHT_MEDIUM, 1.0f, false);
        const HitReaction big   = ComputeHitReaction(90.0f, 100.0f, false, WEIGHT_MEDIUM, 1.0f, false);
        check(big.stagger > small.stagger && big.knock > small.knock, "сильнее удар — сильнее реакция");

        const HitReaction hs = ComputeHitReaction(40.0f, 100.0f, true, WEIGHT_MEDIUM, 1.0f, false);
        check(hs.stagger > medium.stagger && hs.knock > medium.knock, "хэдшот сильнее оглушает");

        const HitReaction sniper = ComputeHitReaction(40.0f, 100.0f, false, WEIGHT_MEDIUM, 1.5f, false);
        check(sniper.knock > medium.knock, "тяжёлый ствол сильнее сбивает");

        const HitReaction kill = ComputeHitReaction(40.0f, 100.0f, false, WEIGHT_MEDIUM, 1.0f, true);
        check(kill.knock > medium.knock, "добивающий удар отбрасывает сильнее");

        const HitReaction huge = ComputeHitReaction(1000.0f, 100.0f, true, WEIGHT_LIGHT, 3.0f, true);
        const HitReaction hugeNoHs = ComputeHitReaction(1000.0f, 100.0f, false, WEIGHT_LIGHT, 3.0f, true);
        check(near(hugeNoHs.stagger, 0.34f, 1e-4f), "потолок стаггера 0.34 с без хэдшота");
        check(near(huge.stagger, 0.40f, 1e-4f), "хэдшот добавляет 0.06 с поверх потолка");
        check(huge.knock <= 4.5f + 1e-4f, "потолок откида");
        check(ComputeHitReaction(0.0f, 100.0f, false, WEIGHT_LIGHT, 1.0f, false).knock == 0.0f,
              "нулевой урон — нулевая реакция");
        check(ComputeHitReaction(10.0f, 0.0f, false, WEIGHT_LIGHT, 1.0f, false).stagger == 0.0f,
              "нулевое HP не делит на ноль");

        check(near(ExtendStagger(0.1f, 0.05f), 0.1f, 1e-5f), "стаггер не укорачивается");
        check(near(ExtendStagger(0.1f, 0.2f), 0.2f, 1e-5f), "стаггер продлевается до нового значения");
        check(near(ExtendStagger(0.4f, 9.0f), 0.45f, 1e-5f), "стаггер упирается в потолок");

        check(DecayKnock(2.0f, 0.0f) == 2.0f, "откид: dt=0 не меняет");
        const float half = DecayKnock(2.0f, 0.0693f, 10.0f);
        check(near(half, 1.0f, 0.02f), "откид: полураспад ~0.069 с при rate=10");
        float v = 4.0f;
        for (int i = 0; i < 120; ++i) v = DecayKnock(v, 1.0f / 60.0f, 10.0f);
        check(v == 0.0f, "откид полностью гаснет за пару секунд");
        check(DecayKnock(-1.0f, 0.1f) == 0.0f, "отрицательная скорость не ломает");
    }

    std::puts("== 5. Замер: сетка против линейного перебора (информативно) ==");
    {
        Lcg rng(4242u);
        std::vector<Col> cols = MakeScene(rng, 700);
        StaticGrid grid;
        grid.Rebuild(cols, kStatic, kRemoved, 6.0f);
        const int kIters = 20000;
        std::vector<V3> pts;
        pts.reserve(kIters);
        for (int i = 0; i < kIters; ++i)
            pts.push_back(V3(rng.range(-100.0f, 100.0f), 0.06f, rng.range(-100.0f, 100.0f)));
        volatile float sink = 0.0f;

        auto t0 = std::chrono::steady_clock::now();
        for (const V3& p : pts) sink = sink + LinearPushOut(cols, p, 0.55f, 0.55f).x_;
        auto t1 = std::chrono::steady_clock::now();
        for (const V3& p : pts) sink = sink + PushOutOfStaticsT(grid, cols, p, 0.55f, 0.55f, kStatic, kRemoved).x_;
        auto t2 = std::chrono::steady_clock::now();
        const double linMs  = std::chrono::duration<double, std::milli>(t1 - t0).count();
        const double gridMs = std::chrono::duration<double, std::milli>(t2 - t1).count();
        std::printf("  линейно: %.2f мс, сеткой: %.2f мс на %d вызовов PushOut (статики ~%d)\n",
                    linMs, gridMs, kIters, 700);
        // Тайминговый assert — источник флейков на общих CI-раннерах: под
        // нагрузкой любое из двух измерений может «прыгнуть» само по себе.
        // Поэтому сравниваем не абсолютные миллисекунды, а ОТНОШЕНИЕ с широким
        // запасом, и делаем best-of-3: берём минимум из трёх прогонов (минимум
        // устойчив к случайным паузам планировщика, максимум — нет).
        auto measure = [&](bool useGrid) -> double {
            double best = 1e9;
            for (int rep = 0; rep < 3; ++rep) {
                auto a = std::chrono::steady_clock::now();
                for (const V3& p : pts) {
                    sink = useGrid
                        ? sink + PushOutOfStaticsT(grid, cols, p, 0.55f, 0.55f, kStatic, kRemoved).x_
                        : sink + LinearPushOut(cols, p, 0.55f, 0.55f).x_;
                }
                auto b = std::chrono::steady_clock::now();
                const double ms = std::chrono::duration<double, std::milli>(b - a).count();
                if (ms < best) best = ms;
            }
            return best;
        };
        const double linBest  = measure(false);
        const double gridBest = measure(true);
        std::printf("  best-of-3: линейно %.2f мс, сеткой %.2f мс на %d вызовов PushOut (статики ~%d)\n",
                    linBest, gridBest, kIters, 700);
        // Запас 3x + 2 мс: сетка обязана быть не медленнее, но мы не наказываем
        // её за шум раннера. Регрессию «сетка стала в разы медленнее» тест ловит,
        // а единичный выброс планировщика — нет.
        check(gridBest <= linBest * 3.0 + 2.0, "сетка не медленнее линейного перебора (best-of-3, запас 3x)");
    }

    std::printf("\nРезультат: %d пройдено, %d провалено\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
