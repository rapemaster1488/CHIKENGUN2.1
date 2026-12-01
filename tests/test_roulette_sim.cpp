// Тесты физики рулетки (src/RouletteSim.h) и честного RNG (src/CasinoRng.h).
//  1) Детерминизм: одинаковый сид -> одинаковая траектория; разные сиды -> разные.
//  2) Равномерность: исходы по 37 лункам статистически неотличимы от равномерных.
//  3) Завершаемость: шарик всегда останавливается, пауза и длительность в норме.
//  4) Согласованность: финальная поза шарика точно в центре выпавшей лунки.
//  5) Физика: колесо тормозит монотонно, шарик спиралью сходит на кольцо.
//  6) RNG: несмещённость Below(), диапазон Unit(), честное тасование колоды.
#include "../src/RouletteSim.h"
#include "../src/CasinoRng.h"

#include <cstdio>
#include <cstdlib>
#include <set>

static int g_pass = 0, g_fail = 0;
static void check(bool cond, const char* what) {
    if (cond) ++g_pass;
    else { ++g_fail; std::printf("  FAIL: %s\n", what); }
}
static bool near(double a, double b, double eps) { return std::fabs(a - b) <= eps; }

// Сид для i-го прогона: разносим последовательные числа через splitmix-подобное перемешивание.
static uint64_t SeedFor(uint64_t i) {
    uint64_t z = i * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    return z ^ (z >> 31);
}

