// tests/test_loc.cpp — разбор таблиц строк и фолбэк переводов без Urho3D.
#include "../src/Loc.h"

#include <cstdio>
#include <string>

namespace {
int failures = 0;
void Check(bool condition, const char* what) {
    if (!condition) { std::printf("  [FAIL] %s\n", what); ++failures; }
}
} // namespace

int main() {
    std::printf("[loc] Коды языков...\n");
    {
        Check(Loc::ParseLang("ru") == Loc::LANG_RU, "ru распознан");
        Check(Loc::ParseLang("en") == Loc::LANG_EN, "en распознан");
        Check(Loc::ParseLang("en-US") == Loc::LANG_EN, "регион en-US сведён к en");
        Check(Loc::ParseLang("de") == Loc::LANG_DE, "de распознан");
        Check(Loc::ParseLang("lv") == Loc::LANG_LV, "lv распознан");
        // Незнакомый код не должен давать «пустой» интерфейс.
        Check(Loc::ParseLang("xx") == Loc::LANG_RU, "неизвестный язык -> русский");
        Check(Loc::ParseLang("") == Loc::LANG_RU, "пустой код -> русский");
        Check(std::string(Loc::LangCode(Loc::LANG_EN)) == "en", "LangCode(en)");
    }

    std::printf("[loc] Разбор файла строк в формате проекта...\n");
    {
        const std::string json =
            "{\n"
            "\t\"quit\":{\"en\":\"Quit\",\"ru\":\"Выйти\"},\n"
            "\t\"play\":{\"en\":\"Play\",\"ru\":\"Играть\",\"de\":\"Spielen\"}\n"
            "}\n";
        Loc::Catalog c;
        Check(c.LoadJson(json), "JSON проекта разобран");
        Check(c.Size() == 2, "две записи");
        Check(c.Translate("quit", Loc::LANG_EN) == "Quit", "quit/en");
        Check(c.Translate("quit", Loc::LANG_RU) == "Выйти", "quit/ru: UTF-8 сохранён");
        Check(c.Translate("play", Loc::LANG_DE) == "Spielen", "play/de");
    }

    std::printf("[loc] Фолбэки...\n");
    {
        Loc::Catalog c;
        c.LoadJson("{\"only_ru\":{\"ru\":\"Только русский\"}}");
        // Нет английского — показываем русский, а не пустую строку.
        Check(c.Translate("only_ru", Loc::LANG_EN) == "Только русский", "фолбэк на русский");
        // Ключа нет вообще — показываем сам ключ, чтобы UI не был пустым.
        Check(c.Translate("missing_key", Loc::LANG_EN) == "missing_key", "фолбэк на ключ");
        Check(c.Translate("", Loc::LANG_RU) == "", "пустой ключ — пустая строка");
    }

    std::printf("[loc] Экранирование и \\u...\n");
    {
        Loc::Catalog c;
        c.LoadJson("{\"esc\":{\"ru\":\"строка \\\"в кавычках\\\"\\nи перевод строки\",\"en\":\"line\\ntab\\there\"}}");
        Check(c.Translate("esc", Loc::LANG_RU) == "строка \"в кавычках\"\nи перевод строки", "экранированные кавычки и \\n");
        Check(c.Translate("esc", Loc::LANG_EN) == "line\ntab\there", "\\t");

        Loc::Catalog u;
        Check(u.LoadJson("{\"cyr\":{\"ru\":\"\\u0412\\u044b\\u0439\\u0442\\u0438\"}}"), "\\u разобран");
        Check(u.Translate("cyr", Loc::LANG_RU) == "Выйти", "\\u0412... -> Выйти");
    }

    std::printf("[loc] Устойчивость к мусору...\n");
    {
        Loc::Catalog c;
        // Обрезанный файл, чужой формат и пустой ввод не должны «падать».
        Check(!c.LoadJson("{\"a\":{\"ru\":\"x\""), "незакрытый объект отвергнут");
        Check(!c.LoadJson("[]"), "массив вместо объекта отвергнут");
        Check(!c.LoadJson(""), "пустая строка отвергнута");
        // После неудачного разбора каталог остаётся рабочим (фолбэк на ключ).
        Check(c.Translate("any", Loc::LANG_EN) == "any", "каталог пригоден после ошибки");
    }

    std::printf("[loc] Повторные ключи не перетирают загруженное...\n");
    {
        Loc::Catalog c;
        c.Add("k", Loc::LANG_RU, "Первый");
        c.Add("k", Loc::LANG_RU, "Второй");   // не должен заменить
        c.Add("k", Loc::LANG_EN, "First");    // должен дополнить
        Check(c.Translate("k", Loc::LANG_RU) == "Первый", "русский не перетёрт");
        Check(c.Translate("k", Loc::LANG_EN) == "First", "английский добавлен");
        Check(c.Size() == 1, "ключ не продублирован");
    }

    if (failures == 0) {
        std::printf("ИТОГО: 6 наборов, 0 провалено — ВСЕ ТЕСТЫ ЛОКАЛИЗАЦИИ ПРОЙДЕНЫ\n");
        return 0;
    }
    std::printf("ИТОГО: провалено проверок: %d\n", failures);
    return 1;
}
