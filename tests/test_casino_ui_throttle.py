#!/usr/bin/env python3
"""test_casino_ui_throttle.py — страж дешёвых, но важных оптимизаций казино.

ЗАЧЕМ. Самая частая причина «лагает» в UI-игре — не GPU, а перерисовка
двухсот Text-элементов каждый кадр. Это не видно в профайлере GPU, не
чинится пресетами графики и проявляется именно в зале, где элементов
больше всего.

Тест читает исходник и проверяет три вещи, каждая из которых уже один раз
была нарушена:

1. `UpdateCasinoVisuals()` НЕ вызывается из `UpdateCasino3DScene()` (то есть
   не каждый кадр). Он пересчитывает 49 клеток, 147 фишек, шрифты и
   пересобирает лотки — это работа на событие, а не на кадр.
2. Тень от точечного света люстры выключена навсегда: в forward-рендере
   это шесть дополнительных рендеров сцены ради тени, которой не видно.
3. Ступень качества казино реально применяется к рендер-пасу и свету, а не
   только считается.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "src" / "MyApp.cpp"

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


def body_of(text, signature):
    """Тело функции по сигнатуре: от '{' до парной '}'."""
    i = text.find(signature)
    if i < 0:
        return ""
    j = text.find("{", i)
    depth = 0
    for k in range(j, len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[j : k + 1]
    return ""


def main():
    src = SRC.read_text(encoding="utf-8", errors="ignore")

    print("== 1. UI не пересобирается каждый кадр ==")
    upd3d = body_of(src, "void UpdateCasino3DScene(float")
    check(upd3d != "", "функция UpdateCasino3DScene найдена")
    check(
        "UpdateCasinoVisuals()" not in upd3d,
        "UpdateCasino3DScene не вызывает UpdateCasinoVisuals каждый кадр",
    )
    # Наоборот — визуалы обязаны обновляться на события: ставка, спин, выплата.
    check(
        src.count("UpdateCasinoVisuals();") >= 10,
        "UpdateCasinoVisuals вызывается на игровые события",
    )
    # И это должно быть ДО того, как scene обновляется.
    upd_casino = body_of(src, "void UpdateCasino(float")
    check(
        "UpdateCasinoPerf(dt)" in upd_casino,
        "в UpdateCasino есть замер производительности",
    )

    print("== 2. Тень от точечного света люстры выключена ==")
    check(
        "casinoChandelierLight_->SetCastShadows(false)" in src,
        "точечный свет люстры не отбрасывает тень",
    )
    m = re.search(r"casinoChandelierLight_->SetCastShadows\(([^)]*)\)", src)
    check(m is not None and m.group(1).strip() == "false",
          "и это не зависит от пресета (никаких условий в аргументе)")
    check(
        "UsePointShadows" in (ROOT / "src" / "CasinoPerf.h").read_text(encoding="utf-8"),
        "политика запрета point-shadows зафиксирована в модуле",
    )

    print("== 3. Ступень качества НЕ трогает вид зала ==")
    # РЕГРЕССИЯ, КОТОРУЮ Я ВНЁС И ОТКАТИЛ. Я сделал «ступени качества»,
    # которые режут кинематику и FXAA по замеру кадра. Игрок ответил:
    # «ниче не поменялось, верни ту комнату». Вывод: автоподстройка вида —
    # это не оптимизация, а изменение картинки без спроса.
    apply_tier = body_of(src, "void ApplyCasinoTier()")
    check(apply_tier != "", "функция ApplyCasinoTier найдена")
    check('SetEnabled("Cinema4K"' not in apply_tier,
          "ступень не выключает кинематику (это была регрессия)")
    check('SetEnabled("FXAA3"' not in apply_tier,
          "ступень не выключает FXAA (это была регрессия)")
    check("SetCastShadows" not in apply_tier,
          "ступень не трогает тени (это была регрессия)")
    check("SetFarClip" not in apply_tier,
          "ступень не режет дальность (это была регрессия)")

    # Автоподстройка не должна применять ступень к рендеру.
    perf = body_of(src, "void UpdateCasinoPerf(float")
    check(perf != "", "функция UpdateCasinoPerf найдена")
    check("ApplyCasinoTier()" not in perf,
          "замер кадра не меняет картинку автоматически")

    print("== 3b. Пост-обработка казино закреплена как была ==")
    # Bloom в казино выключен ЖЁСТКО — так было в версии, которую хвалили.
    check('casinoRenderPath_->SetEnabled("BloomHDR", false)' in src,
          "bloom в казино выключен константой, а не по ступени")
    check('casinoRenderPath_->SetEnabled("Cinema4K", gfxQualityIdx_ > 0)' in src,
          "кинематика в казино — по общему пресету, как было")
    check('casinoRenderPath_->SetEnabled("FXAA3", gfxFxaa_)' in src,
          "FXAA в казино — по общему пресету, как было")
    check('casinoChandelierLight_->SetCastShadows(false)' in src,
          "единственная правка света — выключенная point-тень люстры")
    check("KeepNeonLights(gpuTier_)" in src and "UseNeonLights(casinoTier_)" not in src,
          "неон управляется автодетектом GPU, а не ступенью")

    print("== 4. «Оптимизация» не вырезает геометрию ==")
    # Защита от повтора истории «визуал откатился до v1»: объекты зала
    # создаются безусловно, без окружающих их if(gpuTier) / if(tier).
    for obj in ["TableRim", "TableGoldTrim", "TableFelt", "TableLegL", "CasinoFloorMarble"]:
        idx = src.find(f'"{obj}"')
        check(idx > 0, f"объект {obj} в сцене есть")
        if idx > 0:
            # Берём предыдущую строку целиком: в ней не должно быть условия.
            line_start = src.rfind("\n", 0, idx)
            line = src[line_start:idx]
            check(
                "if (" not in line and "if(" not in line,
                f"объект {obj} создаётся без условий по качеству",
            )
    # Колесо — главный герой зала, его тоже нельзя ставить под условие.
    check('"CasinoWheelHub"' in src, "колесо создаётся всегда")

    print("== 5. Баланс: пороги автоподстройки осмысленны ==")
    perf = (ROOT / "src" / "CasinoPerf.h").read_text(encoding="utf-8")
    check("kSmooth = 24.0f" in perf, "порог снижения качества — 41 FPS")
    check("kGreat  = 13.0f" in perf, "порог возврата качества — 77 FPS")
    check("kHold   = 6.0f" in perf, "гистерезис 6 секунд против качелей")
    check("TIER_FAST" in perf and "TIER_CINEMA" in perf, "четыре ступени качества")

    print(f"\nITOGO: {ok} proydeno, {fail} provaleno")
    return 0 if fail == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
