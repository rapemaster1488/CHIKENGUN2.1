#pragma once
// ============================================================================
// RouletteSim.h — физика колеса и шарика. Исход = место, где шарик реально
// остановился, а не число, выбранное заранее.
//
// Модель (градусы и секунды, шаг 1/240 с):
//   • Колесо тормозит трением: ω_w' = -k_w·ω_w.
//   • Шарик на дорожке (радиус 0.66) теряет скорость относительно обода:
//     ω_b' = -(a + b·|v|)·v, где v = ω_b - ω_w. Колесо влияет на исход:
//     по мере торможения оно «отпускает» шарик.
//   • Ниже порога скорости шарик спиралью сходит на кольцо лунок (радиус
//     0.455) и подпрыгивает (вертикальный отскок с коэффициентом e).
//   • На кольце шарик переваливает через перегородки: при малой скорости он
//     может перескочить соседнюю лунку (вероятность растёт при замедлении),
//     иначе отскакивает от перегородки и теряет энергию. Это источник
//     непредсказуемости — как на настоящем колесе.
//   • Шарик останавливается в лунке; короткая доводка в центр лунки, и
//     только потом пауза. Исход = лунка, в которой он остановился.
//
// Траектория пишется кадрами (120 Гц), поэтому анимация проигрывает ровно
// ту же физику, по которой определён результат. Модуль без Urho3D; тесты в
// tests/test_roulette_sim.cpp.
// ============================================================================

#include <algorithm>
#include <cmath>
#include <vector>

#include "CasinoRng.h"
#include "CasinoSim.h"
#include "RouletteWheel3D.h"

