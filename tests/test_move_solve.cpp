// test_move_solve.cpp — страж «игрок не застревает в стене».
//
// ЗАЧЕМ. Игрок прыгнул с батута, попал внутрь стены и не смог выйти. Причина
// не в одной опечатке, а в подходе: четыре горизонтальных луча не умеют
// выталкивать ИЗ перекрытия, а дискретная проверка конечной точки не видит
// пролёта сквозь стену на высокой скорости. Тест воспроизводит эти три
// сценария на чистой математике — без GPU и без движка.
#include "MoveSolve.h"

#include <cmath>
#include <cstdio>

namespace MS = MoveSolve;

static int g_pass = 0;
static int g_fail = 0;
static void check(bool ok, const char* what) {
    if (ok) { ++g_pass; }
    else { std::printf("  FAIL: %s\n", what); ++g_fail; }
}

// Тестовый «мир»: боксы + функция blocked для sweep.
struct V3 {
    float x_ = 0.0f, y_ = 0.0f, z_ = 0.0f;
    V3() = default;
    V3(float x, float y, float z) : x_(x), y_(y), z_(z) {}
};

struct World {
    const MS::BoxT<V3>* boxes = nullptr;
    int count = 0;

    bool blocked(V3 p, float r, float h) const {
        for (int i = 0; i < count; ++i) {
            float a = 0, b = 0, c = 0, d = 0;
            if (MS::Overlap(p, r, h, boxes[i], a, b, c, d)) return true;
        }
        return false;
    }
    int resolve(V3& p, float r, float h) const {
        return MS::ResolveOverlaps(p, r, h, boxes, count);
    }
};

static const float kR = 0.35f;   // радиус игрока
static const float kH = 1.7f;    // высота

