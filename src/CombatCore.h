#pragma once
// ============================================================================
// CombatCore.h — боевое ядро без зависимости от Urho3D (тестируется отдельно).
//
// Два блока:
//
// 1) StaticGrid — равномерная сетка (XZ) по статическим коллайдерам уровня.
//    Раньше PushOutOfObstacles() и IsPointFree() перебирали ВЕСЬ реестр
//    коллайдеров (несколько сотен AABB) на каждый запрос, а каждый робот
//    делает 4 таких запроса за кадр. Сетка отдаёт только кандидатов рядом с
//    точкой/лучом; результат совпадает с линейным перебором (см. тест).
//
// 2) Реакция на попадание: оглушение (стаггер) и откид врага по направлению
//    выстрела. Оглушённый враг прерывает очередь, выпад и контактную атаку,
//    а тяжёлые стволы и боссы почти не сдвигаются. Формулы — чистые функции.
// ============================================================================

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "LitePhysics.h"

namespace Combat {

// ── 1. Пространственная сетка статики ───────────────────────────────────────

struct Box2 {
    float minX, minZ, maxX, maxZ;
};

class StaticGrid {
public:
    // Пересобирает сетку по всем коллайдерам с заданным тегом (статика).
    // cols — контейнер с operator[] и size()/Size(); хранит индексы в cols.
    template <typename Cols>
    void Rebuild(const Cols& cols, int staticTag, int removedTag, float cellSize) {
        ids_.clear();
        std::vector<Box2> boxes;
        const unsigned count = CountOf(cols);
        maxHalf_ = 0.0f;
        for (unsigned i = 0; i < count; ++i) {
            const auto& c = cols[i];
            if (c.tag != staticTag || c.tag == removedTag) continue;
            Box2 b = BoundsXZ(c);
            ids_.push_back((int)i);
            boxes.push_back(b);
            maxHalf_ = std::max(maxHalf_, 0.5f * std::max(b.maxX - b.minX, b.maxZ - b.minZ));
        }

        cell_ = cellSize > 0.5f ? cellSize : 4.0f;
        cells_.clear();
        nx_ = nz_ = 0;
        if (boxes.empty()) { boxes_.clear(); ready_ = true; return; }

        float minX = boxes[0].minX, minZ = boxes[0].minZ;
        float maxX = boxes[0].maxX, maxZ = boxes[0].maxZ;
        for (const Box2& b : boxes) {
            minX = std::min(minX, b.minX); minZ = std::min(minZ, b.minZ);
            maxX = std::max(maxX, b.maxX); maxZ = std::max(maxZ, b.maxZ);
        }
        ox_ = minX; oz_ = minZ;
        // Потолок на число ячеек: мир не должен раздувать память сетки.
        nx_ = std::min(kMaxCells, (int)std::floor((maxX - ox_) / cell_) + 1);
        nz_ = std::min(kMaxCells, (int)std::floor((maxZ - oz_) / cell_) + 1);
        nx_ = std::max(nx_, 1);
        nz_ = std::max(nz_, 1);
        cells_.assign((size_t)nx_ * (size_t)nz_, std::vector<int>());

        // Элемент кладём во все ячейки, которые покрывает его XZ-бокс.
        for (size_t k = 0; k < boxes.size(); ++k) {
            int x0, z0, x1, z1;
            CellRange(boxes[k], x0, z0, x1, z1);
            for (int cz = z0; cz <= z1; ++cz)
                for (int cx = x0; cx <= x1; ++cx)
                    cells_[(size_t)cz * (size_t)nx_ + (size_t)cx].push_back((int)k);
        }
        // Элементы храним по позиции k; при запросе переводим в индекс cols.
        boxes_ = std::move(boxes);
        ready_ = true;
    }

    bool IsReady() const { return ready_; }
    void Invalidate() { ready_ = false; }
    float MaxHalfXZ() const { return maxHalf_; }

