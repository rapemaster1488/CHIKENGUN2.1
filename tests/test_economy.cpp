// Тесты внутриигровой экономики (виртуальные кредиты, без реальных денег).
#include "Economy.h"

#include <cstdio>

static int g_pass = 0;
static int g_fail = 0;
static void check(bool ok, const char* what) {
    if (ok) { ++g_pass; std::printf("  [OK] %s\n", what); }
    else    { ++g_fail; std::printf("  [FAIL] %s\n", what); }
}

int main() {
    using namespace Economy;

    std::printf("== 1. Награда за убийство ==\n");
    KillInput melee{150, false, false, 1, 1};
    KillInput boss{900, false, true, 1, 1};
    KillInput headshot{150, true, false, 1, 1};
    KillInput combo5{150, false, false, 5, 1};
    KillInput wave10{150, false, false, 1, 10};
    const int rMelee = KillReward(melee);
    check(rMelee > 0, "штурмовик даёт награду");
    check(KillReward(boss) > KillReward(melee) * 3, "босс даёт заметно больше штурмовика");
    check(KillReward(headshot) > rMelee, "хэдшот награждается больше");
    check(KillReward(combo5) > rMelee, "комбо увеличивает награду");
    check(KillReward(wave10) > rMelee, "поздние волны дают больше");
    KillInput bigCombo{150, false, false, 99, 1};
    KillInput maxCombo{150, false, false, 10, 1};
    check(KillReward(bigCombo) == KillReward(maxCombo), "комбо ограничено 10 (нет бесконечного роста)");
    KillInput lateWave{150, false, false, 1, 500};
    check(KillReward(lateWave) <= 2 * KillReward(melee) + 1, "волновой множитель ограничен x2");
    KillInput zero{0, false, false, 1, 1};
    check(KillReward(zero) >= 0, "нулевая ценность не даёт отрицательной награды");

    std::printf("== 2. Потолок за раунд (фарм) ==\n");
    check(CappedReward(0, 100, 1) == 100, "до потолка награда полная");
    const int cap1 = RoundCap(1);
    check(CappedReward(cap1, 100, 1) == 0, "за потолком награда 0");
    check(CappedReward(cap1 - 30, 100, 1) == 30, "на границе — остаток до потолка");
    check(RoundCap(10) > RoundCap(1), "потолок растёт с волной");
    check(CappedReward(0, -5, 1) == 0, "отрицательная награда не начисляется");

    std::printf("== 3. Начисление и списание ==\n");
    check(Credit(1000, 500) == 1500, "начисление складывается");
    check(Credit(kMaxBalance - 10, 1000) == kMaxBalance, "баланс не выходит за потолок");
    check(Credit(2000000000 - 5, 2000000000) == kMaxBalance, "переполнения int нет");
    check(Credit(100, -50) == 100, "отрицательное начисление игнорируется");
    int bal = 300;
    check(Debit(bal, 200) && bal == 100, "списание уменьшает баланс");
    check(!Debit(bal, 500) && bal == 100, "нехватка денег — отказ, баланс не меняется");
    check(!Debit(bal, -1) && bal == 100, "отрицательное списание запрещено");

    std::printf("== 4. Ежедневный бонус и серия ==\n");
    int streak = 0, ns = 0;
    int d1 = DailyBonus(0, 1000, 0, ns);
    check(d1 == kDailyBase && ns == 1, "первый вход: базовый бонус, серия 1");
    check(DailyBonus(1000, 1000, ns, ns) == 0, "повторно в тот же день — 0");
    int d2 = DailyBonus(1000, 1001, 1, streak);
    check(streak == 2 && d2 == kDailyBase + kDailyStep, "следующий день — серия растёт");
    int dBreak = DailyBonus(1001, 1005, 2, streak);
    check(streak == 1 && dBreak == kDailyBase, "пропуск дня — серия сбрасывается");
    int last = 0, s2 = 0, total = 0;
    for (int day = 1; day <= 20; ++day) { total += DailyBonus(last, day, s2, s2); last = day; }
    check(s2 == kDailyMaxStreak, "серия ограничена максимумом");
    check(total > 0, "суммарный бонус за 20 дней положителен");

    std::printf("== 5. Помощь при банкротстве ==\n");
    check(RescueAmount(50, 0, 1000) == kRescueAmount, "у нуля и без выдач сегодня — помощь есть");
    check(RescueAmount(kRescueThreshold, 0, 1000) == 0, "не банкрот — помощи нет");
    check(RescueAmount(50, 1000, 1000) == 0, "вторая помощь в тот же день запрещена");
    check(RescueAmount(50, 1000, 1001) == kRescueAmount, "на следующий день помощь снова доступна");

    std::printf("== 6. Экономика в целом ==\n");
    // Фарм: 10 минут боя с потолком не может дать больше RoundCap за волну.
    bool capHolds = true;
    for (int wave = 1; wave <= 30; ++wave) {
        int earned = 0;
        for (int k = 0; k < 500; ++k) earned += CappedReward(earned, KillReward(boss), wave);
        if (earned > RoundCap(wave)) capHolds = false;
    }
    check(capHolds, "за любую волну (1..30) заработок не превышает потолок");
    // Ежедневный бонус не должен быть самым выгодным источником: одна волна дороже дня.
    check(WaveClearBonus(5) > kDailyBase, "зачистка волны выгоднее ежедневного бонуса");

    std::printf("\nITOGO: %d proydeno, %d provaleno\n", g_pass, g_fail);
    std::printf("Результат: %d пройдено, %d провалено\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
