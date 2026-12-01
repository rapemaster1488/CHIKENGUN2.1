#pragma once

// CasinoBatch.h — слияние статичных объектов зала в батчи по материалу.
//
// ЗАЧЕМ. В казино ~118 объектов, почти все — боксы и цилиндры с общими
// материалами. Каждый StaticModel = отдельный draw call, отдельная
// матрица, отдельная проверка вOctree. Сами по себе 118 вызовов для
// дискретки не проблема, но: (а) на встроенных GPU каждый вызов — это
// переключение состояния, (б) теневой проход удваивает их, (в) мобильные
// драйверы на 300+ вызовах начинают заметно тормозить.
//
// ЧТО ДЕЛАЕМ. Объекты, которые НИКОГДА не двигаются (стены, пол, потолок,
// колонны, плинтусы, балюстрада, картины), сливаются в один меш на
// материал: вместо N вызовов — один. Всё, что анимировано (колесо, шарик,
// фишки, люстра, блэкджет, карты) НЕ трогается: их нельзя запекать.
//
// ПОЧЕМУ НЕ ИНСТАНСИНГ. Встроенного instancing в StaticModel Urho3D 1.9
// нет (проверено по заголовкам: ни SetInstanceCount, ни per-instance
// буферов). Писать свой шейдерный путь — это отдельный рендер-пас, риск
// сломать PBR и освещение ради ~50 вызовов, которые и так не являются
// узким местом. Слияние даёт тот же эффект без нового кода шейдеров.
//
// ТИНТЫ. У сцены много клонов одного материала с разным MatDiffColor
// (каждая колонна чуть светлее). Если слить их с одним материалом, они
// станут одинаковыми. Поэтому слияние идёт ПО ПАРЕ (исходный материал +
// оттенок): объекты с одинаковым тинтом сливаются, с разным — нет. Это
// сохраняет вид до последнего блика и всё равно убирает большинство
// вызовов: тинтов всего 5-6 на весь зал.
//
// МОДУЛЬ ЧИСТЫЙ. Никакого Urho3D: он собирает списки «что с чем сливать»
// и пересчитывает трансформы, а применение к мешам делает MyApp.cpp.
// Поэтому логику (какие объекты сливаются, сколько вызовов сэкономлено,
// не потерялся ли объект) проверяет тест без запуска игры.
#include <cmath>
#include <cstring>

