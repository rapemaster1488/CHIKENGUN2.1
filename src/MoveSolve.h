#pragma once
// ============================================================================
// MoveSolve.h — разрешение коллизий игрока (капсула против AABB-мира).
//
// ЗАЧЕМ. Раньше столкновения решались четырьмя горизонтальными лучами из
// точки на высоте 0.4 м и Clamp'ом по границам карты. У такого подхода три
// дырки, и все три игрок уже находил:
//
//   1. ЗАСТРЯЛ В СТЕНЕ. Если центр игрока оказался ВНУТРИ бокса, все четыре
//      луча сразу попадают «изнутри» и выталкивают в противоположные стороны —
//      сумма ≈ ноль. Игрок остаётся в стене навсегда. Именно это случилось
//      после прыжка с батута: батут подбрасывает на 14.6 м/с, игрок уходит
//      вверх и, падая, входит в стену сверху (горизонтальные лучи на высоте
//      0.4 м этого не видят, потому что они не знают про перекрытие по Y).
//
//   2. ПРОЛЕТ СКВОЗЬ СТЕНУ. Смещение за кадр = v*dt. При 14.6 м/с и лаге
//      dt=0.1 с это 1.46 м за кадр, а стена — 2 м толщиной, но её половинный
//      размер 1 м: дискретная проверка «конечная точка вне стены» говорит
//      «всё хорошо». Нужен sweep по всему пути.
//
//   3. ЛИПКИЕ УГЛЫ. Выталкивание по каждой оси независимо даёт «упор в угол»:
//      игрок застревает на стыке двух стен вместо скольжения вдоль них.
//
// ЧТО ЗДЕСЬ. Чистая математика без Urho3D, поэтому поведение проверяется
// тестом (tests/test_move_solve.cpp), а не глазами в игре:
//
//   * ResolveOverlaps  — выталкивает капсулу из всех перекрытых боксов по
//                        МИНИМАЛЬНОЙ оси (кратчайший выход), причём для
//                        перекрытия по Y порог считается строже: вылезти
//                        вверх из пола — нормально, а «вылезти» вверх из
//                        стены, телепортировавшись на её крышу, — нет.
//   * Sweep            — движение с выбором оси: пробуем полный вектор, если
//                        нельзя — только X, потом только Z. Это и есть
//                        скольжение вдоль стен без залипания в углах.
//   * Unstuck         — аварийный выход, когда игрок всё-таки оказался внутри
//                        геометрии: если рядом нет свободного места по
//                        минимальной оси, ищет выход наружу к ближайшей
//                        открытой точке (вплоть до центра арены).
//
// ЕДИНИЦЫ. Все размеры в метрах, как в сцене. half — полуразмеры AABB.
// ============================================================================

#include <cmath>

