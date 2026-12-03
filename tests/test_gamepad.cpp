// tests/test_gamepad.cpp — раскладка геймпада без контроллера и без SDL.
#include "../src/Gamepad.h"

#include <cstdio>

namespace {
int failures = 0;
void Check(bool condition, const char* what) {
    if (!condition) { std::printf("  [FAIL] %s\n", what); ++failures; }
}
bool Near(float a, float b, float eps = 0.01f) { return (a > b ? a - b : b - a) <= eps; }
} // namespace

int main() {
    std::printf("[gamepad] Мёртвая зона...\n");
    {
        Check(Near(Pad::ApplyDeadZone(0.0f), 0.0f), "центр — ноль");
        Check(Near(Pad::ApplyDeadZone(0.10f), 0.0f), "внутри зоны — ноль (дрейф стика)");
        Check(Near(Pad::ApplyDeadZone(-0.10f), 0.0f), "внутри зоны, отрицательное — ноль");
        Check(Near(Pad::ApplyDeadZone(0.15f), 0.0f), "мелкий наклон не двигает персонажа");
        // На границе зоны значение всё ещё ноль — иначе есть рывок на пороге.
        Check(Near(Pad::ApplyDeadZone(Pad::DEAD_ZONE), 0.0f), "граница зоны — ноль");
        Check(Pad::ApplyDeadZone(0.5f) > 0.3f, "за зоной появляется движение");
        Check(Near(Pad::ApplyDeadZone(1.0f), 1.0f), "полный наклон — единица");
        Check(Near(Pad::ApplyDeadZone(-1.0f), -1.0f), "полный наклон влево — минус единица");
        Check(Pad::ApplyDeadZone(-1.0f) < 0.0f, "знак сохраняется");
    }

    std::printf("[gamepad] Нормализация осей и триггеров...\n");
    {
        Check(Near(Pad::AxisToFloat(0), 0.0f), "ось 0 — центр");
        Check(Near(Pad::AxisToFloat(32767), 1.0f), "максимум оси — 1");
        Check(Near(Pad::AxisToFloat(-32768), -1.0f), "минимум оси клампится в -1, а не -1.0003");
        Check(Near(Pad::TriggerToFloat(-32768), 0.0f), "триггер отпущен — 0");
        Check(Near(Pad::TriggerToFloat(32767), 1.0f), "триггер нажат — 1");
        Check(Near(Pad::TriggerToFloat(0), 0.5f, 0.02f), "середина триггера — около 0.5");
    }

    std::printf("[gamepad] Раскладка стиков...\n");
    {
        Pad::RawInput r;
        // Стик вверх в SDL — отрицательный Y, но игрок должен идти ВПЕРЁД.
        r.ly = -32767;
        Pad::Intent i = Pad::Map(r);
        Check(i.moveY > 0.9f, "стик вверх = движение вперёд, а не назад");
        Check(Near(i.moveX, 0.0f), "по X движения нет");
        Check(i.active, "ввод считается активным");

        r.ly = 32767;
        i = Pad::Map(r);
        Check(i.moveY < -0.9f, "стик вниз = движение назад");

        Pad::RawInput idle;
        i = Pad::Map(idle);
        Check(!i.active, "покой стиков и курков — не активен");
        Check(Near(i.fire, 0.0f), "в покое огня нет");
        Check(!i.crouch, "в покое не приседаем");
    }

    std::printf("[gamepad] Курки и прицел...\n");
    {
        Pad::RawInput r;
        r.rt = 32767;
        Pad::Intent i = Pad::Map(r);
        Check(Near(i.fire, 1.0f, 0.02f), "RT нажат — полный огонь");
        Check(i.active, "нажатый курок — активный ввод");

        r.rt = -32768;
        r.lt = 32767;
        i = Pad::Map(r);
        Check(Near(i.fire, 0.0f), "RT отпущен — огня нет");
        Check(i.crouch, "LT нажат — присед");

        // Полунажатый курок: аналоговый огонь, а не «нажато/нет».
        r.lt = -32768;
        r.rt = 0;
        i = Pad::Map(r);
        Check(i.fire > 0.3f && i.fire < 0.7f, "полунажатый RT даёт средний огонь");

        r.rx = 32767;
        r.ry = 32767;
        i = Pad::Map(r);
        Check(i.aimX > 0.9f, "правый стик вправо — прицел вправо");
        Check(i.aimY < -0.9f, "правый стик вниз (SDL +Y) — прицел вниз по экрану");
    }

    std::printf("[gamepad] Разные мёртвые зоны для движения и прицела...\n");
    {
        // Полунаклон 0.12: движение ещё «спит» (дрейф стика), а прицел уже
        // должен реагировать — иначе мелкая подводка к голове невозможна.
        Pad::RawInput r;
        r.rx = (int)(0.12f * 32767.0f);
        r.lx = (int)(0.12f * 32767.0f);
        Pad::Intent i = Pad::Map(r);
        Check(Near(i.moveX, 0.0f), "мелкий наклон не двигает персонажа");
        Check(i.aimX > 0.0f, "тот же наклон уже двигает прицел");

        // Явная зона прицела работает как параметр, а не зашита в код.
        i = Pad::Map(r, 0.30f);
        Check(Near(i.aimX, 0.0f), "большая зона прицела гасит мелкий наклон");
    }

    std::printf("[gamepad] Устройство ввода для подсказок...\n");
    {
        Check(Pad::DEVICE_GAMEPAD != Pad::DEVICE_KEYBOARD_MOUSE, "устройства различаются");
        Pad::RawInput r; r.lx = 32767;
        Check(Pad::Map(r).active, "движение стиком переключает подсказки на геймпад");
    }

    if (failures == 0) {
        std::printf("ИТОГО: 6 наборов, 0 провалено — ВСЕ ТЕСТЫ ГЕЙМПАДА ПРОЙДЕНЫ\n");
        return 0;
    }
    std::printf("ИТОГО: провалено проверок: %d\n", failures);
    return 1;
}
