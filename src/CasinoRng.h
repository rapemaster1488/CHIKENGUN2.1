#pragma once
// ============================================================================
// CasinoRng.h — честный генератор случайных чисел для казино.
//
// Раньше исход рулетки давал rand() % 37 (с сидом от времени, период и
// качество которого не годятся для игры на деньги-фишки), а блэкджек тасовал
// колоду xorshift32 с фиксированным сидом, если таймер не сдвигал его.
//
// Здесь: xoshiro256** (быстрый, период 2^256-1, проходит статистические
// батареи), сид из энтропии ОС, несмещённая выборка диапазона (без
// «modulo bias», который давал бы лишний вес младшим числам 0..36).
// ============================================================================

#include <chrono>
#include <cstdint>
#include <random>

namespace Casino {

class Rng {
public:
    explicit Rng(uint64_t seed = 0x9E3779B97F4A7C15ull) { Seed(seed); }

    // splitmix64 разворачивает один 64-битный сид в полное состояние.
    void Seed(uint64_t seed) {
        for (int i = 0; i < 4; ++i) {
            seed += 0x9E3779B97F4A7C15ull;
            uint64_t z = seed;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            s_[i] = z ^ (z >> 31);
        }
        // Нулевое состояние xoshiro — вырожденное; такого быть не может после splitmix.
        if ((s_[0] | s_[1] | s_[2] | s_[3]) == 0) s_[0] = 1;
    }

    uint64_t Next() {
        const uint64_t result = Rotl(s_[1] * 5, 7) * 9;
        const uint64_t t = s_[1] << 17;
        s_[2] ^= s_[0];
        s_[3] ^= s_[1];
        s_[1] ^= s_[2];
        s_[0] ^= s_[3];
        s_[2] ^= t;
        s_[3] = Rotl(s_[3], 45);
        return result;
    }

    // Равномерно в [0, 1) с 53 битами точности.
    double Unit() { return (double)(Next() >> 11) * (1.0 / 9007199254740992.0); }

    // Равномерно в [0, n) без смещения (отбрасываем «хвост», где modulo неравномерен).
    uint32_t Below(uint32_t n) {
        if (n <= 1) return 0;
        const uint64_t limit = (~uint64_t(0)) - ((~uint64_t(0)) % n);
        uint64_t r;
        do { r = Next(); } while (r >= limit);
        return (uint32_t)(r % n);
    }

private:
    static uint64_t Rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
    uint64_t s_[4];
};

// Сид из энтропии ОС плюс таймер: даже при слабом random_device сиды разных
// запусков не совпадают.
inline uint64_t EntropySeed() {
    std::random_device rd;
    uint64_t hi = rd();
    uint64_t lo = rd();
    const uint64_t clock = (uint64_t)std::chrono::high_resolution_clock::now().time_since_epoch().count();
    return (hi << 32) ^ lo ^ (clock * 0x9E3779B97F4A7C15ull);
}

} // namespace Casino
