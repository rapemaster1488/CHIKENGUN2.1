// Баланс оружия и врагов — чистые числа без Urho3D, чтобы их можно было проверить тестом.
// Тест: tests/test_balance_ttk.cpp. Значения перенесены из MyApp.cpp без изменений.
#pragma once

namespace Balance {

struct WeaponStats {
    const char* name;
    float damage;
    float fireRate;      // сек между выстрелами
    int   magSize;
    int   reserveMax;
    float spread;        // радианы
    float reloadTime;
    int   pellets;       // дробь
};

constexpr int kWeaponCount = 12;

inline constexpr WeaponStats kWeapons[kWeaponCount] = {
    { "PISTOL", 34.0f, 0.22f, 12, 96, 0.012f, 1.4f, 1 },
    { "SMG", 18.0f, 0.075f, 30, 180, 0.030f, 2.0f, 1 },
    { "RIFLE", 26.0f, 0.10f, 30, 150, 0.018f, 2.4f, 1 },
    { "SHOTGUN", 16.0f, 0.85f, 6, 48, 0.045f, 2.8f, 8 },
    { "SNIPER", 110.0f, 1.20f, 5, 30, 0.002f, 3.2f, 1 },
    { "MINIGUN", 14.0f, 0.045f, 120, 400, 0.045f, 4.2f, 1 },
    { "LAUNCHER", 150.0f, 1.50f, 4, 20, 0.020f, 3.6f, 1 },
    { "RAILGUN", 185.0f, 1.32f, 4, 24, 0.0008f, 2.9f, 1 },
    { "PLASMA", 56.0f, 0.19f, 20, 120, 0.013f, 2.1f, 1 },
    { "ARC CANNON", 200.0f, 1.75f, 3, 18, 0.004f, 3.6f, 1 },
    { "CRYO LANCE", 72.0f, 0.62f, 8, 48, 0.010f, 2.8f, 1 },
    { "ION SAW", 86.0f, 0.30f, 24, 144, 0.022f, 2.4f, 1 },
};

// Порядок совпадает с MyApp::EnemyType: MELEE, CHARGER, SHOOTER, BOSS, KAMIKAZE, DRONE.
enum EnemyKindIdx { EK_MELEE = 0, EK_CHARGER, EK_SHOOTER, EK_BOSS, EK_KAMIKAZE, EK_DRONE, EK_COUNT };

// Здоровье врага по типу и номеру волны.
inline float EnemyHp(int kind, int wave) {
    const float w = (float)wave;
    switch (kind) {
        case EK_CHARGER:  return 80.0f;
        case EK_SHOOTER:  return 70.0f;
        case EK_BOSS:     return 420.0f + w * 20.0f;
        case EK_KAMIKAZE: return 52.0f;
        case EK_DRONE:    return 85.0f;
        default:          return 100.0f + w * 8.0f;   // EK_MELEE
    }
}

} // namespace Balance
