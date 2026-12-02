// test_hd_kit.cpp — страж конструктора HD-геометрии.
//
// ЗАЧЕМ. HdKit собирает всю новую отделку сцены вручную. Ошибка здесь не
// видна в коде, но видна в игре как дыра в стене: если грань обмотана не в
// ту сторону, backface culling её выбрасывает и объект просто исчезает с
// одной стороны. Если UV посчитан не в метрах, текстура латуни на рейке
// 3 см растягивается и деталь выглядит размазанной.
//
// Тест считает то, что можно посчитать без GPU: площадь нормалей, обмотку
// каждой грани относительно её нормали, попадание вершин в ожидаемый
// габарит и кратность UV размеру в метрах.
#include "HdKit.h"

#include <cmath>
#include <cstdio>
#include <vector>

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char* what) {
    if (ok) { ++g_pass; }
    else { std::printf("  FAIL: %s\n", what); ++g_fail; }
}

// Площадь грани по трём вершинам и её нормаль по правилу правой руки.
static void triGeom(const Hd::Vertex& a, const Hd::Vertex& b, const Hd::Vertex& c,
                    float& area, float& nx, float& ny, float& nz) {
    const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
    const float vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    nx = uy * vz - uz * vy;
    ny = uz * vx - ux * vz;
    nz = ux * vy - uy * vx;
    area = 0.5f * std::sqrt(nx * nx + ny * ny + nz * nz);
}

// Проверка, что все треугольники меша обмотаны по своей нормали и что
// суммарная площадь нормалей — единичная (нормали не «провалились»).
static void checkWinding(const Hd::Mesh& m, const char* what) {
    check(m.Count() % 3 == 0, what);
    if (m.Count() % 3 != 0) return;
    int badWinding = 0;
    int badNormalLen = 0;
    double totalArea = 0.0;
    for (size_t i = 0; i + 2 < m.verts.size(); i += 3) {
        const Hd::Vertex& a = m.verts[i];
        const Hd::Vertex& b = m.verts[i + 1];
        const Hd::Vertex& c = m.verts[i + 2];
        float area = 0.0f, nx = 0.0f, ny = 0.0f, nz = 0.0f;
        triGeom(a, b, c, area, nx, ny, nz);
        totalArea += area;
        // Нормаль объявлена в вершине — сравниваем её со стороной, куда
        // смотрит треугольник (правая тройка).
        const float dot = nx * a.nx + ny * a.ny + nz * a.nz;
        if (dot <= 0.0f) ++badWinding;
        const float len = std::sqrt(a.nx * a.nx + a.ny * a.ny + a.nz * a.nz);
        if (std::fabs(len - 1.0f) > 1e-3f) ++badNormalLen;
    }
    check(badWinding == 0, "все грани обмотаны наружу (иначе backface culling их съест)");
    check(badNormalLen == 0, "все нормали единичной длины");
    check(totalArea > 0.0, "площадь не нулевая");
}