    // Вызывает fn(colsIndex) для каждого статического элемента, чей XZ-бокс
    // пересекает q. Каждый элемент вызывается ровно один раз (без дубликатов):
    // он обрабатывается только в «первой» своей ячейке внутри запроса.
    template <typename Fn>
    void ForEachCandidate(const Box2& q, Fn&& fn) const {
        if (ids_.empty()) return;
        int qx0, qz0, qx1, qz1;
        CellRange(q, qx0, qz0, qx1, qz1);
        for (int cz = qz0; cz <= qz1; ++cz) {
            for (int cx = qx0; cx <= qx1; ++cx) {
                const auto& bucket = cells_[(size_t)cz * (size_t)nx_ + (size_t)cx];
                for (int k : bucket) {
                    int bx0, bz0, bx1, bz1;
                    CellRange(boxes_[(size_t)k], bx0, bz0, bx1, bz1);
                    // Первая общая ячейка элемента и запроса — единственная, где его считаем.
                    if (std::max(bx0, qx0) != cx || std::max(bz0, qz0) != cz) continue;
                    fn(ids_[(size_t)k]);
                }
            }
        }
    }

private:
    static constexpr int kMaxCells = 256;

    template <typename C>
    static auto CountOf(const C& c) -> decltype((unsigned)c.size()) { return (unsigned)c.size(); }
    template <typename C>
    static auto CountOf(const C& c) -> decltype((unsigned)c.Size()) { return (unsigned)c.Size(); }

    template <typename Col>
    static Box2 BoundsXZ(const Col& c) {
        const float hx = c.half.x_;
        const float hz = c.sphere ? c.half.x_ : c.half.z_;
        return Box2{ c.center.x_ - hx, c.center.z_ - hz, c.center.x_ + hx, c.center.z_ + hz };
    }

    int CellX(float x) const {
        int v = (int)std::floor((x - ox_) / cell_);
        return std::min(std::max(v, 0), nx_ - 1);
    }
    int CellZ(float z) const {
        int v = (int)std::floor((z - oz_) / cell_);
        return std::min(std::max(v, 0), nz_ - 1);
    }
    void CellRange(const Box2& b, int& x0, int& z0, int& x1, int& z1) const {
        x0 = CellX(b.minX); z0 = CellZ(b.minZ);
        x1 = CellX(b.maxX); z1 = CellZ(b.maxZ);
    }

