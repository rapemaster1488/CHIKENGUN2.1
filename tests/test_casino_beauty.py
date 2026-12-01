#!/usr/bin/env python3
"""test_casino_beauty.py — страж «красиво, но не трогая того, что нравится».

ЗАЧЕМ. Игрок сказал: «казино красивое сделай». Предыдущая моя попытка
сделать зал «лучше» закончилась словами «ниче не поменялось, верни ту
комнату, на которую я восхищался». Значит правило такое:

  МОЖНО добавлять детали, которые читаются как деньги
  (буазери, бра, кессоны, подиум, бордюр).

  НЕЛЬЗЯ двигать, убирать или перекрашивать хоть что-то из композиции,
  которую игрок уже одобрил.

Тест проверяет именно это — и падает, если кто-то «улучшит» зал, сдвинув
стол, камеру, колесо или поменяв материалы одобренных объектов.

Второй смысл теста: держать качество в ВЫСОТУ, а не в компромисс. В
репозитории все «4K» текстуры казино на самом деле 1024x1024 (дефолт
TEX_SIZE в build.sh), и это самая дешёвая победа — просто собрать с
--4k. Тест фиксирует, что генератор умеет 4096 и что материал сцены
действительно берётся из HD-набора.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "src" / "MyApp.cpp"
BUILD = ROOT / "build.sh"
GEN = ROOT / "tools" / "gen_textures_4k.cpp"

ok = 0
fail = 0


def check(cond, what):
    global ok, fail
    if cond:
        ok += 1
        print(f"  ok   {what}")
    else:
        fail += 1
        print(f"  FAIL {what}")


def main():
    src = SRC.read_text(encoding="utf-8", errors="ignore")
    build = BUILD.read_text(encoding="utf-8", errors="ignore")
    gen = GEN.read_text(encoding="utf-8", errors="ignore")

    print("== 1. Одобренная композиция не сдвинута ==")
    # Камера зала — тот самый ракурс, который игрок просил вернуть.
    check("casinoCamNode_->SetPosition(Vector3(0.14f, 2.34f, -2.85f))" in src,
          "камера зала на прежнем месте")
    check("casinoCamNode_->LookAt(Vector3(-0.08f, 1.04f, 0.12f))" in src,
          "камера смотрит туда же")
    check("cam->SetFov(50.0f)" in src, "FOV зала не менялся")
    # Стол лучшей версии.
    check('"TableRim",      Vector3(0.0f,   0.88f, 0.0f), Vector3(3.85f, 0.14f, 2.60f)' in src,
          "обод стола на прежнем месте и размере")
    check('"TableFelt", Vector3(0.0f, 0.955f, 0.0f)' in src,
          "сукно на прежнем месте")
    # Колесо: в центре зала, на сукне.
    check("CasinoTable::kWheelX" in src and "CasinoTable::kWheelY" in src,
          "колесо берёт позицию из общей раскладки")

    print("== 2. Материалы одобренных объектов не перекрашены ==")
    # Сукно: матовый бархат, без абсолютных Roughness/Metallic (это уже
    # отдельно проверяет test_pbr_params.py — здесь дублируем ключевое).
    check("feltInlayMat" in src, "сукно из HD-набора")
    check('"MatDiffColor", Vector4(0.94f, 1.00f, 0.96f, 1.0f)' in src,
          "тинт сукна не менялся")
    check('"MatDiffColor", Vector4(1.00f, 0.93f, 0.76f, 1.0f)' in src,
          "тинт латуни не менялся")

    print("== 3. Пост-обработка закреплена как была ==")
    check('casinoRenderPath_->SetEnabled("BloomHDR", false)' in src,
          "bloom в казино выключен (как и было)")
    check('casinoRenderPath_->SetEnabled("Cinema4K", gfxQualityIdx_ > 0)' in src,
          "кинематика по пресету игрока")
    check('casinoRenderPath_->SetEnabled("FXAA3", gfxFxaa_)' in src,
          "FXAA по настройке игрока")

    print("== 4. Добавленное — только статика, без света ==")
    # Новые объекты не должны добавлять источники света: это меняет
    # баланс, а не красоту, и раньше уже привело к «стало хуже».
    beauty_start = src.find("ПАКЕТ «КРАСИВО»")
    check(beauty_start > 0, "пакет деталей в сцене есть")
    if beauty_start > 0:
        beauty = src[beauty_start:beauty_start + 9000]
        check("CreateComponent<Light>" not in beauty,
              "пакет не добавляет источников света")
        check("SetCastShadows(true)" not in beauty,
              "пакет не добавляет тени (дорого и меняет вид)")
        # Каждый новый объект обязан быть плоским декором с явным именем.
        names = re.findall(r'addObj\([^,]+,\s*"([A-Za-z0-9]+)"', beauty)
        check(len(names) >= 20, "деталей действительно много, а не три штуки")
        check(all(n and n[0].isupper() for n in names), "у всех деталей вменяемые имена")

    print("== 5. Качество тянем ВВЕРХ, а не в компромисс ==")
    # Главная дешёвая победа: в репозитории текстуры 1024, а генератор
    # умеет 4096. Это не «перекомпоновка», это просто больше деталей.
    check("TEX_SIZE:-\x31\x30\x32\x34" in build or 'TEX_SIZE:-1024' in build,
          "дефолт сборки — 1024 (это и есть '4K по названию, 1K по факту')")
    check("--4k)" in build and "TEX_SIZE=4096" in build,
          "сборка умеет 4096 одной опцией")
    check("genCasinoFelt4K" in gen and "genCasinoGold4K" in gen,
          "генератор рисует сукно/латунь в любом размере")
    # Материал сцены обязан брать HD-набор, а не фолбэк с плоским цветом.
    check('hdCasinoFelt_ ? SharedPtr<Material>(hdCasinoFelt_->Clone())' in src,
          "сукно клонируется из HD-материала")
    check('hdCasinoGold_ ? SharedPtr<Material>(hdCasinoGold_->Clone())' in src,
          "латунь клонируется из HD-материала")
    check('hdCasinoMahogany_ ? SharedPtr<Material>(hdCasinoMahogany_->Clone())' in src,
          "лак колеса из HD-материала")

    print("== 6. Анизотропия: бесплатная резкость в перспективе ==")
    # На наклонном сукне и полу 1x-фильтрация мылит текстуру уже в 2 м.
    check("SetDefaultTextureAnisotropy" in src, "анизотропия применяется")
    check("SetTextureAnisotropy(aniso)" in src, "и обновляется при смене настроек")

    print(f"\nITOGO: {ok} proydeno, {fail} provaleno")
    return 0 if fail == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