int main() {
    std::printf("== 1. Сценарий игрока: прыжок с батута в стену ==\n");
    {
        // Стена 2 м толщиной, 9.5 м высотой — как в сцене.
        MS::BoxT<V3> wall;
        wall.center = V3(0.0f, 4.75f, 0.0f);
        wall.half = V3(1.0f, 4.75f, 20.0f);
        World w;
        w.boxes = &wall;
        w.count = 1;

        // Игрок падает сверху и оказывается ПО ВЕРТИКАЛИ внутри стены:
        // центр по X = 0.4 (внутри половины 1.0), ступни на 6.0 м.
        V3 p(0.4f, 6.0f, 0.0f);
        float dX = 0, dZ = 0, dUp = 0, dDown = 0;
        check(MS::Overlap(p, kR, kH, wall, dX, dZ, dUp, dDown),
              "перекрытие со стеной распознаётся (раньше лучи на 0.4 м его не видели)");

        const int steps = w.resolve(p, kR, kH);
        check(steps > 0, "выталкивание срабатывает");
        check(!w.blocked(p, kR, kH), "после выталкивания игрок ВНЕ стены");
        // Выход вбок дешевле, чем телепорт на 9.5-метровую крышку.
        check(p.x_ < -1.0f - kR + 0.05f || p.x_ > 1.0f + kR - 0.05f,
              "вытолкнуло вбок, а не на крышку стены");
        check(std::fabs(p.y_ - 6.0f) < 0.01f, "высота не подскочила на крышку");
    }

    std::printf("== 2. Быстрый пролёт сквозь стену (туннелирование) ==\n");
    {
        MS::BoxT<V3> wall;
        wall.center = V3(5.0f, 1.5f, 0.0f);
        wall.half = V3(0.5f, 1.5f, 10.0f);
        World w;
        w.boxes = &wall;
        w.count = 1;

        // Игрок бежит со скоростью 14.6 м/с, кадр 0.1 с => 1.46 м за кадр,
        // а стена — 1 м по X. Старая проверка «конечная точка свободна»
        // пропускала такое насквозь.
        V3 p(3.0f, 0.0f, 0.0f);
        const V3 delta(2.4f, 0.0f, 0.0f);
        auto blockedFn = [&](V3 q, float r, float h) { return w.blocked(q, r, h); };
        const MS::MoveResult res = MS::Sweep(p, delta, kR, kH, blockedFn);
        check(res.blockedFull, "полный вектор упёрся в стену");
        check(p.x_ < 5.0f - 0.5f, "игрок остался ПЕРЕД стеной, а не за ней");
        check(!w.blocked(p, kR, kH), "и не оказался внутри");
        // Показываем, ПОЧЕМУ нужен sweep: наивная проверка одной конечной
        // точки поставила бы игрока внутрь стены.
        V3 naive(3.0f + 2.4f, 0.0f, 0.0f);
        check(w.blocked(naive, kR, kH),
              "наивная проверка конечной точки дала бы игрока ВНУТРИ стены");
        // Пролёт 2.4 м при шаге 0.25 — минимум 4 проверенные точки до удара.
        check(res.samples >= 4, "путь проверяется сэмплами, а не одной точкой");
    }

    std::printf("== 3. Скольжение вдоль стены вместо залипания ==\n");
    {
        MS::BoxT<V3> wall;
        wall.center = V3(3.0f, 2.0f, 0.0f);
        wall.half = V3(0.5f, 2.0f, 30.0f);
        World w;
        w.boxes = &wall;
        w.count = 1;

        // Игрок упирается в стену и одновременно хочет идти вдоль неё.
        V3 p(2.0f, 0.0f, 0.0f);
        const V3 delta(0.6f, 0.0f, 1.2f);   // вперёд и вдоль
        auto blockedFn = [&](V3 q, float r, float h) { return w.blocked(q, r, h); };
        const MS::MoveResult res = MS::Sweep(p, delta, kR, kH, blockedFn);
        check(res.blockedFull, "сквозь стену не пустило");
        check(res.slid, "включилось скольжение по одной оси");
        check(std::fabs(p.z_ - 1.2f) < 0.05f, "вдоль стены игрок проехал полностью");
        check(p.x_ < 2.5f - kR + 0.05f, "и не влез в стену");
    }

    std::printf("== 4. Угол двух стен: игрок не застревает ==\n");
    {
        // Классический угол: две стены под 90°, игрок вдавлен в него.
        MS::BoxT<V3> walls[2];
        walls[0].center = V3(2.0f, 2.0f, 0.0f);
        walls[0].half = V3(0.5f, 2.0f, 10.0f);
        walls[1].center = V3(0.0f, 2.0f, 2.0f);
        walls[1].half = V3(10.0f, 2.0f, 0.5f);
        World w;
        w.boxes = walls;
        w.count = 2;

        V3 p(1.7f, 0.0f, 1.7f);   // сидит в углу, частично в обеих стенах
        const int steps = w.resolve(p, kR, kH);
        check(steps > 0, "угол разрешается");
        check(!w.blocked(p, kR, kH), "игрок вытолкнут из обеих стен");
    }

    std::printf("== 5. Аварийный выход, если выталкивание не помогло ==\n");
    {
        // Замурован со всех сторон: никакая минимальная ось не даёт выхода.
        MS::BoxT<V3> room[4];
        room[0].center = V3(1.5f, 2.0f, 0.0f);  room[0].half = V3(0.5f, 2.0f, 3.0f);
        room[1].center = V3(-1.5f, 2.0f, 0.0f); room[1].half = V3(0.5f, 2.0f, 3.0f);
        room[2].center = V3(0.0f, 2.0f, 1.5f);  room[2].half = V3(3.0f, 2.0f, 0.5f);
        room[3].center = V3(0.0f, 2.0f, -1.5f); room[3].half = V3(3.0f, 2.0f, 0.5f);
        World w;
        w.boxes = room;
        w.count = 4;

        V3 p(0.0f, 0.0f, 0.0f);       // в центре замурованной коробки
        auto blockedFn = [&](V3 q, float r, float h) { return w.blocked(q, r, h); };
        const V3 fallback(0.0f, 30.0f, 0.0f);   // «открытая точка» высоко над всем
        const bool freed = MS::Unstuck(p, kR, kH, blockedFn, fallback, 12.0f);
        check(freed, "аварийный выход найден");
        check(!w.blocked(p, kR, kH), "после выхода игрок свободен");
    }

    std::printf("== 6. Свободное движение не ломается ==\n");
    {
        MS::BoxT<V3> wall;
        wall.center = V3(50.0f, 2.0f, 0.0f);
        wall.half = V3(1.0f, 2.0f, 1.0f);
        World w;
        w.boxes = &wall;
        w.count = 1;

        V3 p(0.0f, 0.0f, 0.0f);
        const V3 delta(1.0f, 0.0f, 1.0f);
        auto blockedFn = [&](V3 q, float r, float h) { return w.blocked(q, r, h); };
        const MS::MoveResult res = MS::Sweep(p, delta, kR, kH, blockedFn);
        check(!res.blockedFull, "на пустом месте ничего не блокируется");
        check(std::fabs(p.x_ - 1.0f) < 1e-4f && std::fabs(p.z_ - 1.0f) < 1e-4f,
              "смещение применено ровно, без потерь");
        check(res.samples >= 1, "сэмплы считаются");

        // Нулевое смещение не должно ничего ломать.
        V3 q(0.0f, 0.0f, 0.0f);
        MS::Sweep(q, V3(0.0f, 0.0f, 0.0f), kR, kH, blockedFn);
        check(std::fabs(q.x_) < 1e-6f && std::fabs(q.y_) < 1e-6f, "нулевой шаг безопасен");
    }

    std::printf("== 7. Приземление на крышку бокса (а не падение внутрь) ==\n");
    {
        // Ящик 2x2x2. Игрок падает на него сверху: должен встать на крышку.
        MS::BoxT<V3> crate;
        crate.center = V3(0.0f, 1.0f, 0.0f);
        crate.half = V3(1.0f, 1.0f, 1.0f);
        World w;
        w.boxes = &crate;
        w.count = 1;

        V3 p(0.0f, 1.6f, 0.0f);   // ступни чуть ниже крышки (2.0) — перекрытие
        const int steps = w.resolve(p, kR, kH);
        check(steps > 0, "перекрытие с ящиком найдено");
        check(std::fabs(p.y_ - 2.0f) < 0.02f, "игрок поднят НА крышку ящика");
        check(!w.blocked(p, kR, kH), "и перекрытия больше нет");
    }

    std::printf("== 8. Диагональный промах у самого угла бокса ==\n");
    {
        // Игрок проходит по диагонали мимо угла, дистанция больше радиуса:
        // это не перекрытие, и выталкивать его нельзя (иначе «прилипание»
        // к пустому углу — то, из-за чего игрок чувствует фантомные стены).
        MS::BoxT<V3> box;
        box.center = V3(0.0f, 1.0f, 0.0f);
        box.half = V3(1.0f, 1.0f, 1.0f);
        V3 p(1.0f + 0.30f, 0.0f, 1.0f + 0.30f);   // dist ≈ 0.42 > r=0.35
        float dX = 0, dZ = 0, dUp = 0, dDown = 0;
        check(!MS::Overlap(p, kR, kH, box, dX, dZ, dUp, dDown),
              "касание угла по диагонали не считается перекрытием");
        // Ближе — уже перекрытие.
        V3 q(1.0f + 0.10f, 0.0f, 1.0f + 0.10f);   // dist ≈ 0.14 < r
        check(MS::Overlap(q, kR, kH, box, dX, dZ, dUp, dDown),
              "а реальное касание — считается");
    }

    std::printf("== 9. Регресс: крышка бокса не превращается в пол ==\n");
    {
        // Ящик 2x2x2, стоящий на земле. Игрок стоит НА нём: перекрытия нет.
        MS::BoxT<V3> crate;
        crate.center = V3(0.0f, 1.0f, 0.0f);
        crate.half = V3(1.0f, 1.0f, 1.0f);
        V3 p(0.0f, 2.0f, 0.0f);       // ступни ровно на крышке
        float dX = 0, dZ = 0, dUp = 0, dDown = 0;
        check(!MS::Overlap(p, kR, kH, crate, dX, dZ, dUp, dDown),
              "стоять на ящике — это не перекрытие");

        // А если ступни чуть ниже крышки (провалился на 5 см) — выталкивание
        // обязано поднять НА крышку, а не «уронить» ещё глубже.
        V3 q(0.0f, 1.95f, 0.0f);
        World w;
        w.boxes = &crate;
        w.count = 1;
        w.resolve(q, kR, kH);
        check(q.y_ > 1.99f, "игрок поднят на крышку, а не провален вниз");
    }

    std::printf("== 10. Скорость батута: 14.6 м/с при 30 FPS ==\n");
    {
        // 14.6 м/с * 0.033 с = 0.48 м за кадр. Стена 2 м, половинный размер 1 м:
        // при шаге 0.15 м на пути минимум 3 проверки внутри стены — не проскочит.
        MS::BoxT<V3> wall;
        wall.center = V3(0.0f, 5.0f, 0.0f);
        wall.half = V3(1.0f, 5.0f, 30.0f);
        World w;
        w.boxes = &wall;
        w.count = 1;
        V3 p(-2.0f, 0.0f, 0.0f);
        const V3 delta(0.48f * 6.0f, 0.0f, 0.0f);   // 6 кадров подряд = 2.88 м
        auto blockedFn = [&](V3 q, float r, float h) { return w.blocked(q, r, h); };
        MS::MoveResult res;
        for (int frame = 0; frame < 6; ++frame) {
            res = MS::Sweep(p, V3(0.48f, 0.0f, 0.0f), kR, kH, blockedFn);
            if (res.blockedFull) break;
        }
        check(!w.blocked(p, kR, kH), "за 6 кадров игрок не оказался внутри стены");
        check(p.x_ < -1.0f - kR + 0.1f, "и остался перед ней");
        check(res.samples > 0, "sweep реально работал");
    }

    std::printf("\nITOGO: %d proydeno, %d provaleno\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
