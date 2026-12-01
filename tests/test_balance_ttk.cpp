// Тест баланса: время убийства (TTK) каждым оружием каждого типа врага.
// Модель: попадания все; выстрелов = ceil(HP / (урон * дробины)); время =
// (выстрелов - 1) * скорострельность + перезарядки, если магазина не хватило.
// Границы ниже — проектные ориентиры, а не измерение: при осознанной смене
// баланса правится здесь вместе с GameBalance.h.
#include "GameBalance.h"

#include <cmath>
#include <cstdio>

static int g_pass = 0;
static int g_fail = 0;
static void check(bool ok, const char* what) {
    if (ok) { ++g_pass; std::printf("  [OK] %s\n", what); }
    else    { ++g_fail; std::printf("  [FAIL] %s\n", what); }
}

static int ShotsToKill(const Balance::WeaponStats& w, float hp) {
    const float perShot = w.damage * (float)w.pellets;
    return (int)std::ceil(hp / perShot);
}

// Время убийства с учётом перезарядок (стрельба без пауз, кроме перезарядки).
static float TimeToKill(const Balance::WeaponStats& w, int shots) {
    if (shots <= 0) return 0.0f;
    float t = (float)(shots - 1) * w.fireRate;
    const int reloads = (shots - 1) / w.magSize;   // сколько раз магазин опустошится до последнего выстрела
    t += (float)reloads * w.reloadTime;
    return t;
}

int main() {
    std::printf("== 1. Параметры оружия валидны ==\n");
    bool sane = true;
    for (int i = 0; i < Balance::kWeaponCount; ++i) {
        const Balance::WeaponStats& w = Balance::kWeapons[i];
        if (!(w.damage > 0.0f && w.fireRate > 0.0f && w.reloadTime > 0.0f)) sane = false;
        if (!(w.magSize >= 1 && w.reserveMax >= w.magSize && w.pellets >= 1)) sane = false;
        if (!(w.spread >= 0.0f && w.spread < 0.5f)) sane = false;
    }
    check(sane, "у всех 12 стволов положительные урон, скорострельность, магазин, дробь");

    std::printf("== 2. Таблица TTK (волна 1 и 10) ==\n");
    std::printf("  %-10s %8s %8s %8s %8s %8s\n", "оружие", "меле w1", "меле w10", "босс w10", "шутер", "дрон");
    float maxMelee1 = 0.0f, maxBoss10 = 0.0f, minBoss10 = 1e9f;
    for (int i = 0; i < Balance::kWeaponCount; ++i) {
        const Balance::WeaponStats& w = Balance::kWeapons[i];
        const float m1 = TimeToKill(w, ShotsToKill(w, Balance::EnemyHp(Balance::EK_MELEE, 1)));
        const float m10 = TimeToKill(w, ShotsToKill(w, Balance::EnemyHp(Balance::EK_MELEE, 10)));
        const float b10 = TimeToKill(w, ShotsToKill(w, Balance::EnemyHp(Balance::EK_BOSS, 10)));
        const float sh = TimeToKill(w, ShotsToKill(w, Balance::EnemyHp(Balance::EK_SHOOTER, 1)));
        const float dr = TimeToKill(w, ShotsToKill(w, Balance::EnemyHp(Balance::EK_DRONE, 1)));
        std::printf("  %-10s %7.2fs %7.2fs %7.2fs %7.2fs %7.2fs\n", w.name, m1, m10, b10, sh, dr);
        if (m1 > maxMelee1) maxMelee1 = m1;
        if (b10 > maxBoss10) maxBoss10 = b10;
        if (b10 < minBoss10) minBoss10 = b10;
    }
    check(maxMelee1 <= 8.0f, "любое оружие убивает штурмовика волны 1 за ≤ 8 с");
    check(maxBoss10 <= 60.0f, "любое оружие убивает босса волны 10 за ≤ 60 с");
    check(minBoss10 >= 0.5f, "ни одно оружие не убивает босса мгновенно (≥ 0.5 с)");

    std::printf("== 3. Монотонность ==\n");
    bool monoWave = true, monoHp = true, bossTop = true;
    for (int i = 0; i < Balance::kWeaponCount; ++i) {
        const Balance::WeaponStats& w = Balance::kWeapons[i];
        int prevShots = 0;
        for (int wave = 1; wave <= 30; ++wave) {
            const int s = ShotsToKill(w, Balance::EnemyHp(Balance::EK_MELEE, wave));
            if (s < prevShots) monoWave = false;
            prevShots = s;
        }
        // Больше HP — не меньше выстрелов.
        int prev = 0;
        for (float hp = 10.0f; hp <= 600.0f; hp += 5.0f) {
            const int s = ShotsToKill(w, hp);
            if (s < prev) monoHp = false;
            prev = s;
        }
        // Босс — самая живучая цель в любой волне до 30.
        for (int wave = 1; wave <= 30; ++wave) {
            if (Balance::EnemyHp(Balance::EK_BOSS, wave) <= Balance::EnemyHp(Balance::EK_MELEE, wave)) bossTop = false;
        }
    }
    check(monoWave, "штурмовик с ростом волны не требует меньше выстрелов");
    check(monoHp, "больше HP — не меньше выстрелов (для каждого оружия)");
    check(bossTop, "босс живучее штурмовика в каждой волне до 30");

    std::printf("== 4. Ранги врагов по HP ==\n");
    check(Balance::EnemyHp(Balance::EK_KAMIKAZE, 1) < Balance::EnemyHp(Balance::EK_CHARGER, 1), "камикадзе слабее заряжающего");
    check(Balance::EnemyHp(Balance::EK_SHOOTER, 1) < Balance::EnemyHp(Balance::EK_MELEE, 1), "стрелок слабее штурмовика волны 1");

    std::printf("\nITOGO: %d proydeno, %d provaleno\n", g_pass, g_fail);
    std::printf("Результат: %d пройдено, %d провалено\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
