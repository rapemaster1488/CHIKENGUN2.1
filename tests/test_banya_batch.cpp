// test_banya_batch.cpp — страж слияния статики в парной.
//
// ЗАЧЕМ. Батч — операция, которая молча ломает сцену: объект либо пропадает,
// либо сливается с чужим материалом и теряет текстуру, либо запекается в меш
// и перестаёт двигаться (дверь, ковш). Проверить это глазами можно только в
// игре, поэтому тест считает то, что считается: сколько вызовов реально
// сняли, не попала ли в батч динамика, не слиплись ли разные материалы.
#include "BanyaSim.h"

#include <cstdio>

static int g_pass = 0;
static int g_fail = 0;
static void check(bool ok, const char* what) {
    if (ok) { ++g_pass; }
    else { std::printf("  FAIL: %s\n", what); ++g_fail; }
}

int main() {
    std::printf("== 1. Слияние снимает вызовы, а не делает вид ==\n");
    {
        Banya::BanyaMergeItem items[] = {
            {"floor",   0, false, false}, {"floor",   0, false, false},
            {"floor",   0, false, false}, {"floor",   0, false, false},
            {"lamella", 0, true,  false}, {"lamella", 0, true,  false},
            {"lamella", 0, true,  false}, {"lamella", 0, true,  false},
            {"lamella", 0, true,  false}, {"lamella", 0, true,  false},
            {"lamella", 0, true,  false}, {"lamella", 0, true,  false},
            {"lamella", 0, true,  false}, {"lamella", 0, true,  false},
            {"lamella", 0, true,  false}, {"bearer",  0, true,  false},
            {"bearer",  0, true,  false}, {"bearer",  0, true,  false},
        };
        const int n = (int)(sizeof(items) / sizeof(items[0]));
        const Banya::BanyaMergePlan plan = Banya::PlanBanyaMerge(items, n);
        check(plan.before == 18, "было 18 объектов");
        check(plan.groups == 2, "осталось 2 меша: доски без тени и доски с тенью");
        check(plan.merged == 18, "в батч ушли все 18");
        check(plan.kept == 0, "динамики в этом наборе нет");
        check(Banya::BanyaMergeSavedPercent(plan) >= 85,
              "экономия >= 85% вызовов (18 -> 2)");
    }

    std::printf("== 2. Динамика НИКОГДА не сливается ==\n");
    {
        Banya::BanyaMergeItem items[] = {
            {"door",    1, true, true},
            {"ladle",   1, true, true},
            {"venik",   1, true, true},
            {"rooster", 1, true, true},
            {"lamella", 0, true, false},
            {"lamella", 0, true, false},
        };
        const Banya::BanyaMergePlan plan = Banya::PlanBanyaMerge(items, 6);
        check(plan.kept == 4, "дверь, ковш, веник и Кочет остались отдельными");
        check(plan.groups == 5, "4 динамических вызова + 1 статический меш");
        check(plan.merged == 2, "в батч ушли только две ламели");
    }

    std::printf("== 3. Разные материалы и тени не слипаются ==\n");
    {
        Banya::BanyaMergeItem items[] = {
            {"a", 0, true,  false}, {"b", 0, false, false},
            {"c", 1, true,  false}, {"d", 1, false, false},
            {"e", 2, true,  false},
        };
        const Banya::BanyaMergePlan plan = Banya::PlanBanyaMerge(items, 5);
        // Одинаковый материал с разным признаком тени — разные меши: иначе
        // доски, которые не давали тени, начали бы её давать (или наоборот),
        // и вид парной изменился бы на пиксель.
        check(plan.groups == 5, "5 уникальных пар (материал, тени) = 5 мешей");
    }

    std::printf("== 4. Вырожденные входы ==\n");
    {
        const Banya::BanyaMergePlan empty = Banya::PlanBanyaMerge(nullptr, 0);
        check(empty.before == 0 && empty.groups == 0, "пустой список не падает");
        check(Banya::BanyaMergeSavedPercent(empty) == 0, "процент для пустого = 0");

        Banya::BanyaMergeItem one[] = { {"solo", 7, true, false} };
        const Banya::BanyaMergePlan p1 = Banya::PlanBanyaMerge(one, 1);
        check(p1.groups == 1 && p1.merged == 1, "один объект — один меш, ничего не потеряно");
    }

    std::printf("== 5. Переполнение групп не теряет объекты ==\n");
    {
        // 40 разных материалов при лимите 32: лишние обязаны остаться
        // отдельными нодами, а не исчезнуть.
        Banya::BanyaMergeItem items[40];
        for (int i = 0; i < 40; ++i) {
            items[i].name = "x";
            items[i].material = i;
            items[i].castsShadow = true;
            items[i].dynamic = false;
        }
        const Banya::BanyaMergePlan plan = Banya::PlanBanyaMerge(items, 40);
        check(plan.merged + plan.kept == 40, "ни один объект не потерян при переполнении");
        check(plan.groups >= 32, "все доступные группы использованы");
    }

    std::printf("\nITOGO: %d proydeno, %d provaleno\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