namespace MoveSolve {

template <typename Vec3>
inline float Len2(const Vec3& v) { return v.x_ * v.x_ + v.y_ * v.y_ + v.z_ * v.z_; }

template <typename Vec3>
struct BoxT {
    Vec3 center;
    Vec3 half;
};

// Куда выталкивать перекрытую капсулу. Порядок — по «дешевизне» выхода.
enum class Push { None, X, Z, Up, Down };

// ---------------------------------------------------------------------------
// Насколько глубоко капсула (центр p, радиус r, высота h) сидит в боксе b.
// Возвращает true, если перекрытие есть, и заполняет глубины по осям.
// ---------------------------------------------------------------------------
template <typename Vec3>
inline bool Overlap(const Vec3& p, float r, float h, const BoxT<Vec3>& b,
                    float& depthX, float& depthZ, float& depthUp, float& depthDown) {
    // Капсула здесь — вертикальный цилиндр: по горизонтали радиус r, по
    // вертикали от p.y до p.y + h.
    const float dx = p.x_ - b.center.x_;
    const float dz = p.z_ - b.center.z_;
    // Горизонтальное перекрытие круга и прямоугольника.
    const float overlapX = (b.half.x_ + r) - std::fabs(dx);
    const float overlapZ = (b.half.z_ + r) - std::fabs(dz);
    if (overlapX <= 0.0f || overlapZ <= 0.0f) return false;

    // Вертикальное перекрытие диапазонов [p.y, p.y+h] и [cy-hy, cy+hy].
    const float boxBottom = b.center.y_ - b.half.y_;
    const float boxTop = b.center.y_ + b.half.y_;
    const float capBottom = p.y_;
    const float capTop = p.y_ + h;
    if (capTop <= boxBottom || capBottom >= boxTop) return false;

    // Угловая проверка: круг против прямоугольника. Если ближайшая точка
    // прямоугольника дальше радиуса — это промах по диагонали, и выталкивать
    // по оси нельзя (иначе игрок «прилипнет» к углу бокса на пустом месте).
    const float qx = std::fmax(std::fabs(dx) - b.half.x_, 0.0f);
    const float qz = std::fmax(std::fabs(dz) - b.half.z_, 0.0f);
    if (qx * qx + qz * qz >= r * r) return false;

    depthX = overlapX;                       // выход вбок по X (влево/вправо)
    depthZ = overlapZ;                       // выход вбок по Z (вперёд/назад)
    // Чтобы ВСТАТЬ НА крышку, ступни надо поднять до boxTop: подъём =
    // boxTop - p.y. Чтобы ПРОВАЛИТЬСЯ ПОД бокс, голова должна уйти ниже
    // boxBottom: спуск = (p.y + h) - boxBottom. Первая версия путала эти
    // две величины местами — тест поймал сразу (игрок «проваливался» под
    // ящик вместо того, чтобы вставать на него).
    depthUp = boxTop - capBottom;
    depthDown = capTop - boxBottom;
    return true;
}

// ---------------------------------------------------------------------------
// Выталкивание из всех перекрытых боксов.
//
// Возвращает количество сделанных шагов (0 — нечего исправлять).
// Порог по Y намеренно строже (kVerticalBias): «вылезти наверх» из стены —
// это телепорт на её крышку, и он выглядит хуже, чем выезд вбок. Поэтому
// вверх/вниз выбирается только если разница существенная.
// ---------------------------------------------------------------------------
template <typename Vec3>
inline int ResolveOverlaps(Vec3& p, float r, float h,
                           const BoxT<Vec3>* boxes, int count,
                           float maxPenetration = 3.0f,
                           float kVerticalBias = 1.35f) {
    int steps = 0;
    for (int guard = 0; guard < 8; ++guard) {
        bool moved = false;
        for (int i = 0; i < count; ++i) {
            float dX = 0.0f, dZ = 0.0f, dUp = 0.0f, dDown = 0.0f;
            if (!Overlap(p, r, h, boxes[i], dX, dZ, dUp, dDown)) continue;

            // Минимальный выход по горизонтали: влево/вправо или вперёд/назад.
            const bool useX = (dX < dZ);
            const float horiz = useX ? dX : dZ;
            // Вертикальный выход тем «дороже», чем больше bias.
            const float upCost = dUp * kVerticalBias;
            const float downCost = dDown * kVerticalBias;

            if (horiz <= upCost && horiz <= downCost) {
                const float dir = useX ? ((p.x_ < boxes[i].center.x_) ? -1.0f : 1.0f)
                                       : ((p.z_ < boxes[i].center.z_) ? -1.0f : 1.0f);
                const float amount = std::fmin(horiz + 0.001f, maxPenetration);
                if (useX) p.x_ += dir * amount;
                else      p.z_ += dir * amount;
            } else if (upCost <= downCost) {
                // Наверх: ставим ступни на крышку бокса.
                p.y_ += std::fmin(dUp + 0.001f, maxPenetration);
            } else {
                // Вниз — крайний случай (игрок под мостом/балконом).
                p.y_ -= std::fmin(dDown + 0.001f, maxPenetration);
            }
            moved = true;
            ++steps;
        }
        if (!moved) break;
    }
    return steps;
}

// ---------------------------------------------------------------------------
// Движение с учётом стен: пробуем весь вектор, затем по одной оси.
//
// Это даёт «скольжение» вдоль стены: если полный вектор упирается, но
// компонента вдоль стены свободна — игрок едет вдоль неё, а не залипает.
// Для каждой оси делается sweep (несколько сэмплов по пути), поэтому на
// высокой скорости игрок не проскакивает сквозь тонкую стену.
// ---------------------------------------------------------------------------
struct MoveResult {
    bool blockedFull = false;    // полный вектор был занят
    bool slid = false;           // сработало скольжение по одной оси
    int  samples = 0;            // сколько сэмплов проверено
};

template <typename Vec3, typename BlockedFn>
inline MoveResult Sweep(Vec3& p, const Vec3& delta, float r, float h,
                        BlockedFn blocked, float maxStep = 0.25f) {
    MoveResult res;
    auto tryMove = [&](const Vec3& d) -> bool {
        const float len = std::sqrt(Len2(d));
        // Число сэмплов: не реже 0.25 м (иначе на 14.6 м/с проскочим стену).
        int n = (int)std::ceil(len / (maxStep > 0.0f ? maxStep : 0.25f));
        if (n < 1) n = 1;
        Vec3 cur = p;
        for (int i = 1; i <= n; ++i) {
            Vec3 probe(cur.x_ + d.x_ / (float)n,
                       cur.y_ + d.y_ / (float)n,
                       cur.z_ + d.z_ / (float)n);
            ++res.samples;                 // считаем ВСЕ проверенные точки
            if (blocked(probe, r, h)) return false;
            cur = probe;
        }
        p = cur;
        return true;
    };

    if (tryMove(delta)) return res;

    res.blockedFull = true;
    // По одной оси: сначала та, где смещение больше (обычно это основное
    // направление движения), потом вторая.
    const bool xFirst = std::fabs(delta.x_) >= std::fabs(delta.z_);
    Vec3 dxOnly(delta.x_, delta.y_, 0.0f);
    Vec3 dzOnly(0.0f, delta.y_, delta.z_);
    if (xFirst) {
        if (tryMove(dxOnly)) { res.slid = true; return res; }
        if (tryMove(dzOnly)) { res.slid = true; return res; }
    } else {
        if (tryMove(dzOnly)) { res.slid = true; return res; }
        if (tryMove(dxOnly)) { res.slid = true; return res; }
    }
    // Даже по одной оси не вышло (угол) — остаёмся на месте, но вертикаль
    // всё равно пробуем: падение не должно блокироваться стеной рядом.
    Vec3 fall(0.0f, delta.y_, 0.0f);
    if (tryMove(fall)) res.slid = true;
    return res;
}

// ---------------------------------------------------------------------------
// Аварийный выход, если игрок уже внутри геометрии и обычное выталкивание
// не помогло (застрял в углу двух стен, где сумма выталкиваний ≈ 0).
//
// Ищем свободную точку по расширяющемуся радиусу: сначала вверх (крышка),
// затем по горизонтали к ближайшей открытой точке. Возвращает true, если
// удалось найти выход, и переписывает p.
// ---------------------------------------------------------------------------
template <typename Vec3, typename BlockedFn>
inline bool Unstuck(Vec3& p, float r, float h, BlockedFn blocked,
                    const Vec3& fallbackCenter, float maxRadius = 12.0f) {
    // 1. Прямо вверх: если над игроком свободно — просто поднимаем.
    {
        Vec3 up(p.x_, p.y_ + 0.6f, p.z_);
        if (!blocked(up, r, h)) { p = up; return true; }
    }
    // 2. По расширяющемуся кругу: 16 направлений на 8 радиусов.
    for (int ring = 1; ring <= 8; ++ring) {
        const float dist = maxRadius * (float)ring / 8.0f;
        for (int i = 0; i < 16; ++i) {
            const float ang = (float)i / 16.0f * 2.0f * 3.14159265f;
            Vec3 cand(p.x_ + std::cos(ang) * dist, p.y_, p.z_ + std::sin(ang) * dist);
            if (!blocked(cand, r, h)) { p = cand; return true; }
        }
    }
    // 3. Последняя линия обороны: открытая точка в центре арены. Лучше
    //    «телепорт в центр», чем навсегда застрять внутри стены.
    if (!blocked(fallbackCenter, r, h)) { p = fallbackCenter; return true; }
    return false;
}

} // namespace MoveSolve
