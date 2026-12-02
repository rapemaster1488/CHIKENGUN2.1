#!/usr/bin/env python3
"""test_arena_static.py — страж «арена легче, но ничего не съехало».

ЗАЧЕМ. Батчинг арены — самая рискованная правка из всех: балкон из 84 нод и
ворота сливаются в несколько мешей, значит меняются координаты (узел больше не
сдвигает детей — всё считается в мире), теряется узел-родитель, и любая
арифметика с `half` уезжает молча. В игре это видно как «балкон висит в
воздухе» или «ворота на два метра в стороне», а до игры — только тестом.

ЧТО ПРОВЕРЯЕТСЯ:
  1. Батч реально есть (иначе «оптимизация» — это просто выключенная сцена).
  2. Координаты балкона прежние: z = -half + 6, y = 4.5 / 5.5, шаг 14 сегментов.
  3. Коллайдеры ворот и опор остались отдельно (батч их не «проглотил»).
  4. Анимированные объекты (площадки спавна, голограмма) в батч НЕ попали.
  5. Контактные тени — unlit с альфой, без записи в depth.
  6. Композиция арены не тронута: размеры карты, высота стен, солнце.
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


def section(src, start_marker, end_marker):
    a = src.find(start_marker)
    b = src.find(end_marker, a + 1)
    return src[a:b] if a >= 0 and b > a else ""


def main():
    src = SRC.read_text(encoding="utf-8", errors="ignore")

    print("== 1. Батч статики существует и реально используется ==")
    check("struct StaticBatch" in src, "есть структура батча «материал + меш»")
    check("auto batchBox" in src and "auto flushBatches" in src,
          "есть накопление и выгрузка")
    check('flushBatches("ArenaStaticBatch")' in src, "батч выгружается в сцену")
    structs = section(src, "void CreateStructures()", "void UpdateAnimatedDecor")
    check(structs.count("batchBox(") >= 10,
          f"в батч идёт много объектов ({structs.count('batchBox(')} вызовов)")
    # Balкон больше не собирается как узел-родитель: он в мировых координатах.
    check('CreateChild("Catwalk")' not in structs,
          "узел-родитель балкона убран (координаты мировые)")

    print("== 2. Геометрия балкона на прежнем месте ==")
    # Эти числа — не «красивые», а те, что были: высота настила 4.5, перила
    # 5.5, стойки 5.0, подсветка 4.3, отступ от северной стены 6 м.
    check("const float catZ = -half + 6.0f;" in structs, "балкон на 6 м от северной стены")
    check("Vector3(x, 4.5f, catZ)" in structs, "настил на высоте 4.5")
    check("Vector3(x, 5.5f, catZ + 2.9f)" in structs and "Vector3(x, 5.5f, catZ - 2.9f)" in structs,
          "перила на 5.5 с обоих краёв")
    check("5.0f, catZ + 2.9f" in structs, "стойки перил на 5.0")
    check("Vector3(x, 4.3f, catZ + 2.9f)" in structs, "подсветка под балконом на 4.3")
    check("const int catSegments = 14;" in structs, "14 сегментов, как было")
    check("Vector3(catStep + 0.4f, 0.3f, 6.0f)" in structs, "габариты настила те же")

    print("== 3. Коллайдеры не потерялись при слиянии ==")
    check(structs.count("AddBoxCollider(Vector3(-5.2f, 3.0f, gz)") == 1, "коллайдер левой стойки ворот")
    check(structs.count("AddBoxCollider(Vector3( 5.2f, 3.0f, gz)") == 1, "коллайдер правой стойки ворот")
    check("AddBoxCollider(towers[i] + Vector3(0, 1.5f, 0)" in structs,
          "коллайдеры опор мишеней на месте")
    check("AddBoxCollider(Vector3(0, 1.5f, -15.0f)" in structs,
          "коллайдер постамента центральной мишени на месте")

    print("== 4. Анимированное в батч не попало ==")
    # Площадки спавна крутятся (AnimatedDeco), голограмма вращается. Если их
    # запечь в меш, они замрут — это и есть та самая «оптимизация, которая
    # убила вид».
    tail = structs[structs.find("flushBatches(\"ArenaStaticBatch\")"):]
    check('CreateChild("SpawnPad")' in tail, "площадки спавна создаются после выгрузки батча")
    check("animatedDeco_.Push(d)" in tail, "они по-прежнему анимируются")
    check('CreateChild("Holo")' in structs, "голограмма осталась отдельной нодой")

    print("== 5. Контактные тени — бесплатные в кадре ==")
    # Тени вынесены в общий хелпер: один и тот же вид пятна в арене, казино и
    # парной. Проверяем и сам хелпер, и то, что арена его использует.
    blob = section(src, "static void AddShadowBlob", "void EmitShadowBlobs")
    emit = section(src, "void EmitShadowBlobs", "void BuildContactShadows")
    arena_shadow = section(src, "void BuildContactShadows()", "void CreateMaterials()")
    check(blob != "" and emit != "", "хелперы пятна и выгрузки существуют")
    check("DiffVColUnlitAlpha.xml" in emit,
          "техника с вершинной альфой (иначе градиент не работает)")
    check("AddTriC(" in blob, "альфа задаётся по кольцам — пятно мягкое")
    check("0.62f * (1.0f - t) * (1.0f - t)" in blob, "затухание квадратичное, а не ступенькой")
    check("GameConstants::FLOOR_Y + 0.012f" in arena_shadow,
          "пятно лежит чуть выше пола (иначе z-fighting с плиткой)")
    check("BuildContactShadows();" in src, "тени вызываются при создании сцены")
    # Один меш на всю арену, а не нода на каждый объект.
    check('EmitShadowBlobs(scene_, spot, "ContactShadows")' in arena_shadow,
          "все пятна арены — один draw call")

    print("== 6. Композиция арены не тронута ==")
    check("constexpr int ARENA_SIZE = 64;" in src, "размер карты прежний")
    check("const float wallHeight = 9.5f;" in src, "высота стен прежняя")
    check("Vector3(-0.58f, -0.50f, -0.52f).Normalized()" in src, "солнце на прежнем направлении")
    check("SetColor(Color(1.0f, 0.88f, 0.68f, 1.0f))" in src, "цвет солнца прежний")
    # Периметр — тоже аддитив, камера/спавн игрока не должны были поехать.
    check("PLAYER_SPEED = 8.0f" in src, "скорость игрока прежняя")

    print(f"\nITOGO: {ok} proydeno, {fail} provaleno")
    return 0 if fail == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
