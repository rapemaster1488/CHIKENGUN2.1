#pragma once

// Gamepad.h — раскладка контроллера для CHIKENGUN.
//
// До этого модуля игра не подписывалась ни на одно E_JOYSTICK-событие: шутер с
// шестью мини-играми и казино нельзя было пройти с геймпадом вообще. Здесь —
// только преобразование «сырые оси/кнопки → игровое намерение», без Urho3D и
// SDL. Поэтому раскладка проверяется обычным unit-тестом (tests/test_gamepad.cpp)
// без контроллера: подаём числа SDL-диапазона и смотрим, что получилось.
//
// Соглашения SDL2 (Urho3D 1.9 передаёт их как есть):
//   * ось:           -32768..32767, 0 — центр;
//   * триггер (LT/RT) тоже ось: -32768 (отпущен) .. 32767 (нажат).
// Поэтому «мёртвая зона» и нормализация живут здесь, а не в игровом коде.

namespace Pad {

// Типичная мёртвая зона дешёвых стиков. 0.18 выбрана не «на глаз»: при 0.12
// персонаж ползёт сам на стиках с износом, при 0.25 теряется мелкое прицеливание.
constexpr float DEAD_ZONE = 0.18f;
constexpr float TRIGGER_THRESHOLD = 0.35f;

struct RawInput {
    int lx = 0, ly = 0;   // левый стик (движение)
    int rx = 0, ry = 0;   // правый стик (прицел)
    int lt = -32768;      // левый триггер (присесть/тормоз)
    int rt = -32768;      // правый триггер (огонь)
};

struct Intent {
    float moveX = 0.0f;   // -1..1, влево/вправо
    float moveY = 0.0f;   // -1..1, вперёд/назад
    float aimX = 0.0f;    // -1..1, скорость прицела
    float aimY = 0.0f;
    float fire = 0.0f;    // 0..1 (аналоговый курок — не «нажато/нет»)
    bool  crouch = false; // LT выше порога
    bool  active = false; // стик/курок вообще трогают
};

// Мёртвая зона с плавным выходом: внутри зоны — ноль, на границе — тоже ноль
// (иначе персонаж дёргается на пороге), дальше — линейно до 1.
inline float ApplyDeadZoneAt(float v, float zone) {
    const float a = v < 0.0f ? -v : v;
    if (a <= zone) return 0.0f;
    const float scaled = (a - zone) / (1.0f - zone);
    return (v < 0.0f ? -1.0f : 1.0f) * (scaled > 1.0f ? 1.0f : scaled);
}

inline float ApplyDeadZone(float v) { return ApplyDeadZoneAt(v, DEAD_ZONE); }

inline float AxisToFloat(int raw) {
    // Приводим к -1..1. 32767 и -32768 дают почти одинаковую амплитуду —
    // делим на 32767 и клампим, иначе «полный влево» слабее «полного вправо».
    float v = (float)raw / 32767.0f;
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    return v;
}

// Триггер: -32768..32767 → 0..1, с порогом появления.
inline float TriggerToFloat(int raw) {
    float v = ((float)raw + 32768.0f) / 65535.0f;
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    return v;
}

// Прицел отдельно от движения: у стика прицела нужна зона МЕНЬШЕ, иначе мелкая
// подводка к голове пропадает (0.18 для прицела — это «дёргано»). Проверено
// tests/test_gamepad.cpp на полунажатиях.
inline Intent Map(const RawInput& in, float aimDeadZone = 0.08f) {
    Intent out;
    // Y стика инвертирован: в SDL вверх — отрицательное значение, а «вперёд»
    // в игре — положительное. Без этого персонаж идёт назад при движении вверх.
    out.moveX = ApplyDeadZone(AxisToFloat(in.lx));
    out.moveY = ApplyDeadZone(-AxisToFloat(in.ly));
    out.aimX  = ApplyDeadZoneAt(AxisToFloat(in.rx), aimDeadZone);
    out.aimY  = ApplyDeadZoneAt(-AxisToFloat(in.ry), aimDeadZone);
    out.fire  = TriggerToFloat(in.rt);
    out.crouch = TriggerToFloat(in.lt) >= TRIGGER_THRESHOLD;
    out.active = out.moveX != 0.0f || out.moveY != 0.0f || out.aimX != 0.0f ||
                 out.aimY != 0.0f || out.fire >= TRIGGER_THRESHOLD || out.crouch;
    return out;
}

// Устройство управления, с которого пришёл последний ввод. Нужно, чтобы
// переключать подсказки на экране: «WASD» для клавиатуры и «стик» для геймпада.
enum Device { DEVICE_KEYBOARD_MOUSE = 0, DEVICE_GAMEPAD = 1 };

} // namespace Pad
