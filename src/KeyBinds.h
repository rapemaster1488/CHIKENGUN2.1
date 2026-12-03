#pragma once

// KeyBinds.h — переназначение управления.
//
// Проблема, которую решает модуль: раскладко-независимый ввод уже был
// (src/KeyboardMap.h), но сами привязки были захардкожены, поэтому игрок с
// AZERTY/Dvorak или непривычной раскладкой не мог ничего изменить.
//
// Здесь только данные и арифметика: какая игровая команда какой канонической
// клавишей управляет (канон = ASCII, как SDLK_*; см. Keys::CanonicalFromScancode).
// Модуль не знает про Urho3D и SDL, поэтому проверяется обычным unit-тестом
// (tests/test_keybinds.cpp) без окна, GPU и аудио.
//
// Названия клавиш для UI держим здесь же: одна таблица на весь проект, иначе
// экран настроек и подсказки в HUD начинают расходиться.

#include <cstddef>

namespace Binds {

// Игровые команды, которые имеет смысл менять. Порядок = порядок строк в меню.
enum Action {
    ACT_MOVE_FORWARD = 0,
    ACT_MOVE_BACK,
    ACT_MOVE_LEFT,
    ACT_MOVE_RIGHT,
    ACT_JUMP,
    ACT_RELOAD,
    ACT_ACTION_COUNT
};

struct Binding {
    int forward;
    int back;
    int left;
    int right;
    int jump;
    int reload;
};

// Значения по умолчанию: WASD + Space + R. Совпадают с тем, что игра делала
// до появления модуля, — обновление ничего не ломает у текущих игроков.
inline Binding Defaults() {
    Binding b;
    b.forward = 'w';
    b.back    = 's';
    b.left    = 'a';
    b.right   = 'd';
    b.jump    = ' ';
    b.reload  = 'r';
    return b;
}

// Доступ к полю по индексу строки меню (без массива-дублёра, который легко
// рассинхронизировать с enum при добавлении действия).
inline int* Field(Binding& b, int action) {
    switch (action) {
    case ACT_MOVE_FORWARD: return &b.forward;
    case ACT_MOVE_BACK:    return &b.back;
    case ACT_MOVE_LEFT:    return &b.left;
    case ACT_MOVE_RIGHT:   return &b.right;
    case ACT_JUMP:         return &b.jump;
    case ACT_RELOAD:       return &b.reload;
    default:               return nullptr;
    }
}

inline const int* Field(const Binding& b, int action) {
    return Field(const_cast<Binding&>(b), action);
}

inline const char* ActionName(int action) {
    switch (action) {
    case ACT_MOVE_FORWARD: return "Вперёд";
    case ACT_MOVE_BACK:    return "Назад";
    case ACT_MOVE_LEFT:    return "Влево";
    case ACT_MOVE_RIGHT:   return "Вправо";
    case ACT_JUMP:         return "Прыжок";
    case ACT_RELOAD:       return "Перезарядка";
    default:               return "?";
    }
}

// Человекочитаемое имя канонической клавиши. Для неизвестного кода возвращаем
// «?», а не пустую строку: игрок должен видеть, что привязка битая.
inline const char* KeyName(int canonical) {
    if (canonical >= 'a' && canonical <= 'z') {
        // Верхний регистр без <cctype>: toupper локале-зависим и для одиночного
        // символа это лишняя зависимость.
        static const char names[26][2] = {
            "A","B","C","D","E","F","G","H","I","J","K","L","M",
            "N","O","P","Q","R","S","T","U","V","W","X","Y","Z"
        };
        return names[canonical - 'a'];
    }
    if (canonical >= '1' && canonical <= '9') {
        static const char digits[9][2] = { "1","2","3","4","5","6","7","8","9" };
        return digits[canonical - '1'];
    }
    switch (canonical) {
    case '0':  return "0";
    case ' ':  return "ПРОБЕЛ";
    case '\r': return "ENTER";
    case 27:   return "ESC";
    case '\t': return "TAB";
    case '\b': return "BACKSPACE";
    case '-':  return "-";
    case '=':  return "=";
    case '[':  return "[";
    case ']':  return "]";
    case ';':  return ";";
    case '\'': return "'";
    case ',':  return ",";
    case '.':  return ".";
    case '/':  return "/";
    case '\\': return "\\";
    case '`':  return "`";
    default:   return "?";
    }
}

// Можно ли назначить клавишу на действие. Отсекаем коды, которые движок не
// сможет вернуть обратно в канон (0), и клавиши, занятые меню/системой.
inline bool IsAssignable(int canonical) {
    if (canonical == 0) return false;          // Keys::kUnknown
    if (canonical == 27) return false;         // ESC — выход из меню
    if (canonical == '\r' || canonical == '\t') return false;  // ENTER/TAB — навигация
    return true;
}

// Конфликт привязок: одно и то же действие не должно висеть на двух клавишах.
// Возвращает индекс «другого» действия или -1. Игроку показываем это сразу,
// иначе он меняет «вперёд» на S и получает два действия на одной клавише.
inline int ConflictWith(const Binding& b, int action, int canonical) {
    for (int i = 0; i < ACT_ACTION_COUNT; ++i) {
        if (i == action) continue;
        const int* other = Field(b, i);
        if (other && *other == canonical) return i;
    }
    return -1;
}

} // namespace Binds