    std::vector<int> ids_;                    // индекс в контейнере коллайдеров
    std::vector<Box2> boxes_;                 // XZ-бокс элемента (по позиции k)
    std::vector<std::vector<int>> cells_;     // ячейка -> список k
    float ox_ = 0.0f, oz_ = 0.0f, cell_ = 4.0f;
    int nx_ = 0, nz_ = 0;
    float maxHalf_ = 0.0f;
    bool ready_ = false;
};

// Выталкивание из статики по горизонтали: 4 коротких луча, как раньше, но
// только по кандидатам из сетки. Результат идентичен линейному перебору.
template <typename Vec3, typename Cols>
Vec3 PushOutOfStaticsT(const StaticGrid& grid, const Cols& cols, const Vec3& pos,
                       float radius, float probeHeight, int staticTag, int removedTag) {
    const float R = radius + 0.1f;
    const Vec3 test(pos.x_, pos.y_ + probeHeight, pos.z_);
    const Box2 q{ pos.x_ - R, pos.z_ - R, pos.x_ + R, pos.z_ + R };
    const Vec3 dirs[4] = { Vec3(1, 0, 0), Vec3(-1, 0, 0), Vec3(0, 0, 1), Vec3(0, 0, -1) };
    Vec3 push(0.0f, 0.0f, 0.0f);
    for (int i = 0; i < 4; ++i) {
        float best = R;
        bool hit = false;
        grid.ForEachCandidate(q, [&](int ci) {
            const auto& c = cols[(unsigned)ci];
            if (c.tag != staticTag || c.tag == removedTag) return;
            const float t = c.sphere ? Lite::RaySphereT(test, dirs[i], c.center, c.half.x_)
                                     : Lite::RayBoxT(test, dirs[i], c.center, c.half);
            if (t >= 0.0f && t < best) { best = t; hit = true; }
        });
        if (hit && best < R) push -= dirs[i] * (R - best);
    }
    return pos + push;
}

// Свободна ли точка для спавна: линейная проверка статики, но только по кандидатам.
template <typename Vec3, typename Cols>
bool IsPointFreeT(const StaticGrid& grid, const Cols& cols, const Vec3& p, float radius,
                  int staticTag, int removedTag) {
    const float reach = radius + grid.MaxHalfXZ();
    const Box2 q{ p.x_ - reach, p.z_ - reach, p.x_ + reach, p.z_ + reach };
    bool free = true;
    grid.ForEachCandidate(q, [&](int ci) {
        if (!free) return;
        const auto& c = cols[(unsigned)ci];
        if (c.tag != staticTag || c.tag == removedTag) return;
        const float dx = p.x_ - c.center.x_, dy = p.y_ - c.center.y_, dz = p.z_ - c.center.z_;
        if (c.sphere) {
            const float r = c.half.x_ + radius;
            if (dx * dx + dy * dy + dz * dz < r * r) free = false;
        } else if (std::fabs(dx) < c.half.x_ + radius &&
                   std::fabs(dy) < c.half.y_ + radius &&
                   std::fabs(dz) < c.half.z_ + radius) {
            free = false;
        }
    });
    return free;
}

// ── 2. Реакция на попадание ─────────────────────────────────────────────────

// Вес врага: насколько его сбивает с ног. LIGHT — курица-камикадзе/дрон,
// MEDIUM — обычные куры, HEAVY — босс (почти не сдвигается).
enum HitWeight : int { WEIGHT_LIGHT = 0, WEIGHT_MEDIUM = 1, WEIGHT_HEAVY = 2 };

inline float WeightStaggerScale(int weight) {
    switch (weight) {
    case WEIGHT_LIGHT:  return 1.00f;
    case WEIGHT_MEDIUM: return 0.60f;
    case WEIGHT_HEAVY:  return 0.22f;
    default:            return 0.60f;
    }
}

inline float WeightKnockScale(int weight) {
    switch (weight) {
    case WEIGHT_LIGHT:  return 1.00f;
    case WEIGHT_MEDIUM: return 0.55f;
    case WEIGHT_HEAVY:  return 0.18f;
    default:            return 0.55f;
    }
}

struct HitReaction {
    float stagger = 0.0f;   // сек оглушения (враг не атакует и стоит на месте)
    float knock   = 0.0f;   // начальная скорость откида, м/с (в сторону от стрелка)
};

// damage — итоговый урон удара, maxHp — максимум HP цели.
// weaponKnockMul — множитель класса оружия (тяжёлые стволы сильнее сбивают).
// lethal — последний удар: откид заметнее (курица разлетается).
inline HitReaction ComputeHitReaction(float damage, float maxHp, bool headshot,
                                      int weight, float weaponKnockMul, bool lethal) {
    HitReaction r;
    if (damage <= 0.0f || maxHp <= 0.0f) return r;
    const float frac = std::min(1.0f, std::max(0.0f, damage / maxHp));

    // Оглушение: от 0.08 с у царапины до 0.34 с у сильного удара (+0.06 с хэдшот).
    // Хэдшот добавляется ПОСЛЕ потолка: иначе сильный удар его полностью съедает.
    float stagger = std::min(0.08f + 0.9f * frac, 0.34f);
    if (headshot) stagger += 0.06f;
    r.stagger = stagger * WeightStaggerScale(weight);

    // Откид: ~0.9 м/с у царапины, до 3.2 м/с у мощного удара.
    float knock = 0.9f + 4.0f * frac;
    if (headshot) knock *= 1.15f;
    knock = std::min(knock, 3.2f) * WeightKnockScale(weight) * std::max(0.0f, weaponKnockMul);
    if (lethal) knock *= 1.6f;
    r.knock = std::min(knock, 4.5f);
    return r;
}

// Экспоненциальное затухание скорости откида (без рывков на больших dt).
inline float DecayKnock(float v, float dt, float rate = 10.0f) {
    if (v <= 0.0f) return 0.0f;
    if (dt <= 0.0f) return v;
    const float out = v * std::exp(-dt * rate);
    return out < 1e-3f ? 0.0f : out;
}

// Оглушение не копится бесконечно: новый удар только продлевает до потолка.
inline float ExtendStagger(float current, float add, float cap = 0.45f) {
    return std::min(cap, std::max(current, add));
}

} // namespace Combat
