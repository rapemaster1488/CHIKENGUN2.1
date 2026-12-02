#pragma once

// HdKit.h — конструктор «правильной» геометрии для HD-деталей сцены.
//
// ЗАЧЕМ. Раньше любая мелкая деталь (рейка, поясок, зубчик) делалась отдельной
// нодой со StaticModel: Box.mdl тянется на всю грань, поэтому деталь 3 см и
// деталь 3 м получали ОДИН И ТОТ ЖЕ тайл текстуры — узкая рейка выглядела
// размазанной полосой, а не латунью. Плюс каждая такая деталь = draw call.
//
// ЧТО ДЕЛАЕТ. Собирает геометрию в один буфер (в игре — в один CustomGeometry,
// то есть один draw call на материал) и кладёт UV В МЕТРАХ: один оборот
// текстуры на `tileMeters`. Именно поэтому рейка 3 см получает узкую полоску
// текстуры, а балка 6 м — шесть оборотов: масштаб текстуры перестаёт зависеть
// от размера объекта.
//
// МОДУЛЬ ЧИСТЫЙ. Никакого Urho3D: только float-массивы. Поэтому то, что
// геометрия не вывернута наизнанку, не улетела из зала и что UV посчитаны в
// метрах, проверяет tests/test_hd_kit.cpp без запуска игры.
//
// Про вывернутые грани отдельно: в Urho3D включён backface culling, и грань,
// у которой тройное произведение (u × v) не совпадает с нормалью, просто
// ИСЧЕЗАЕТ с одной стороны. Поэтому обмотка ниже выбирается по знаку
// смешанного произведения, а не «на глаз».

#include <cmath>
#include <vector>

