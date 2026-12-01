// Внутриигровая экономика: виртуальные кредиты («¤»). Без реальных денег, платежей и вывода.
// Только чистые функции — проверяются tests/test_economy.cpp.
//
// Источники: убийства (база + хэдшот + комбо + волна + босс), бонус за зачистку волны,
// ежедневный бонус со серией, помощь при банкротстве (раз в сутки, только у нуля).
// Траты: казино и магазин скинов (остаётся в CasinoSim / SkinEconomy).
// Защита от фарма: лимит наград за раунд (волну) и потолок баланса.
#pragma once

#include <algorithm>
#include <cstdint>

namespace Economy {

constexpr int kMaxBalance      = 100000000; // совпадает с клампом сохранения
constexpr int kRescueThreshold = 200;       // помощь доступна, только если баланс ниже этого
constexpr int kRescueAmount    = 1000;      // сумма помощи
constexpr int kDailyBase       = 100;       // ежедневный бонус в первый день серии
constexpr int kDailyStep       = 25;        // прибавка за каждый день серии
constexpr int kDailyMaxStreak  = 7;         // серия не растёт дальше 7 дней

struct KillInput {
    int  scoreValue = 100;   // базовая ценность врага из MyApp (150..900)
    bool headshot   = false;
    bool boss       = false;
    int  combo      = 1;     // текущее комбо (1 = без комбо)
    int  wave       = 1;     // номер волны
};

// Награда за одно убийство. Монотонна по ценности, волне и комбо; ограничена сверху.
inline int KillReward(const KillInput& k) {
    float r = 4.0f + (float)std::max(0, k.scoreValue) / 25.0f;     // 150 -> 10, 900 -> 40
    if (k.headshot) r *= 1.5f;
    const int c = std::min(std::max(k.combo, 1), 10);
    r *= 1.0f + 0.05f * (float)(c - 1);                             // до +45% за комбо
    const float waveK = std::min(2.0f, 1.0f + 0.03f * (float)(std::max(k.wave, 1) - 1));
    r *= waveK;
    if (k.boss) r *= 2.0f;
    return std::max(0, (int)(r + 0.5f));
}

// Бонус за зачистку волны (растёт с номером).
inline int WaveClearBonus(int wave) {
    return 50 + 15 * std::max(0, wave);
}

// Потолок наград за один раунд (волну): защита от фарма слабых врагов.
inline int RoundCap(int wave) {
    return 3000 + 500 * std::max(1, wave);
}

// Сколько из награды можно начислить, если за раунд уже заработано earned.
inline int CappedReward(int earned, int reward, int wave) {
    const int room = std::max(0, RoundCap(wave) - earned);
    return std::min(std::max(0, reward), room);
}

// Начисление с потолком и без переполнения.
inline int Credit(int balance, int amount) {
    if (amount <= 0) return std::max(0, std::min(balance, kMaxBalance));
    const long long s = (long long)balance + (long long)amount;
    return (int)std::min<long long>(s, kMaxBalance);
}

// Списание. Возвращает false и не меняет баланс, если денег не хватает.
inline bool Debit(int& balance, int amount) {
    if (amount < 0 || balance < amount) return false;
    balance -= amount;
    return true;
}

// Номер дня (дней с эпохи). Серия: в тот же день — 0; на следующий — +1; иначе — заново.
// newStreak получает новую серию, функция возвращает сумму бонуса.
inline int DailyBonus(int lastDay, int today, int streak, int& newStreak) {
    if (lastDay > 0 && today == lastDay) { newStreak = streak; return 0; }
    if (lastDay > 0 && today == lastDay + 1) newStreak = std::min(streak + 1, kDailyMaxStreak);
    else newStreak = 1;
    return kDailyBase + kDailyStep * (std::min(newStreak, kDailyMaxStreak) - 1);
}

// Помощь при банкротстве: раз в сутки и только когда баланс ниже порога.
inline int RescueAmount(int balance, int lastRescueDay, int today) {
    if (balance >= kRescueThreshold) return 0;
    if (lastRescueDay > 0 && today <= lastRescueDay) return 0;
    return kRescueAmount;
}

} // namespace Economy
