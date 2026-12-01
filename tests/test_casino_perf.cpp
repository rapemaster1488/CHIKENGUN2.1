// test_casino_perf.cpp — страж политики качества казино.
//
// ЗАЧЕМ. «Лаги» лечатся соблазнительно просто: убрать модели, выключить
// свет, залить всё туманом. Именно так в прошлый раз получилось «визуал
// откатился до v1», и игрок это заметил раньше, чем вырос FPS.
//
// Этот тест держит две вещи:
//   1. АРИФМЕТИКУ бюджета: пост-обработка должна быть главной целью
//      оптимизации, а не геометрия. Если кто-то добавит ещё 16 проходов
//      bloom на все ступени — тест упадёт.
//   2. ПОРЯДОК снятия: дешёвые по заметности шаги уходят раньше дорогих,
//      и на самой быстрой ступени всё ещё остаётся узнаваемый зал.
#include "CasinoPerf.h"

#include <cstdio>

namespace CP = CasinoPerf;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char* what) {
    if (ok) { ++g_pass; }
    else { std::printf("  FAIL: %s\n", what); ++g_fail; }
}

int main() {
    std::puts("== 1. Ступени упорядочены по возрастанию дешевизны ==");
    {
        // Количество fullscreen-проходов должно МОНОТОННО падать.
        int prev = 1000;
        for (int t = CP::TIER_CINEMA; t <= CP::TIER_FAST; ++t) {
            const int p = CP::PostPasses(t, true);
            check(p <= prev, "пост-обработка дешевеет с ростом ступени");
            prev = p;
        }
        // И света тоже не больше.
        prev = 1000;
        for (int t = CP::TIER_CINEMA; t <= CP::TIER_FAST; ++t) {
            const int l = CP::LightCount(t);
            check(l <= prev, "света не больше на слабой ступени");
            prev = l;
        }
        // Заметность растёт — иначе резать нечего.
        prev = -1;
        for (int t = CP::TIER_CINEMA; t <= CP::TIER_FAST; ++t) {
            const float im = CP::VisualImpact(t);
            check(im >= prev, "заметность растёт с ростом ступени");
            prev = im;
        }
    }

    std::puts("== 2. Bloom в казино выключен всегда — это регрессия, а не фича ==");
    {
        // ИСТОРИЯ. В версии, которой игрок восхищался, bloom в казино был
        // выключен жёстко (17 полных проходов ради свечения латуни). Я
        // «улучшил»: включил его по ступени качества. Игрок ответил:
        // «ниче не поменялось, верни ту комнату». Поэтому инвариант теперь
        // такой: bloom не включается НИ НА ОДНОЙ ступени, но шейдер цел.
        for (int t = CP::TIER_CINEMA; t <= CP::TIER_FAST; ++t) {
            check(!CP::UseBloom(t), "bloom в казино выключен на любой ступени");
        }
        check(CP::BloomAvailable(), "bloom архитектурно доступен (не сломан)");

        // Бюджет кадра без bloom: кинематика + хрома + FXAA.
        const int all = CP::PostPasses(CP::TIER_CINEMA, false);
        const int fast = CP::PostPasses(CP::TIER_FAST, false);
        check(all <= 4, "кино-ступень не дороже 4 полных проходов");
        check(fast <= 1, "FAST-ступень не дороже 1 прохода");
        check(all > fast, "ступени всё ещё различаются по цене");

        // При включённом MSAA FXAA не нужен — он не должен дублировать работу.
        check(!CP::UseFxaa(CP::TIER_CINEMA, true), "при MSAA FXAA не включается");
        check(CP::UseFxaa(CP::TIER_CINEMA, false), "без MSAA FXAA включается");
        check(!CP::UseFxaa(CP::TIER_FAST, false), "на FAST FXAA не тратит кадр");
    }

    std::puts("== 3. Тени: точечный свет никогда не отбрасывает ==");
    {
        // Point-shadow в forward-рендере = 6 рендеров сцены. В казино этого
        // не было никогда, и возвращать нельзя ни на одной ступени.
        for (int t = CP::TIER_CINEMA; t <= CP::TIER_FAST; ++t) {
            check(!CP::UsePointShadows(t), "тени от точечного света выключены всегда");
        }
        check(CP::UseSpotShadows(CP::TIER_CINEMA), "на кино тени колеса есть");
        check(!CP::UseSpotShadows(CP::TIER_MEDIUM), "на MEDIUM тени колеса сняты");
    }

    std::puts("== 4. Порядок снятия: сначала незаметное ==");
    {
        // Хрома уходит РАНЬШЕ кинематики (она незаметнее), кинематика —
        // последнее, что снимаем: она задаёт цвет зала.
        check(!CP::UseChromaticAberration(CP::TIER_HIGH), "на HIGH хрома уже снята");
        check(CP::UseCinema(CP::TIER_MEDIUM), "на MEDIUM кинематика ещё есть");
        check(!CP::UseCinema(CP::TIER_FAST), "на FAST кинематика снята");
        // Неон выключается на MEDIUM: светит в пустоту.
        check(CP::UseNeonLights(CP::TIER_HIGH), "на HIGH неон ещё есть");
        check(!CP::UseNeonLights(CP::TIER_MEDIUM), "на MEDIUM неон снят");
    }

    std::puts("== 5. На самой быстрой ступени зал остаётся узнаваемым ==");
    {
        // Это защита от «вырезали модели»: геометрия не трогается никогда.
        check(CP::MustKeepTableGeometry(), "стол не вырезается ни на одной ступени");
        check(CP::MustKeepWheel(), "колесо не вырезается");
        check(CP::MustKeepChips(), "фишки не вырезаются");
        check(CP::MustKeepLayout(), "разметка не вырезается");

        // Даже на FAST остаётся: направленный свет + люстра + spot.
        check(CP::LightCount(CP::TIER_FAST) >= 3,
              "на FAST остаётся три источника — зал не чёрный");
        // И дальний план не режется ниже 60% (иначе стол пропадёт из кадра).
        check(CP::FarClipScale(CP::TIER_FAST) >= 0.60f, "farClip не режется ниже 60%");
        check(CP::SmallObjectDistance(CP::TIER_FAST) >= 15.0f,
              "мелочь видна хотя бы в 15 метрах");
    }

    std::puts("== 6. Выбор ступени по железу и разрешению ==");
    {
        // 4K на встройке — самая быстрая ступень.
        check(CP::PickTier(0, 3840, 2160) == CP::TIER_FAST, "4K на встройке — FAST");
        // 1080p на встройке — MEDIUM (не FAST: 1080p тянет кино без bloom).
        check(CP::PickTier(0, 1920, 1080) == CP::TIER_MEDIUM, "1080p на встройке — MEDIUM");
        // Топовая карта — всегда кино.
        check(CP::PickTier(3, 3840, 2160) == CP::TIER_CINEMA, "топ на 4K — кино");
        // Дискретка на 1440p: кино без шага вниз (2560x1440 — это ровно порог
        // big, и правило «очень большой экран» на него не срабатывает).
        const int g2 = CP::PickTier(2, 2560, 1440);
        check(g2 == CP::TIER_HIGH || g2 == CP::TIER_CINEMA, "дискретка на 1440p — HIGH или кино");
        // Результат всегда в диапазоне.
        for (int g = -2; g < 8; ++g) {
            for (int w = 640; w <= 7680; w *= 2) {
                const int t = CP::PickTier(g, w, w * 9 / 16);
                check(t >= CP::TIER_CINEMA && t <= CP::TIER_FAST,
                      "ступень всегда в допустимом диапазоне");
            }
        }
        // Глупые входные данные не должны ронять игру.
        check(CP::PickTier(0, 0, 0) >= CP::TIER_CINEMA, "нулевое разрешение не ломает выбор");
    }

    std::puts("== 7. Адаптив: без дёрганья ==");
    {
        // Мгновенно реагировать нельзя: конфетти джекпота просаживает кадр
        // на пару кадров, и оптимизатор не должен из-за этого снимать кино.
        check(CP::NextStep(40.0f, 0.5f, CP::TIER_CINEMA) == 0,
              "на первых секундах после смены режима не трогаем");
        // Долгая просадка — снимаем.
        check(CP::NextStep(40.0f, 10.0f, CP::TIER_CINEMA) == -1,
              "устойчивые лаги снижают ступень");
        // Свободно и давно — можно вернуть качество.
        check(CP::NextStep(8.0f, 10.0f, CP::TIER_MEDIUM) == +1,
              "большой запас FPS возвращает качество");
        // Малый запас — не трогаем (гистерезис).
        check(CP::NextStep(18.0f, 10.0f, CP::TIER_MEDIUM) == 0,
              "при 55 FPS ступень не меняется — нет качелей");
        // Ниже FAST не опускаемся.
        check(CP::NextStep(40.0f, 10.0f, CP::TIER_FAST) == 0,
              "быстрее FAST некуда — дальше не режем");
        // Выше CINEMA не поднимаемся.
        check(CP::NextStep(5.0f, 10.0f, CP::TIER_CINEMA) == 0,
              "выше кино нет — не поднимаем");
    }

    std::puts("== 8. Бюджет кадра сходится ==");
    {
        // Сумма проходов на каждой ступени должна быть разумной: даже кино
        // не больше 20 полных кадров постобработки.
        for (int t = CP::TIER_CINEMA; t <= CP::TIER_FAST; ++t) {
            const int p = CP::PostPasses(t, false);
            check(p >= 0 && p <= 4, "проходов пост-обработки не больше четырёх");
            check(CP::PostDivisor(t) == 1 || CP::PostDivisor(t) == 2,
                  "делитель пост-обработки — 1 или 2");
        }
        // Div 2 обязан давать вчетверо меньше пикселей — это и есть выигрыш.
        const int d1 = CP::PostDivisor(CP::TIER_HIGH);
        const int d2 = CP::PostDivisor(CP::TIER_FAST);
        check(d1 == 1 && d2 == 2, "FAST считает пост-обработку в половинном разрешении");
    }

    std::printf("\nITOGO: %d proydeno, %d provaleno\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