namespace Hd {

struct Vertex {
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    float tx, ty, tz, tw;
    // Вершинный цвет. По умолчанию белый непрозрачный — существующая
    // геометрия от его появления не меняется ни на пиксель.
    float cr = 1.0f, cg = 1.0f, cb = 1.0f, ca = 1.0f;
};

struct Mesh {
    // Резервируем заранее: сцена собирает тысячи вершин, реаллокация на каждом
    // шаге — это лишние копии в момент загрузки уровня.
    explicit Mesh(int reserveVerts = 0) { if (reserveVerts > 0) verts.reserve((size_t)reserveVerts); }
    std::vector<Vertex> verts;
    inline void Clear() { verts.clear(); }
    inline int  Count() const { return (int)verts.size(); }
    inline bool Empty() const { return verts.empty(); }
};

inline constexpr float kPi = 3.14159265358979f;

// Добавить одну грань: центр c, полуоси uu/vv (полуразмеры по u и v), нормаль n.
// hu/hv — полуразмеры в метрах, они же задают UV: hu*2/tile, hv*2/tile.
inline void AddFace(Mesh& m, const float c[3], const float n[3],
                    const float u[3], const float v[3], float hu, float hv, float tileMeters) {
    if (tileMeters <= 1e-4f) tileMeters = 1.0f;
    const float tu = hu * 2.0f / tileMeters;
    const float tv = hv * 2.0f / tileMeters;

    // Обмотка: смешанное произведение (u × v) · n > 0 означает, что обход
    // против часовой стрелки смотрит ПРОТИВ нормали — такую грань снесёт
    // backface culling, поэтому переворачиваем порядок вершин.
    const float crx = u[1] * v[2] - u[2] * v[1];
    const float cry = u[2] * v[0] - u[0] * v[2];
    const float crz = u[0] * v[1] - u[1] * v[0];
    const bool flip = (crx * n[0] + cry * n[1] + crz * n[2]) > 0.0f;

    auto push = [&](float su, float sv, float a, float b) {
        Vertex vt;
        vt.x = c[0] + u[0] * hu * su + v[0] * hv * sv;
        vt.y = c[1] + u[1] * hu * su + v[1] * hv * sv;
        vt.z = c[2] + u[2] * hu * su + v[2] * hv * sv;
        vt.nx = n[0]; vt.ny = n[1]; vt.nz = n[2];
        vt.u = a; vt.v = b;
        vt.tx = u[0]; vt.ty = u[1]; vt.tz = u[2]; vt.tw = 1.0f;
        m.verts.push_back(vt);
    };

    if (!flip) {
        push(-1, -1, 0.0f, 0.0f); push(-1, 1, 0.0f, tv); push(1, 1, tu, tv);
        push(-1, -1, 0.0f, 0.0f); push(1, 1, tu, tv);     push(1, -1, tu, 0.0f);
    } else {
        push(-1, -1, 0.0f, 0.0f); push(1, 1, tu, tv);     push(-1, 1, 0.0f, tv);
        push(-1, -1, 0.0f, 0.0f); push(1, -1, tu, 0.0f);  push(1, 1, tu, tv);
    }
}

// Добавить треугольник с автоматической обмоткой.
// (p1-p0) x (p2-p0) должен смотреть ПО нормали. Если нет — меняем p1 и p2
// местами. Благодаря этому любая примитив-функция ниже не может «вывернуть»
// грань: промах в порядке вершин исправляется здесь, а не в игре.
inline void AddTriAuto(Mesh& m, const float p0[3], const float p1[3], const float p2[3],
                       const float n[3],
                       float u0, float v0, float u1, float v1, float u2, float v2,
                       const float t[3]) {
    const float ax = p1[0] - p0[0], ay = p1[1] - p0[1], az = p1[2] - p0[2];
    const float bx = p2[0] - p0[0], by = p2[1] - p0[1], bz = p2[2] - p0[2];
    const float cx = ay * bz - az * by;
    const float cy = az * bx - ax * bz;
    const float cz = ax * by - ay * bx;
    // (AB x AC) должен смотреть ПО нормали. Отрицательное произведение —
    // значит тройка вершин идёт по часовой стрелке относительно нормали, и
    // грань снесёт backface culling. Меняем местами p1 и p2.
    const bool swap = (cx * n[0] + cy * n[1] + cz * n[2]) < 0.0f;

    auto push = [&](const float p[3], float uu, float vv) {
        Vertex vt;
        vt.x = p[0]; vt.y = p[1]; vt.z = p[2];
        vt.nx = n[0]; vt.ny = n[1]; vt.nz = n[2];
        vt.u = uu; vt.v = vv;
        vt.tx = t[0]; vt.ty = t[1]; vt.tz = t[2]; vt.tw = 1.0f;
        m.verts.push_back(vt);
    };
    push(p0, u0, v0);
    if (swap) { push(p2, u2, v2); push(p1, u1, v1); }
    else      { push(p1, u1, v1); push(p2, u2, v2); }
}

// Треугольник по трём точкам (нормаль и тангент задаются). Удобно для
// «штучных» плоскостей — пятен, наклеек, силуэтов, где UV не важен.
// Тот же треугольник, но с вершинным цветом на каждую вершину. Нужен там,
// где нужен градиент внутри геометрии (мягкие пятна контактных теней):
// один меш с плавной альфой вместо стопки полупрозрачных наложений.
inline void AddTriC(Mesh& m, float x0, float y0, float z0,
                    float x1, float y1, float z1,
                    float x2, float y2, float z2,
                    float cr0, float cg0, float cb0, float ca0,
                    float cr1, float cg1, float cb1, float ca1,
                    float cr2, float cg2, float cb2, float ca2,
                    float nx, float ny, float nz) {
    const float p0[3] = { x0, y0, z0 };
    const float p1[3] = { x1, y1, z1 };
    const float p2[3] = { x2, y2, z2 };
    const float col[3][4] = { {cr0, cg0, cb0, ca0}, {cr1, cg1, cb1, ca1}, {cr2, cg2, cb2, ca2} };
    const float n[3] = { nx, ny, nz };
    // Обмотка — как в AddTriAuto, но с сохранением цвета каждой вершины.
    const float ax = p1[0] - p0[0], ay = p1[1] - p0[1], az = p1[2] - p0[2];
    const float bx = p2[0] - p0[0], by = p2[1] - p0[1], bz = p2[2] - p0[2];
    const float cx = ay * bz - az * by, cy = az * bx - ax * bz, cz = ax * by - ay * bx;
    const bool swap = (cx * n[0] + cy * n[1] + cz * n[2]) < 0.0f;
    const int order[3] = { 0, swap ? 2 : 1, swap ? 1 : 2 };
    for (int k = 0; k < 3; ++k) {
        const int idx = order[k];
        Vertex vt;
        vt.x = p0[0]; vt.y = p0[1]; vt.z = p0[2];
        if (idx == 1) { vt.x = p1[0]; vt.y = p1[1]; vt.z = p1[2]; }
        if (idx == 2) { vt.x = p2[0]; vt.y = p2[1]; vt.z = p2[2]; }
        vt.nx = n[0]; vt.ny = n[1]; vt.nz = n[2];
        vt.u = 0.0f; vt.v = 0.0f;
        vt.tx = 1.0f; vt.ty = 0.0f; vt.tz = 0.0f; vt.tw = 1.0f;
        vt.cr = col[idx][0]; vt.cg = col[idx][1]; vt.cb = col[idx][2]; vt.ca = col[idx][3];
        m.verts.push_back(vt);
    }
}

// Тот же треугольник, но с вершинным цветом. Нужен там, где нужен градиент
// внутри геометрии (мягкие пятна контактных теней): один меш с плавной
// альфой вместо стопки полупрозрачных наложений.
inline void AddTri(Mesh& m, float x0, float y0, float z0,
                   float x1, float y1, float z1,
                   float x2, float y2, float z2,
                   float nx, float ny, float nz,
                   float tx = 1.0f, float ty = 0.0f, float tz = 0.0f) {
    const float p0[3] = { x0, y0, z0 };
    const float p1[3] = { x1, y1, z1 };
    const float p2[3] = { x2, y2, z2 };
    const float n[3] = { nx, ny, nz };
    const float t[3] = { tx, ty, tz };
    AddTriAuto(m, p0, p1, p2, n, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, t);
}

// Прямоугольный блок с центром в (cx,cy,cz), габаритами (sx,sy,sz), поворотом
// вокруг Y и UV в метрах. Это основной «кирпич» HD-декора: рейки, пояса,
// балки, филёнки, ступени.
inline void AddBox(Mesh& m, float cx, float cy, float cz,
                   float sx, float sy, float sz,
                   float yawDeg = 0.0f, float tileMeters = 1.0f) {
    const float ex = sx * 0.5f, ey = sy * 0.5f, ez = sz * 0.5f;
    const float a = yawDeg * kPi / 180.0f;
    const float ca = std::cos(a), sa = std::sin(a);
    // Локальные оси, повёрнутые вокруг Y: X' = (cos, 0, -sin), Z' = (sin, 0, cos).
    const float ax[3] = { ca, 0.0f, -sa };
    const float az[3] = { sa, 0.0f,  ca };
    const float up[3] = { 0.0f, 1.0f, 0.0f };

    // Нормали тоже надо повернуть, иначе освещение «прилипнет» к мировым осям.
    const float nUp[3]     = { 0.0f, 1.0f, 0.0f };
    const float nDown[3]   = { 0.0f, -1.0f, 0.0f };
    const float nRight[3]  = { ax[0], 0.0f, ax[2] };
    const float nLeft[3]   = { -ax[0], 0.0f, -ax[2] };
    const float nFwd[3]    = { az[0], 0.0f, az[2] };
    const float nBack[3]   = { -az[0], 0.0f, -az[2] };

    // Смещение к плоскости грани: проекция полуразмеров на нормаль. Сумма всех
    // полуразмеров (как легко написать по ошибке) отодвинула бы грань на
    // полдиагонали, и блок разъехался бы.
    auto face = [&](const float n[3], const float u[3], const float v[3], float hu, float hv) {
        // Полуразмеры ex/ey/ez заданы вдоль ПОВЁРНУТЫХ осей, поэтому и
        // проекцию берём на них. Сумма |n.x|*ex + |n.z|*ez (мировые оси)
        // разъезжается при повороте: на 90° она даёт длину вместо толщины,
        // и грань улетает на два метра от блока.
        const float off = std::fabs(n[0] * ax[0] + n[1] * ax[1] + n[2] * ax[2]) * ex
                        + std::fabs(n[0] * up[0] + n[1] * up[1] + n[2] * up[2]) * ey
                        + std::fabs(n[0] * az[0] + n[1] * az[1] + n[2] * az[2]) * ez;
        const float fc[3] = { cx + n[0] * off, cy + n[1] * off, cz + n[2] * off };
        AddFace(m, fc, n, u, v, hu, hv, tileMeters);
    };

    face(nUp,    ax, az, ex, ez);
    face(nDown,  ax, az, ex, ez);
    face(nRight, az, up, ez, ey);
    face(nLeft,  az, up, ez, ey);
    face(nFwd,   ax, up, ex, ey);
    face(nBack,  ax, up, ex, ey);
}

// Вертикальный цилиндр (колонна, ножка, кольцо) с UV в метрах: UV по
// окружности — в метрах дуги, чтобы текстура не растягивалась на толстой
// колонне сильнее, чем на тонкой.
inline void AddCylinder(Mesh& m, float cx, float cy, float cz,
                        float radius, float height, int segs = 16,
                        float tileMeters = 1.0f, bool caps = true) {
    if (segs < 3) segs = 3;
    if (tileMeters <= 1e-4f) tileMeters = 1.0f;
    const float hh = height * 0.5f;
    const float circumference = 2.0f * kPi * radius;
    const float vTop = height / tileMeters;
    const float t[3] = { 1.0f, 0.0f, 0.0f };

    for (int i = 0; i < segs; ++i) {
        const float a0 = (float)i / (float)segs * 2.0f * kPi;
        const float a1 = (float)(i + 1) / (float)segs * 2.0f * kPi;
        const float c0 = std::cos(a0), s0 = std::sin(a0);
        const float c1 = std::cos(a1), s1 = std::sin(a1);
        const float u0 = (float)i / (float)segs * circumference / tileMeters;
        const float u1 = (float)(i + 1) / (float)segs * circumference / tileMeters;

        // Боковина: нормаль — середина дуги, чтобы цилиндр не «гранел».
        const float am = (a0 + a1) * 0.5f;
        const float nSide[3] = { std::cos(am), 0.0f, std::sin(am) };
        const float tSide[3] = { -std::sin(am), 0.0f, std::cos(am) };
        const float p0[3] = { cx + c0 * radius, cy - hh, cz + s0 * radius };
        const float p1[3] = { cx + c0 * radius, cy + hh, cz + s0 * radius };
        const float p2[3] = { cx + c1 * radius, cy + hh, cz + s1 * radius };
        const float p3[3] = { cx + c1 * radius, cy - hh, cz + s1 * radius };
        AddTriAuto(m, p0, p1, p2, nSide, u0, 0.0f, u0, vTop, u1, vTop, tSide);
        AddTriAuto(m, p0, p2, p3, nSide, u0, 0.0f, u1, vTop, u1, 0.0f, tSide);

        if (caps) {
            for (int cap = 0; cap < 2; ++cap) {
                const float y = (cap == 0) ? hh : -hh;
                const float ny = (cap == 0) ? 1.0f : -1.0f;
                const float n[3] = { 0.0f, ny, 0.0f };
                const float pc[3] = { cx, cy + y, cz };
                const float q0[3] = { cx + c0 * radius, cy + y, cz + s0 * radius };
                const float q1[3] = { cx + c1 * radius, cy + y, cz + s1 * radius };
                const float uC = radius / tileMeters;
                AddTriAuto(m, pc, q0, q1, n,
                           uC, uC,
                           (c0 * radius + radius) / tileMeters, (s0 * radius + radius) / tileMeters,
                           (c1 * radius + radius) / tileMeters, (s1 * radius + radius) / tileMeters,
                           t);
            }
        }
    }
}

// Горизонтальное кольцо (обод, кант, бордюр): наружная стенка + верхняя и
// нижняя полки. Внутренняя сторона не нужна — её не видно.
inline void AddRing(Mesh& m, float cx, float cy, float cz,
                    float radius, float thickness, float height,
                    int segs = 32, float tileMeters = 1.0f) {
    if (segs < 3) segs = 3;
    if (tileMeters <= 1e-4f) tileMeters = 1.0f;
    const float hh = height * 0.5f;
    const float rOut = radius + thickness * 0.5f;
    const float rIn  = radius - thickness * 0.5f;
    const float circumference = 2.0f * kPi * radius;
    const float vH = height / tileMeters;
    const float vTh = thickness / tileMeters;

    for (int i = 0; i < segs; ++i) {
        const float a0 = (float)i / (float)segs * 2.0f * kPi;
        const float a1 = (float)(i + 1) / (float)segs * 2.0f * kPi;
        const float c0 = std::cos(a0), s0 = std::sin(a0);
        const float c1 = std::cos(a1), s1 = std::sin(a1);
        const float u0 = (float)i / (float)segs * circumference / tileMeters;
        const float u1 = (float)(i + 1) / (float)segs * circumference / tileMeters;
        const float am = (a0 + a1) * 0.5f;
        const float nm[3] = { std::cos(am), 0.0f, std::sin(am) };
        const float tm[3] = { -std::sin(am), 0.0f, std::cos(am) };

        const float o0b[3] = { cx + c0 * rOut, cy - hh, cz + s0 * rOut };
        const float o0t[3] = { cx + c0 * rOut, cy + hh, cz + s0 * rOut };
        const float o1t[3] = { cx + c1 * rOut, cy + hh, cz + s1 * rOut };
        const float o1b[3] = { cx + c1 * rOut, cy - hh, cz + s1 * rOut };
        // Наружная стенка.
        AddTriAuto(m, o0b, o0t, o1t, nm, u0, 0.0f, u0, vH, u1, vH, tm);
        AddTriAuto(m, o0b, o1t, o1b, nm, u0, 0.0f, u1, vH, u1, 0.0f, tm);

        // Верхняя и нижняя полки (нормали вверх/вниз).
        for (int top = 0; top < 2; ++top) {
            const float y = (top == 0) ? hh : -hh;
            const float n[3] = { 0.0f, (top == 0) ? 1.0f : -1.0f, 0.0f };
            const float i0[3] = { cx + c0 * rIn, cy + y, cz + s0 * rIn };
            const float i1[3] = { cx + c1 * rIn, cy + y, cz + s1 * rIn };
            const float g0[3] = { cx + c0 * rOut, cy + y, cz + s0 * rOut };
            const float g1[3] = { cx + c1 * rOut, cy + y, cz + s1 * rOut };
            const float ui0 = (c0 * rIn + radius) / tileMeters, vi0 = (s0 * rIn + radius) / tileMeters;
            const float ui1 = (c1 * rIn + radius) / tileMeters, vi1 = (s1 * rIn + radius) / tileMeters;
            const float uo0 = (c0 * rOut + radius) / tileMeters, vo0 = (s0 * rOut + radius) / tileMeters;
            const float uo1 = (c1 * rOut + radius) / tileMeters, vo1 = (s1 * rOut + radius) / tileMeters;
            const float t[3] = { 1.0f, 0.0f, 0.0f };
            AddTriAuto(m, i0, g0, g1, n, ui0, vi0, uo0, vo0, uo1, vo1, t);
            AddTriAuto(m, i0, g1, i1, n, ui0, vi0, uo1, vo1, ui1, vi1, t);
            (void)vTh;
        }
    }
}

// Наклонная плашка (плинтус с фаской, ступень, жалюзи). Верхняя грань
// наклонена — именно фаска ловит блик и читается как «дорогая» деталь.
inline void AddChamfer(Mesh& m, float cx, float cy, float cz,
                       float sx, float sy, float sz,
                       float chamfer, float tileMeters = 1.0f) {
    if (chamfer <= 0.0f || chamfer * 2.0f >= sy) { AddBox(m, cx, cy, cz, sx, sy, sz, 0.0f, tileMeters); return; }
    const float ey = sy * 0.5f;
    AddBox(m, cx, cy - chamfer * 0.5f, cz, sx, sy - chamfer, sz, 0.0f, tileMeters);
    // Верхняя фаска: плоская плитка чуть уже, с наклонной нормалью.
    const float nz = (sz > sx) ? 0.0f : 0.35f;
    const float nx = (sz > sx) ? 0.35f : 0.0f;
    const float len = std::sqrt(1.0f + 0.1225f);
    const float n[3] = { nx / len, 1.0f / len, nz / len };
    const float u[3] = { 1.0f, 0.0f, 0.0f };
    const float v[3] = { 0.0f, 0.0f, 1.0f };
    const float c[3] = { cx, cy + ey - chamfer * 0.5f, cz };
    AddFace(m, c, n, u, v, sx * 0.5f - chamfer * 0.5f, sz * 0.5f - chamfer * 0.5f, tileMeters);
}

} // namespace Hd
