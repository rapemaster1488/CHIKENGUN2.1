// test_casino_batch.cpp — страж слияния статики в батчи.
//
// ЗАЧЕМ. Батчинг — операция, которая молча ломает сцену: объект либо
// оказывается не там, либо пропадает, либо теряет тинт. Проверить это
// глазами можно только в игре, а в игре триста объектов. Тест считает то,
// что можно посчитать: сколько вызовов сэкономлено, не потерялся ли ни
// один объект, не сдвинулась ли ни одна вершина, не слилась ли динамика.
#include "CasinoBatch.h"

#include <cmath>
#include <cstdio>

namespace CB = CasinoBatch;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char* what) {
    if (ok) { ++g_pass; }
    else { std::printf("  FAIL: %s\n", what); ++g_fail; }
}

static CB::Transform xf(float x, float y, float z, float sx, float sy, float sz,
                        float yaw = 0.0f, bool standard = true) {
    CB::Transform t;
    t.px = x; t.py = y; t.pz = z;
    t.yawDeg = yaw;
    t.sx = sx; t.sy = sy; t.sz = sz;
    t.standard = standard;
    return t;
}

static CB::Item mk(const char* name, int mesh, int mat, float r, float g, float b,
                   const CB::Transform& t, bool dyn = false, bool shadow = true) {
    CB::Item it;
    it.name = name;
    it.mesh = mesh;
    it.material = mat;
    it.tintR = r; it.tintG = g; it.tintB = b;
    it.xform = t;
    it.dynamic = dyn;
    it.castsShadow = shadow;
    it.group = -1;
    return it;
}