namespace RouletteSim {

namespace Params {
constexpr double kStepDeg         = 360.0 / 37.0;  // шаг лунок
constexpr double kDt              = 1.0 / 240.0;   // шаг интегрирования
constexpr int    kFramesPerSec    = 120;           // частота записи траектории
constexpr double kWheelSpinLo     = 230.0;         // стартовая скорость колеса, град/с
constexpr double kWheelSpinHi     = 265.0;
constexpr double kWheelDecay      = 0.66;          // 1/с, трение колеса
constexpr double kBallRelLo       = 700.0;         // стартовая скорость шарика относительно обода
constexpr double kBallRelHi       = 900.0;
constexpr double kTrackA          = 0.55;          // сухое трение дорожки, 1/с
constexpr double kTrackB          = 0.0009;        // квадратичное (воздух), 1/град
constexpr double kDropSpeed       = 190.0;         // ниже этой скорости шарик падает на кольцо
constexpr double kDropTime        = 0.35;          // длительность падения, с
constexpr double kRingK           = 1.6;           // трение на кольце, 1/с
constexpr double kFretRestitution = 0.30;          // доля скорости, сохраняемая при отскоке от перегородки
constexpr double kJumpSpeed       = 120.0;         // ниже этой скорости возможен перескок
constexpr double kJumpMax         = 0.35;          // максимальная вероятность перескока
constexpr double kLockSpeed       = 3.0;           // ниже — шарик считается остановившимся
constexpr double kBounceE         = 0.42;          // коэффициент вертикального отскока
constexpr double kGravity         = 9.81;          // м/с²
constexpr double kHop             = 0.55;          // подскок при входе в лунку, м/с
constexpr double kSnap            = 0.25;          // доводка шарика в центр лунки, с
constexpr double kPause           = 0.35;          // пауза после остановки, с
constexpr double kTimeout         = 8.0;           // предохранитель: принудительная остановка, с
} // namespace Params

struct Frame {
    float t = 0.0f;
    float wheelDeg = 0.0f;    // угол колеса (накопленный, без обёртки)
    float ballRelDeg = 0.0f;  // угол шарика относительно колеса
    float ballAbsDeg = 0.0f;  // угол шарика в системе хаба
    float ballRadius = 0.0f;  // радиус орбиты шарика, м
    float ballY = 0.0f;       // высота центра шарика в локальных координатах хаба, м
    bool  locked = false;     // шарик уже остановился
};

// Удар шарика: для звука и эффектов. События идут по возрастанию времени.
struct Event {
    enum Kind : uint8_t { PARTITION = 0, HOP = 1, BOUNCE = 2, LOCK = 3 };
    float   t = 0.0f;       // момент, с
    Kind    kind = PARTITION;
    float   strength = 0.0f; // скорость удара (м/с для кольца, для лока — 1)
};

struct Track {
    std::vector<Frame> frames; // равномерно по времени, 1/120 с
    std::vector<Event> events; // удары шарика: перегородки, отскоки, посадка
    float lockTime = 0.0f;     // момент остановки шарика
    float duration = 0.0f;     // полная длительность спина (с паузой)
    int   sector = 0;          // индекс лунки на колесе (0..36)
    int   number = 0;          // выпавший номер европейской рулетки
};

inline Track Simulate(Casino::Rng& rng) {
    using namespace Params;
    Track tr;

    double ww = kWheelSpinLo + (kWheelSpinHi - kWheelSpinLo) * rng.Unit(); // скорость колеса
    double W = 0.0;                                                         // угол колеса
    const double phi0 = 360.0 * rng.Unit();                                 // точка запуска шарика
    const double ballRel0 = -(kBallRelLo + (kBallRelHi - kBallRelLo) * rng.Unit());
    double A = W + phi0;          // абсолютный угол шарика
    double wb = ww + ballRel0;    // абсолютная скорость шарика

    enum Phase { TRACK, DROP, RING, SNAP, DONE } phase = TRACK;
    double t = 0.0, phaseT = 0.0;
    double radius = Wheel3D::kBallTrackRadius;
    double y = Wheel3D::kBallTrackY;
    double vz = 0.0, hop = 0.0;    // вертикальный отскок на кольце
    double snapFrom = 0.0, snapTo = 0.0, lockAt = 0.0, endAt = 0.0;
    const double trackR = Wheel3D::kBallTrackRadius, ringR = Wheel3D::kBallPocketRadius;
    const double trackY = Wheel3D::kBallTrackY, pocketY = Wheel3D::kBallPocketY;

    const long long frameEvery = (long long)std::lround(1.0 / (kDt * kFramesPerSec)); // 2 шага
    long long stepIdx = 0;

    auto emit = [&](bool locked) {
        Frame f;
        f.t = (float)t;
        f.wheelDeg = (float)W;
        f.ballRelDeg = (float)(A - W);
        f.ballAbsDeg = (float)A;
        f.ballRadius = (float)radius;
        f.ballY = (float)y;
        f.locked = locked;
        tr.frames.push_back(f);
    };
    emit(false);

    // Предохранитель от зацикливания: даже при странных параметрах выходим.
    const long long maxSteps = (long long)((kTimeout + kSnap + kPause + 1.0) / kDt);
    while (stepIdx < maxSteps) {
        if (phase == DONE && t >= endAt) break;
        const double prevRel = A - W;

        // 1. Колесо тормозит (аналитически, устойчиво при любом шаге).
        ww *= std::exp(-kWheelDecay * kDt);
        W += ww * kDt;

        const double v = wb - ww; // скорость шарика относительно обода

        switch (phase) {
        case TRACK:
            wb += -(kTrackA + kTrackB * std::fabs(v)) * v * kDt;
            if (std::fabs(v) < kDropSpeed) { phase = DROP; phaseT = 0.0; }
            break;
        case DROP: {
            wb += -(kTrackA + kTrackB * std::fabs(v)) * v * kDt;
            phaseT += kDt;
            const double u = std::min(1.0, phaseT / kDropTime);
            const double s = u * u * (3.0 - 2.0 * u);
            radius = trackR + (ringR - trackR) * s;
            y = trackY + (pocketY - trackY) * s;
            if (u >= 1.0) {
                phase = RING;
                radius = ringR; y = pocketY;
                hop = 0.0; vz = kHop; // «клац» шарика в лунки
            }
            break;
        }
        case RING:
            wb += -kRingK * v * kDt;
            vz -= kGravity * kDt;
            hop += vz * kDt;
            if (hop <= 0.0) {
                hop = 0.0;
                if (std::fabs(vz) >= 0.15) tr.events.push_back({(float)t, Event::BOUNCE, (float)std::fabs(vz)});
                vz = (std::fabs(vz) < 0.15) ? 0.0 : -kBounceE * vz;
            }
            y = pocketY + hop;
            break;
        case SNAP: {
            phaseT += kDt;
            const double u = std::min(1.0, phaseT / kSnap);
            const double s = u * u * (3.0 - 2.0 * u);
            A = W + (snapFrom + (snapTo - snapFrom) * s);
            wb = ww;
            if (u >= 1.0) { phase = DONE; endAt = t + kPause; }
            break;
        }
        case DONE:
            A = W + snapTo;     // пауза: шарик сидит в лунке и едет с колесом
            wb = ww;
            break;
        }

        if (phase == TRACK || phase == DROP || phase == RING) A += wb * kDt;

        // 2. Перегородки на кольце: переход через границу лунок.
        if (phase == RING) {
            const double rel = A - W;
            const long long bPrev = (long long)std::floor(prevRel / kStepDeg + 0.5);
            const long long bNow  = (long long)std::floor(rel / kStepDeg + 0.5);
            if (bNow != bPrev) {
                const double speed = std::fabs(wb - ww);
                const double pJump = kJumpMax * std::max(0.0, std::min(1.0, 1.0 - speed / kJumpSpeed));
                if (rng.Unit() >= pJump) {
                    tr.events.push_back({(float)t, Event::PARTITION, (float)speed});
                    // Отскок от перегородки: отражаем шарик назад и теряем энергию.
                    const double boundary = (double)std::max(bPrev, bNow) * kStepDeg - 0.5 * kStepDeg;
                    A = W + (2.0 * boundary - rel);
                    wb = ww - (wb - ww) * kFretRestitution;
                }
                else tr.events.push_back({(float)t, Event::HOP, (float)speed});
                // иначе — перескок в соседнюю лунку
            }
        }

        // 3. Остановка: шарик почти стоит на кольце и вертикальный отскок угас.
        if (phase == RING) {
            const bool settled = std::fabs(wb - ww) < kLockSpeed && hop <= 0.0 && vz == 0.0;
            if (settled || t >= kTimeout) {
                const double lockPhi = A - W;
                const long long k = (long long)std::floor(lockPhi / kStepDeg + 0.5);
                snapFrom = lockPhi;
                snapTo = (double)k * kStepDeg;
                lockAt = t + kDt;
                tr.events.push_back({(float)lockAt, Event::LOCK, 1.0f});
                const long long idx = ((k % 37) + 37) % 37;
                tr.sector = (int)idx;
                tr.number = Casino::kEuropeanWheelOrder[idx];
                tr.lockTime = (float)lockAt;
                phase = SNAP; phaseT = 0.0;
            }
        }

        t += kDt;
        ++stepIdx;
        if (stepIdx % frameEvery == 0) emit(phase == SNAP || phase == DONE);
    }

    tr.duration = (float)endAt;
    t = endAt;
    emit(true);
    return tr;
}

// Состояние в момент t (линейная интерполяция по кадрам).
inline Frame SampleAt(const Track& tr, float t) {
    if (tr.frames.empty()) return Frame{};
    if (t <= 0.0f) return tr.frames.front();
    const Frame& last = tr.frames.back();
    if (t >= last.t) return last;
    const float fpos = t * (float)Params::kFramesPerSec;
    size_t i = (size_t)std::floor(fpos);
    if (i + 1 >= tr.frames.size()) return last;
    const Frame& a = tr.frames[i];
    const Frame& b = tr.frames[i + 1];
    const float u = fpos - (float)i;
    Frame r;
    r.t = t;
    r.wheelDeg = a.wheelDeg + (b.wheelDeg - a.wheelDeg) * u;
    r.ballRelDeg = a.ballRelDeg + (b.ballRelDeg - a.ballRelDeg) * u;
    r.ballAbsDeg = a.ballAbsDeg + (b.ballAbsDeg - a.ballAbsDeg) * u;
    r.ballRadius = a.ballRadius + (b.ballRadius - a.ballRadius) * u;
    r.ballY = a.ballY + (b.ballY - a.ballY) * u;
    r.locked = (t >= tr.lockTime);
    return r;
}

} // namespace RouletteSim