namespace CasinoBatch {

constexpr int kMaxItems = 512;      // объектов в одном зале
constexpr int kMaxGroups = 128;     // групп слияния

// Минимальная трансформация объекта: позиция, поворот вокруг Y (у сцены
// казино все объекты либо без поворота, либо повёрнуты вокруг Y/осей),
// масштаб. Полная кватернионная математика здесь не нужна: если у объекта
// нестандартный поворот, его проще НЕ сливать, чем тащить матрицы.
struct Transform {
    float px, py, pz;
    float yawDeg;        // поворот вокруг Y
    float sx, sy, sz;    // масштаб (у сцены он задаётся размером бокса)
    bool  standard;      // false — поворот не вокруг Y, объект не сливаем
};

// Один объект-кандидат.
struct Item {
    const char* name;    // для отладки и для теста «ничего не потеряли»
    int   mesh;          // 0 box, 1 cylinder, 2 sphere — тип примитива
    int   material;      // индекс материала (в игре — указатель, замапленный в id)
    float tintR, tintG, tintB;   // MatDiffColor.rgb (для группировки по тинту)
    Transform xform;
    bool  dynamic;       // true — анимируется, сливать НЕЛЬЗЯ
    bool  castsShadow;
    int   group;         // -1 пока не назначена
};

// Итог слияния.
struct Group {
    int mesh;
    int material;
    float tintR, tintG, tintB;
    bool castsShadow;
    int items[kMaxItems];
    int count;
};

struct Plan {
    Group groups[kMaxGroups];
    int groupCount;
    int mergedItems;     // сколько объектов попадёт в батчи
    int keptDynamic;     // сколько осталось отдельными (анимация)
    int drawCallsBefore; // = всего объектов
    int drawCallsAfter;  // = группы + динамика
};

// Тинты считаются «одинаковыми», если отличаются не больше чем на 1/32:
// глаз не различит, а группировка станет на порядок эффективнее.
inline bool SameTint(float ar, float ag, float ab, float br, float bg, float bb) {
    const float eps = 1.0f / 32.0f;
    return std::fabs(ar - br) <= eps && std::fabs(ag - bg) <= eps &&
           std::fabs(ab - bb) <= eps;
}

// Построить план слияния. Ничего не мутирует: заполняет plan и проставляет
// item.group/index.
inline Plan BuildPlan(Item* items, int n) {
    Plan plan;
    plan.groupCount = 0;
    plan.mergedItems = 0;
    plan.keptDynamic = 0;
    plan.drawCallsBefore = n;
    plan.drawCallsAfter = 0;

    for (int i = 0; i < n; ++i) items[i].group = -1;

    // 1. Динамику оставляем как есть. Это не потеря производительности:
    //    анимированных объектов пара десятков, и они всё равно обновляются.
    int dynamicCount = 0;
    for (int i = 0; i < n; ++i) {
        if (!items[i].dynamic) continue;
        ++dynamicCount;
    }

    // 2. Статику группируем по (меш, материал, тинт, тень).
    for (int i = 0; i < n; ++i) {
        Item& it = items[i];
        if (it.dynamic) continue;
        // Нестандартный поворот не сливаем: иначе геометрия разъедется.
        if (!it.xform.standard) continue;

        int g = -1;
        for (int k = 0; k < plan.groupCount; ++k) {
            Group& gr = plan.groups[k];
            if (gr.mesh != it.mesh) continue;
            if (gr.material != it.material) continue;
            if (gr.castsShadow != it.castsShadow) continue;
            if (!SameTint(gr.tintR, gr.tintG, gr.tintB, it.tintR, it.tintG, it.tintB)) continue;
            g = k;
            break;
        }
        if (g < 0) {
            if (plan.groupCount >= kMaxGroups) continue;   // переполнение — оставляем отдельно
            g = plan.groupCount++;
            Group& gr = plan.groups[g];
            gr.mesh = it.mesh;
            gr.material = it.material;
            gr.tintR = it.tintR; gr.tintG = it.tintG; gr.tintB = it.tintB;
            gr.castsShadow = it.castsShadow;
            gr.count = 0;
        }
        Group& gr = plan.groups[g];
        if (gr.count >= kMaxItems) continue;
        gr.items[gr.count++] = i;
        it.group = g;
        ++plan.mergedItems;
    }

    // 3. Считаем, сколько вызовов осталось: группы + всё, что не слилось
    //    (динамика, нестандартные повороты, переполнение).
    int unmergedStatic = 0;
    for (int i = 0; i < n; ++i) {
        if (items[i].group < 0) ++unmergedStatic;
    }
    plan.keptDynamic = unmergedStatic;
    plan.drawCallsAfter = plan.groupCount + unmergedStatic;
    (void)dynamicCount;
    return plan;
}

// Экономия вызовов в процентах — для телеметрии и для теста.
inline int SavedPercent(const Plan& p) {
    if (p.drawCallsBefore <= 0) return 0;
    const int saved = p.drawCallsBefore - p.drawCallsAfter;
    return saved * 100 / p.drawCallsBefore;
}

// ── Пересчёт вершин ────────────────────────────────────────────────────────
// Бокс задаётся размером (как в сцене: scale = габариты), поэтому вершины
// примитива лежат в [-0.5, 0.5] и умножаются на масштаб, поворачиваются
// вокруг Y и сдвигаются. Эти функции повторяют то, что делает движок, но
// без матриц — их достаточно для проверки, что батч встал на место.
inline void LocalToWorld(const Transform& t, float lx, float ly, float lz,
                         float& wx, float& wy, float& wz) {
    const float sx = lx * t.sx, sy = ly * t.sy, sz = lz * t.sz;
    const float a = t.yawDeg * 3.14159265f / 180.0f;
    const float c = std::cos(a), s = std::sin(a);
    // Поворот вокруг Y: x' = x*c + z*s, z' = -x*s + z*c
    wx = t.px + sx * c + sz * s;
    wy = t.py + sy;
    wz = t.pz - sx * s + sz * c;
}

// Границы батча — чтобы тест мог проверить, что при слиянии объекты не
// «улетели» из зала.
struct Bounds {
    float minX, minY, minZ, maxX, maxY, maxZ;
};

inline Bounds EmptyBounds() {
    Bounds b;
    b.minX = b.minY = b.minZ = 1e9f;
    b.maxX = b.maxY = b.maxZ = -1e9f;
    return b;
}

inline void ExpandBounds(Bounds& b, const Transform& t, int mesh) {
    // Радиус примитива в локальных координатах: бокс — 0.5 по каждой оси,
    // цилиндр/сфера — тоже 0.5 (масштаб задаёт габарит).
    (void)mesh;
    const float corners[8][3] = {
        { -0.5f, -0.5f, -0.5f }, { -0.5f, -0.5f, 0.5f },
        { -0.5f,  0.5f, -0.5f }, { -0.5f,  0.5f, 0.5f },
        {  0.5f, -0.5f, -0.5f }, {  0.5f, -0.5f, 0.5f },
        {  0.5f,  0.5f, -0.5f }, {  0.5f,  0.5f, 0.5f },
    };
    for (int i = 0; i < 8; ++i) {
        float wx, wy, wz;
        LocalToWorld(t, corners[i][0], corners[i][1], corners[i][2], wx, wy, wz);
        if (wx < b.minX) b.minX = wx;
        if (wx > b.maxX) b.maxX = wx;
        if (wy < b.minY) b.minY = wy;
        if (wy > b.maxY) b.maxY = wy;
        if (wz < b.minZ) b.minZ = wz;
        if (wz > b.maxZ) b.maxZ = wz;
    }
}

} // namespace CasinoBatch