int main() {
    using namespace RouletteSim;
    const double step = 360.0 / 37.0;

    std::puts("== 1. Детерминизм ==");
    {
        Casino::Rng a(42), b(42), c(43);
        Track ta = Simulate(a), tb = Simulate(b), tc = Simulate(c);
        check(ta.frames.size() == tb.frames.size() && ta.sector == tb.sector, "одинаковый сид: одинаковый размер и исход");
        bool same = true;
        for (size_t i = 0; i < ta.frames.size() && same; ++i)
            same = ta.frames[i].wheelDeg == tb.frames[i].wheelDeg && ta.frames[i].ballRelDeg == tb.frames[i].ballRelDeg;
        check(same, "одинаковый сид: траектории совпадают по кадрам");
        check(ta.sector != tc.sector || ta.frames.size() != tc.frames.size() || ta.duration != tc.duration,
              "другой сид: траектория другая");
    }

    std::puts("== 2. Равномерность исходов (37 000 прогонов) ==");
    {
        int hist[37] = {0};
        const int N = 37000;
        for (int i = 0; i < N; ++i) {
            Casino::Rng r(SeedFor((uint64_t)i));
            hist[Simulate(r).sector]++;
        }
        double chi2 = 0.0;
        const double e = N / 37.0;
        for (int k = 0; k < 37; ++k) chi2 += (hist[k] - e) * (hist[k] - e) / e;
        std::printf("  chi2=%.1f (df=36, критическое p=0.999: 68)\n", chi2);
        check(chi2 < 68.0, "исходы статистически равномерны по лункам");
        bool allPresent = true;
        for (int k = 0; k < 37; ++k) if (hist[k] == 0) allPresent = false;
        check(allPresent, "каждая лунка выпадает хотя бы раз");
    }

    std::puts("== 3. Завершаемость и длительность ==");
    {
        double minDur = 1e9, maxDur = 0.0, sumDur = 0.0;
        int timeouts = 0;
        const int N = 5000;
        for (int i = 0; i < N; ++i) {
            Casino::Rng r(SeedFor(100000u + (uint64_t)i));
            Track tr = Simulate(r);
            if (tr.lockTime >= (float)Params::kTimeout - 0.01f) ++timeouts;
            minDur = std::min(minDur, (double)tr.duration);
            maxDur = std::max(maxDur, (double)tr.duration);
            sumDur += tr.duration;
        }
        std::printf("  длительность: средн. %.2f с, мин %.2f, макс %.2f\n", sumDur / N, minDur, maxDur);
        // Хвост: длинные спины должны быть редкостью (иначе игрок ждёт вечно).
        int longSpins = 0;
        for (int i = 0; i < N; ++i) {
            Casino::Rng r(SeedFor(100000u + (uint64_t)i));
            if (Simulate(r).duration > 4.5f) ++longSpins;
        }
        std::printf("  спинов дольше 4.5 с: %.2f%%\n", 100.0 * longSpins / N);
        check(longSpins * 100 < N * 2, "спинов дольше 4.5 с меньше 2%");
        check(timeouts == 0, "ни один шарик не упёрся в предохранитель");
        check(minDur >= 1.8, "спин не короче 1.8 с (анимация успевает за физикой)");
        check(maxDur <= 7.5, "спин не длиннее 7.5 с");
        check(sumDur / N > 2.2 && sumDur / N < 3.6, "средняя длительность близка к прежнему темпу 2.85 с");
    }

    std::puts("== 4. Шарик точно в центре выпавшей лунки ==");
    {
        bool allAligned = true, numbersOk = true;
        for (int i = 0; i < 2000; ++i) {
            Casino::Rng r(SeedFor(200000u + (uint64_t)i));
            Track tr = Simulate(r);
            Frame f = SampleAt(tr, tr.duration);
            double rel = std::fmod(f.ballAbsDeg - f.wheelDeg + 3600.0, 360.0);
            double want = std::fmod(tr.sector * step + 3600.0, 360.0);
            double d = std::fabs(rel - want);
            if (d > 180.0) d = 360.0 - d;
            if (d > 0.05) allAligned = false;
            if (tr.number != Casino::kEuropeanWheelOrder[tr.sector]) numbersOk = false;
            if (!(tr.number >= 0 && tr.number <= 36)) numbersOk = false;
            if (!f.locked) allAligned = false;
        }
        check(allAligned, "финальная поза шарика совпадает с лункой исхода (до 0.05°)");
        check(numbersOk, "номер = kEuropeanWheelOrder[лунка] и лежит в 0..36");
        std::set<int> numbers;
        for (int i = 0; i < 3000; ++i) {
            Casino::Rng r(SeedFor(300000u + (uint64_t)i));
            numbers.insert(Simulate(r).number);
        }
        check(numbers.size() == 37, "все 37 номеров встречаются");
    }

    std::puts("== 5. Физика колеса и шарика ==");
    {
        Casino::Rng r(7);
        Track tr = Simulate(r);
        bool wheelMonotone = true;
        for (size_t i = 1; i < tr.frames.size(); ++i)
            if (tr.frames[i].wheelDeg < tr.frames[i - 1].wheelDeg - 1e-3f) wheelMonotone = false;
        check(wheelMonotone, "колесо не поворачивает назад");

        const float trackR = Wheel3D::kBallTrackRadius;
        const float ringR = Wheel3D::kBallPocketRadius;
        check(near(tr.frames.front().ballRadius, trackR, 1e-4), "в начале шарик на дорожке");
        check(near(SampleAt(tr, tr.duration).ballRadius, ringR, 1e-4), "в конце шарик на кольце лунок");

        // Радиус не возрастает: шарик только спускается.
        bool radiusDescends = true;
        for (size_t i = 1; i < tr.frames.size(); ++i)
            if (tr.frames[i].ballRadius > tr.frames[i - 1].ballRadius + 1e-5f) radiusDescends = false;
        check(radiusDescends, "шарик спиралью спускается, а не поднимается");

        // Шарик движется против колеса на дорожке (как на настоящем колесе).
        Frame f0 = SampleAt(tr, 0.0f), f1 = SampleAt(tr, 0.2f);
        double relChange = (double)f1.ballRelDeg - (double)f0.ballRelDeg;
        check(relChange < 0.0, "на старте шарик идёт против вращения колеса");

        // Колесо замедляется: скорость на конце меньше скорости в начале.
        Frame a = SampleAt(tr, 0.1f), b = SampleAt(tr, 0.2f), c = SampleAt(tr, 2.0f), d = SampleAt(tr, 2.1f);
        check((b.wheelDeg - a.wheelDeg) > (d.wheelDeg - c.wheelDeg), "колесо тормозит со временем");
    }

    std::puts("== 6. Честный RNG ==");
    {
        Casino::Rng r(99);
        int hist[37] = {0};
        const int N = 370000;
        bool inRange = true;
        for (int i = 0; i < N; ++i) {
            uint32_t v = r.Below(37);
            if (v >= 37) inRange = false;
            hist[v]++;
        }
        double chi2 = 0.0; const double e = N / 37.0;
        for (int k = 0; k < 37; ++k) chi2 += (hist[k] - e) * (hist[k] - e) / e;
        std::printf("  Below(37): chi2=%.1f\n", chi2);
        check(inRange, "Below(n) всегда в [0, n)");
        check(chi2 < 68.0, "Below(37) равномерен (несмещённая выборка)");

        bool unitOk = true;
        double sum = 0.0;
        for (int i = 0; i < 100000; ++i) {
            double u = r.Unit();
            if (u < 0.0 || u >= 1.0) unitOk = false;
            sum += u;
        }
        check(unitOk, "Unit() в [0,1)");
        check(near(sum / 100000.0, 0.5, 0.01), "Unit() среднее около 0.5");

        check(Casino::EntropySeed() != Casino::EntropySeed(), "энтропийный сид меняется между вызовами");
        check(Casino::Rng(0).Below(1) == 0, "Below(1) = 0 без зацикливания");

        // Тасование: все 52 карты на месте; первая карта распределена равномерно.
        int first[52] = {0};
        const int shuffles = 52000;
        bool perm = true;
        for (int s = 0; s < shuffles; ++s) {
            Casino::Card deck[52];
            Casino::MakeDeck(deck);
            Casino::ShuffleDeck(deck, 52, r);
            int seen[52] = {0};
            for (int i = 0; i < 52; ++i) {
                int id = (deck[i].suit * 13) + (deck[i].rank - 1);
                seen[id]++;
            }
            for (int i = 0; i < 52; ++i) if (seen[i] != 1) perm = false;
            first[deck[0].suit * 13 + deck[0].rank - 1]++;
        }
        check(perm, "тасование сохраняет все 52 карты");
        double chiDeck = 0.0; const double ed = shuffles / 52.0;
        for (int k = 0; k < 52; ++k) chiDeck += (first[k] - ed) * (first[k] - ed) / ed;
        std::printf("  первая карта: chi2=%.1f (df=51, критическое p=0.999: 88)\n", chiDeck);
        check(chiDeck < 88.0, "первая карта колоды равномерна");
    }

    std::puts("== 7. События ударов (звук) ==");
    {
        bool sorted = true, inside = true, oneLock = true, anyEvents = false;
        int hops = 0, partitions = 0;
        const int N = 2000;
        for (int i = 0; i < N; ++i) {
            Casino::Rng r(SeedFor(200000u + (uint64_t)i));
            const RouletteSim::Track tr = Simulate(r);
            int locks = 0;
            float prevT = -1.0f;
            for (const RouletteSim::Event& ev : tr.events) {
                if (ev.t < prevT) sorted = false;
                if (ev.t < 0.0f || ev.t > tr.duration + 1e-4f) inside = false;
                if (ev.kind == RouletteSim::Event::LOCK) ++locks;
                if (ev.kind == RouletteSim::Event::HOP) ++hops;
                if (ev.kind == RouletteSim::Event::PARTITION) ++partitions;
                prevT = ev.t;
            }
            if (locks != 1) oneLock = false;
            if (!tr.events.empty()) anyEvents = true;
        }
        std::printf("  перескоков на %d спинов: %d, отскоков от перегородок: %d\n", N, hops, partitions);
        check(anyEvents, "у спинов есть удары");
        check(sorted, "события идут по возрастанию времени");
        check(inside, "все события внутри длительности спина");
        check(oneLock, "ровно одна посадка на спин");
    }

    std::printf("\nРезультат: %d пройдено, %d провалено\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