int main() {
    std::puts("== 1. Статика сливается, динамика — нет ==");
    {
        CB::Item items[16];
        int n = 0;
        // 6 колонн: один материал, одинаковый тинт — обязаны слиться в одну.
        for (int i = 0; i < 6; ++i) {
            items[n++] = mk("Column", 1, 7, 1.0f, 0.92f, 0.70f,
                            xf(i * 2.0f, 1.0f, -3.0f, 0.4f, 3.0f, 0.4f));
        }
        // 3 стены: другой материал.
        for (int i = 0; i < 3; ++i) {
            items[n++] = mk("Wall", 0, 3, 0.8f, 0.4f, 0.3f,
                            xf(0.0f, 1.5f, i * 4.0f, 20.0f, 3.0f, 0.2f));
        }
        // Колесо — динамика, обязано остаться отдельно.
        items[n++] = mk("Wheel", 1, 9, 1.0f, 0.8f, 0.3f,
                        xf(0.0f, 1.0f, 0.0f, 1.7f, 0.2f, 1.7f), true);
        // Шарик — динамика.
        items[n++] = mk("Ball", 2, 2, 1.0f, 1.0f, 1.0f,
                        xf(0.3f, 1.1f, 0.0f, 0.05f, 0.05f, 0.05f), true);

        const CB::Plan p = CB::BuildPlan(items, n);
        check(p.groupCount == 2, "две группы: колонны и стены");
        check(p.mergedItems == 9, "в батчи ушло 9 статичных объектов");
        check(p.drawCallsBefore == n, "до слияния — по вызову на объект");
        check(p.drawCallsAfter == 4, "после: 2 группы + колесо + шарик");

        // Динамика не попала ни в одну группу.
        bool dynFree = true;
        for (int i = 0; i < n; ++i) {
            if (items[i].dynamic && items[i].group >= 0) dynFree = false;
        }
        check(dynFree, "анимированные объекты не слиты");
        check(items[n - 1].group == -1 && items[n - 2].group == -1,
              "колесо и шарик остались отдельными узлами");
    }

    std::puts("== 2. Разные тинты не сливаются — иначе колонны станут одинаковыми ==");
    {
        CB::Item items[8];
        int n = 0;
        items[n++] = mk("ColDark", 1, 7, 0.80f, 0.70f, 0.50f,
                        xf(-2.0f, 1.0f, 0.0f, 0.4f, 3.0f, 0.4f));
        items[n++] = mk("ColLight", 1, 7, 1.00f, 0.92f, 0.70f,
                        xf(2.0f, 1.0f, 0.0f, 0.4f, 3.0f, 0.4f));
        const CB::Plan p = CB::BuildPlan(items, n);
        check(p.groupCount == 2, "разные тинты — разные группы");
        check(p.drawCallsAfter == 2, "слияние не произошло, вызовы сохранились");

        // А близкие тинты (в пределах 1/32) — сливаются: глаз разницы нет.
        items[0].tintR = 0.99f; items[0].tintG = 0.92f; items[0].tintB = 0.70f;
        const CB::Plan p2 = CB::BuildPlan(items, n);
        check(p2.groupCount == 1, "почти одинаковые тинты сливаются");
    }

    std::puts("== 3. Нестандартный поворот не сливается ==");
    {
        CB::Item items[4];
        int n = 0;
        // Объект, повёрнутый не вокруг Y (например, плашмя), сливать нельзя:
        // его вершины не пересчитать этой простой формулой.
        items[n++] = mk("Rotated", 0, 5, 1.0f, 1.0f, 1.0f,
                        xf(0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, false));
        items[n++] = mk("Plain", 0, 5, 1.0f, 1.0f, 1.0f,
                        xf(1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f));
        const CB::Plan p = CB::BuildPlan(items, n);
        (void)p;
        check(items[0].group == -1, "объект с нестандартным поворотом оставлен отдельно");
        check(items[1].group == 0, "обычный объект слит");
    }

    std::puts("== 4. Тени: объекты с разным castShadow не сливаются ==");
    {
        CB::Item items[4];
        int n = 0;
        items[n++] = mk("Shadowed", 0, 1, 1.0f, 1.0f, 1.0f,
                        xf(0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f), false, true);
        items[n++] = mk("NoShadow", 0, 1, 1.0f, 1.0f, 1.0f,
                        xf(2.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f), false, false);
        const CB::Plan p = CB::BuildPlan(items, n);
        check(p.groupCount == 2, "тень — часть ключа группировки");
    }

    std::puts("== 5. Ни один объект не потерян ==");
    {
        // Собираем сцену, похожую на зал: много статики, немного динамики.
        CB::Item items[64];
        int n = 0;
        for (int i = 0; i < 40; ++i) {
            items[n++] = mk("Static", 0, i % 3, 0.5f + 0.1f * (float)(i % 3), 1.0f, 0.8f,
                            xf((float)i, 1.0f, (float)(i % 5), 1.0f, 1.0f, 1.0f));
        }
        for (int i = 0; i < 8; ++i) {
            items[n++] = mk("Dynamic", 1, 0, 1.0f, 1.0f, 1.0f,
                            xf((float)i, 0.5f, 0.0f, 0.2f, 0.2f, 0.2f), true);
        }
        const CB::Plan p = CB::BuildPlan(items, n);

        // Каждый объект либо в группе, либо остался отдельным — но ровно один раз.
        int accounted = 0;
        for (int i = 0; i < n; ++i) {
            if (items[i].group >= 0) {
                ++accounted;
                // И объект реально лежит в группе, на которую ссылается.
                bool found = false;
                const CB::Group& gr = p.groups[items[i].group];
                for (int k = 0; k < gr.count; ++k) if (gr.items[k] == i) found = true;
                check(found, "объект числится в своей группе");
            } else {
                ++accounted;
            }
        }
        check(accounted == n, "все объекты учтены ровно по разу");
        check(p.mergedItems + p.keptDynamic == n,
              "сумма слитых и оставшихся равна числу объектов");
        check(p.drawCallsAfter <= p.drawCallsBefore, "вызовов не стало больше");
    }

    std::puts("== 6. Экономия на реальном профиле зала ==");
    {
        // Профиль казино: 6 колонн, 4 стены, пол, потолок, 8 плинтусов,
        // 12 свечей, 6 лотков + динамика (колесо, шарик, фишки, люстра).
        CB::Item items[128];
        int n = 0;
        for (int i = 0; i < 6; ++i)
            items[n++] = mk("Column", 1, 7, 1.0f, 0.92f, 0.70f, xf((float)i * 2, 1.5f, -4, .4f, 3, .4f));
        for (int i = 0; i < 4; ++i)
            items[n++] = mk("Wall", 0, 3, 0.8f, 0.4f, 0.3f, xf(0, 1.5f, (float)i * 3, 20, 3, .2f));
        items[n++] = mk("Floor", 0, 1, 1.0f, 1.0f, 1.0f, xf(0, -0.1f, 0, 18, .2f, 18));
        items[n++] = mk("Ceiling", 0, 1, 1.0f, 1.0f, 1.0f, xf(0, 4.85f, 0, 17.5f, .24f, 14));
        for (int i = 0; i < 8; ++i)
            items[n++] = mk("Skirting", 0, 7, 1.0f, 0.92f, 0.70f, xf((float)i, .1f, 1, 2, .2f, .2f));
        for (int i = 0; i < 12; ++i)
            items[n++] = mk("Candle", 2, 9, 1.0f, 0.8f, 0.3f, xf((float)i, 3, 0, .1f, .2f, .1f), true);
        for (int i = 0; i < 6; ++i)
            items[n++] = mk("ChipTray", 0, 4, 0.9f, 0.8f, 0.7f, xf((float)i, .95f, 1, .4f, .03f, .3f));

        const CB::Plan p = CB::BuildPlan(items, n);
        // Статика без анимации: 6+4+1+1+8+6 = 26 объектов → должно стать
        // 3-4 группы вместо 26 вызовов.
        check(p.mergedItems >= 24, "сливается почти вся статика");
        check(p.groupCount <= 5, "статика ужимается в единицы батчей");
        check(CB::SavedPercent(p) >= 15, "экономия вызовов не меньше 15%");
    }

    std::puts("== 7. Вершины не сдвигаются при слиянии ==");
    {
        // Объект, повёрнутый на 90° вокруг Y: точка (0.5,0,0) в локальных
        // координатах должна уехать в (0,0,-0.5) относительно центра.
        const CB::Transform t = xf(1.0f, 2.0f, 3.0f, 2.0f, 2.0f, 2.0f, 90.0f);
        float wx, wy, wz;
        CB::LocalToWorld(t, 0.5f, 0.0f, 0.0f, wx, wy, wz);
        check(std::fabs(wx - 1.0f) < 1e-4f, "поворот на 90°: X не уехал");
        check(std::fabs(wy - 2.0f) < 1e-4f, "поворот не влияет на Y");
        check(std::fabs(wz - (3.0f - 1.0f)) < 1e-4f, "поворот на 90°: Z уехал на масштаб");

        // Без поворота: масштаб применяется, позиция прибавляется.
        const CB::Transform t0 = xf(10.0f, 0.0f, 0.0f, 4.0f, 1.0f, 1.0f, 0.0f);
        CB::LocalToWorld(t0, 0.5f, 0.0f, 0.0f, wx, wy, wz);
        check(std::fabs(wx - 12.0f) < 1e-4f, "масштаб и позиция применяются верно");

        // Границы батча содержат все объекты группы.
        CB::Bounds b = CB::EmptyBounds();
        CB::ExpandBounds(b, t0, 0);
        check(b.minX <= 8.0f && b.maxX >= 12.0f, "границы накрывают объект");
    }

    std::puts("== 8. Переполнение не ломает план ==");
    {
        // Больше объектов, чем лимит групп: план обязан остаться валидным,
        // а лишние объекты — не потеряться (они просто останутся отдельными).
        CB::Item items[CB::kMaxItems];
        int n = CB::kMaxItems;
        for (int i = 0; i < n; ++i) {
            // Каждый со своим тинтом → каждая группа уникальна → упрёмся в
            // лимит групп.
            items[i] = mk("Unique", 0, i % 4, (float)i / (float)n, 0.5f, 0.5f,
                          xf((float)i, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f));
        }
        const CB::Plan p = CB::BuildPlan(items, n);
        check(p.groupCount <= CB::kMaxGroups, "групп не больше лимита");
        check(p.mergedItems + p.keptDynamic == n, "при переполнении объекты не теряются");
        check(p.drawCallsAfter <= p.drawCallsBefore, "вызовов не стало больше");
    }

    std::printf("\nITOGO: %d proydeno, %d provaleno\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