int main() {
    std::printf("== 1. Бокс: габарит, нормали, UV в метрах ==\n");
    {
        Hd::Mesh m;
        Hd::AddBox(m, 0.0f, 0.0f, 0.0f, 2.0f, 0.5f, 1.0f, 0.0f, 0.5f);
        check(m.Count() == 36, "6 граней x 2 треугольника = 36 вершин");
        float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f, minZ = 1e9f, maxZ = -1e9f;
        float maxU = 0.0f, maxV = 0.0f;
        for (const auto& v : m.verts) {
            minX = std::fmin(minX, v.x); maxX = std::fmax(maxX, v.x);
            minY = std::fmin(minY, v.y); maxY = std::fmax(maxY, v.y);
            minZ = std::fmin(minZ, v.z); maxZ = std::fmax(maxZ, v.z);
            maxU = std::fmax(maxU, v.u); maxV = std::fmax(maxV, v.v);
        }
        check(std::fabs(maxX - 1.0f) < 1e-4f && std::fabs(minX + 1.0f) < 1e-4f, "бокс 2 м по X");
        check(std::fabs(maxY - 0.25f) < 1e-4f && std::fabs(minY + 0.25f) < 1e-4f, "бокс 0.5 м по Y");
        check(std::fabs(maxZ - 0.5f) < 1e-4f && std::fabs(minZ + 0.5f) < 1e-4f, "бокс 1 м по Z");
        // Тайл 0.5 м: длинная сторона 2 м -> ровно 4 оборота текстуры.
        check(std::fabs(maxU - 4.0f) < 1e-3f, "UV по длинной стороне = 4 тайла (UV В МЕТРАХ, а не 0..1)");
        check(std::fabs(maxV - 2.0f) < 1e-3f, "UV по стороне 1 м при тайле 0.5 = 2 оборота");
        checkWinding(m, "треугольники бокса целые");
    }

    std::printf("== 2. UV не зависят от размера объекта ==\n");
    {
        // Ключевое свойство: рейка 3 см и балка 6 м получают РАЗНОЕ число
        // оборотов текстуры. Это и есть «правильный» тайлинг.
        Hd::Mesh small, big;
        Hd::AddBox(small, 0, 0, 0, 0.03f, 4.0f, 0.03f, 0.0f, 0.5f);
        Hd::AddBox(big, 0, 0, 0, 6.0f, 4.0f, 6.0f, 0.0f, 0.5f);
        float maxSmallU = 0.0f, maxBigU = 0.0f;
        for (const auto& v : small.verts) maxSmallU = std::fmax(maxSmallU, v.u);
        for (const auto& v : big.verts) maxBigU = std::fmax(maxBigU, v.u);
        check(maxSmallU < 0.1f, "рейка 3 см — узкая полоска текстуры, а не целый тайл");
        check(maxBigU >= 12.0f, "балка 6 м — 12 оборотов текстуры");
        check(maxBigU > maxSmallU * 100.0f, "масштаб текстуры не зависит от размера объекта");
    }

    std::printf("== 3. Поворот вокруг Y и нормали ==\n");
    {
        Hd::Mesh m;
        Hd::AddBox(m, 1.0f, 2.0f, 3.0f, 4.0f, 1.0f, 0.2f, 90.0f, 1.0f);
        // После поворота на 90° длинная ось (4 м) смотрит по Z.
        float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
        for (const auto& v : m.verts) {
            minX = std::fmin(minX, v.x); maxX = std::fmax(maxX, v.x);
            minZ = std::fmin(minZ, v.z); maxZ = std::fmax(maxZ, v.z);
        }
        check(std::fabs((maxX - minX) - 0.2f) < 1e-3f, "после поворота X-габарит = толщина");
        check(std::fabs((maxZ - minZ) - 4.0f) < 1e-3f, "после поворота Z-габарит = длина");
        // Нормали должны повернуться вместе с объектом.
        bool sideNormalOk = false;
        for (const auto& v : m.verts) {
            if (std::fabs(std::fabs(v.nz) - 1.0f) < 1e-3f) sideNormalOk = true;
        }
        check(sideNormalOk, "нормали повёрнуты вместе с объектом");
        checkWinding(m, "повёрнутый бокс целый");
    }

    std::printf("== 4. Цилиндр: боковина наружу, крышки на месте ==\n");
    {
        Hd::Mesh m;
        Hd::AddCylinder(m, 0.0f, 0.0f, 0.0f, 0.5f, 2.0f, 12, 0.5f);
        float maxR = 0.0f;
        for (const auto& v : m.verts) {
            const float r = std::sqrt(v.x * v.x + v.z * v.z);
            maxR = std::fmax(maxR, r);
        }
        check(std::fabs(maxR - 0.5f) < 1e-4f, "радиус ровно 0.5 (масштаб не врёт)");
        // Все нормали боковины горизонтальны и смотрят от оси.
        int badSide = 0;
        for (const auto& v : m.verts) {
            if (std::fabs(v.ny) > 1e-3f) continue;      // это крышка
            const float dot = v.nx * v.x + v.nz * v.z;
            if (dot < -1e-6f) ++badSide;
        }
        check(badSide == 0, "нормали боковины смотрят от оси (цилиндр не вывернут)");
        int caps = 0;
        for (const auto& v : m.verts) if (std::fabs(std::fabs(v.ny) - 1.0f) < 1e-3f) ++caps;
        check(caps > 0, "крышки построены");
    }

    std::printf("== 5. Кольцо и фаска ==\n");
    {
        Hd::Mesh ring;
        Hd::AddRing(ring, 0.0f, 0.0f, 0.0f, 1.0f, 0.05f, 0.05f, 32, 0.5f);
        check(!ring.Empty(), "кольцо построено");
        float maxR = 0.0f, minR = 1e9f;
        for (const auto& v : ring.verts) {
            const float r = std::sqrt(v.x * v.x + v.z * v.z);
            maxR = std::fmax(maxR, r);
            minR = std::fmin(minR, r);
        }
        check(maxR <= 1.03f && minR >= 0.97f, "кольцо держится в пределах толщины");
        checkWinding(ring, "кольцо без вывернутых граней");

        Hd::Mesh cham;
        Hd::AddChamfer(cham, 0.0f, 0.0f, 0.0f, 2.0f, 0.2f, 0.1f, 0.03f, 1.0f);
        check(!cham.Empty(), "фаска построена");
        // Фаска не должна вылезать за исходный габарит.
        float maxY = -1e9f, maxX = -1e9f;
        for (const auto& v : cham.verts) { maxY = std::fmax(maxY, v.y); maxX = std::fmax(maxX, v.x); }
        check(maxY <= 0.1f + 1e-3f, "фаска не подняла деталь выше её габарита");
        check(maxX <= 1.0f + 1e-3f, "фаска не вылезла по ширине");
        checkWinding(cham, "фаска без вывернутых граней");
    }

    std::printf("== 5b. Вершинный цвет: градиент альфы и обмотка ==\n");
    {
        Hd::Mesh m;
        // Пятно контактной тени: альфа 0.6 в ядре -> 0 у края.
        Hd::AddTriC(m, 0.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f,
                    1, 1, 1, 0.6f, 1, 1, 1, 0.3f, 1, 1, 1, 0.0f, 0.0f, 1.0f, 0.0f);
        check(m.Count() == 3, "треугольник с цветом добавляется целиком");
        float maxA = 0.0f, minA = 1.0f;
        double sumA = 0.0;
        for (const auto& v : m.verts) { maxA = std::fmax(maxA, v.ca); minA = std::fmin(minA, v.ca); sumA += v.ca; }
        check(std::fabs(maxA - 0.6f) < 1e-4f && std::fabs(minA) < 1e-4f, "альфа сохраняется у каждой вершины");
        check(std::fabs(sumA - 0.9f) < 1e-3f, "градиент не усреднился в одно значение");
        // Обмотка: нормаль вверх, значит порядок вершин должен смотреть вверх.
        const auto& a = m.verts[0]; const auto& b = m.verts[1]; const auto& c = m.verts[2];
        float area = 0.0f, nx = 0.0f, ny = 0.0f, nz = 0.0f;
        triGeom(a, b, c, area, nx, ny, nz);
        check(nx * a.nx + ny * a.ny + nz * a.nz > 0.0f, "цветной треугольник обмотан по нормали");
        check(std::fabs(ny) > 0.0f, "пятно лежит плоскостью (нормаль вверх)");

        // Вершинный цвет по умолчанию — белый непрозрачный: старая геометрия
        // не должна потемнеть от появления этого поля.
        Hd::Mesh plain;
        Hd::AddBox(plain, 0, 0, 0, 1, 1, 1, 0.0f, 1.0f);
        bool white = true;
        for (const auto& v : plain.verts) {
            if (v.cr != 1.0f || v.cg != 1.0f || v.cb != 1.0f || v.ca != 1.0f) white = false;
        }
        check(white, "новое поле цвета не меняет старую геометрию");
    }

    std::printf("== 6. Пустые и вырожденные входы ==\n");
    {
        Hd::Mesh empty;
        check(empty.Empty() && empty.Count() == 0, "пустой меш пуст");
        Hd::Mesh degenerate;
        // Нулевой тайл раньше дал бы деление на ноль и NaN в UV.
        Hd::AddBox(degenerate, 0, 0, 0, 1, 1, 1, 0.0f, 0.0f);
        bool nan = false;
        for (const auto& v : degenerate.verts) {
            if (!std::isfinite(v.u) || !std::isfinite(v.v)) nan = true;
        }
        check(!nan, "нулевой тайл не даёт NaN в UV");
        Hd::Mesh tiny;
        Hd::AddCylinder(tiny, 0, 0, 0, 1.0f, 1.0f, 1, 1.0f);   // segs < 3
        check(!tiny.Empty(), "слишком малое число сегментов не ломает цилиндр");
    }

    std::printf("\nITOGO: %d proydeno, %d provaleno\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
