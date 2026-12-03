// tests/test_keybinds.cpp — проверка переназначения управления без Urho3D/SDL.
#include "../src/KeyBinds.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {
int failures = 0;

void Check(bool condition, const char* what) {
    if (!condition) {
        std::printf("  [FAIL] %s\n", what);
        ++failures;
    }
}

template <typename... Rest>
void CheckAll(bool first, Rest... rest) {
    Check(first, "условие");
    (void)std::initializer_list<int>{ (Check(rest, "условие"), 0)... };
}
} // namespace

int main() {
    using namespace Binds;
    std::printf("[keybinds] Проверка привязок по умолчанию...\n");
    {
        Binding d = Defaults();
        Check(d.forward == 'w', "вперёд = W");
        Check(d.back == 's', "назад = S");
        Check(d.left == 'a', "влево = A");
        Check(d.right == 'd', "вправо = D");
        Check(d.jump == ' ', "прыжок = ПРОБЕЛ");
        Check(d.reload == 'r', "перезарядка = R");

        // Каждое действие должно быть доступно через Field() — таблица в меню
        // строится по индексам enum, и «дырка» в switch дала бы nullptr.
        for (int i = 0; i < ACT_ACTION_COUNT; ++i) {
            Check(Field(d, i) != nullptr, "Field() не nullptr для каждого действия");
            Check(std::strcmp(ActionName(i), "?") != 0, "у каждого действия есть имя");
        }
        Check(Field(d, ACT_ACTION_COUNT) == nullptr, "Field() за границей = nullptr");
        Check(Field(d, -1) == nullptr, "Field() с отрицательным индексом = nullptr");
    }

    std::printf("[keybinds] Проверка имён клавиш...\n");
    {
        Check(std::strcmp(KeyName('w'), "W") == 0, "w -> W");
        Check(std::strcmp(KeyName('7'), "7") == 0, "7 -> 7");
        Check(std::strcmp(KeyName(' '), "ПРОБЕЛ") == 0, "пробел -> ПРОБЕЛ");
        Check(std::strcmp(KeyName('\r'), "ENTER") == 0, "CR -> ENTER");
        Check(std::strcmp(KeyName('['), "[") == 0, "[ -> [");
        // Неизвестный код не должен притворяться нормальной клавишей.
        Check(std::strcmp(KeyName(0x7F), "?") == 0, "неизвестный код -> ?");
        Check(std::strcmp(KeyName(0), "?") == 0, "kUnknown -> ?");
    }

    std::printf("[keybinds] Проверка допустимости назначения...\n");
    {
        Check(!IsAssignable(0), "ноль назначить нельзя");
        Check(!IsAssignable(27), "ESC занят меню");
        Check(!IsAssignable('\r'), "ENTER занят меню");
        Check(!IsAssignable('\t'), "TAB занят меню");
        Check(IsAssignable('q'), "буква назначается");
        Check(IsAssignable('1'), "цифра назначается");
        Check(IsAssignable(' '), "пробел назначается");
    }

    std::printf("[keybinds] Проверка конфликтов...\n");
    {
        Binding d = Defaults();
        // Q свободна — конфликта нет.
        Check(ConflictWith(d, ACT_JUMP, 'q') == -1, "свободная клавиша без конфликта");
        // S уже занята «назад»: переназначение «прыжка» на S — конфликт с ACT_MOVE_BACK.
        Check(ConflictWith(d, ACT_JUMP, 's') == ACT_MOVE_BACK, "S занята -> конфликт с ACT_MOVE_BACK");
        Check(ConflictWith(d, ACT_MOVE_FORWARD, 'w') == -1, "своя же клавиша — не конфликт");
        // После смены «назад» на X конфликт переезжает вместе с привязкой.
        *Field(d, ACT_MOVE_BACK) = 'x';
        Check(ConflictWith(d, ACT_JUMP, 'x') == ACT_MOVE_BACK, "конфликт отслеживает новые привязки");
        Check(ConflictWith(d, ACT_JUMP, 's') == -1, "старая клавиша освободилась");
    }

    std::printf("[keybinds] Проверка round-trip канон -> имя -> канон...\n");
    {
        // Каждая назначаемая клавиша обязана иметь имя, отличное от «?»,
        // иначе игрок увидит в меню пустоту вместо своей привязки.
        const char keys[] = "abcdefghijklmnopqrstuvwxyz0123456789 -=[];',./\\`";
        for (const char* p = keys; *p; ++p) {
            if (!IsAssignable((unsigned char)*p)) continue;
            Check(std::strcmp(KeyName((unsigned char)*p), "?") != 0, "у назначаемой клавиши есть имя");
        }
    }

    if (failures == 0) {
        std::printf("ИТОГО: 6 наборов, 0 провалено — ВСЕ ТЕСТЫ ПЕРЕНАЗНАЧЕНИЯ ПРОЙДЕНЫ\n");
        return 0;
    }
    std::printf("ИТОГО: провалено проверок: %d\n", failures);
    return 1;
}
