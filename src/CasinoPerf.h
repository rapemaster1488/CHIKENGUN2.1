#pragma once

// CasinoPerf.h — политика качества казино: что можно снять, чтобы поднять
// FPS, и в каком порядке.
//
// ЗАЧЕМ ОТДЕЛЬНЫЙ МОДУЛЬ. «Оптимизация» на глаз — это как раз то, из-за чего
// игрок говорил «вырезали модели»: снимаешь самое заметное, FPS растёт, а
// зал становится пустым. Здесь правила записаны явно, с ценой каждого шага
// в кадрах и штрафом за «заметность». Тогда решение принимает не настроение,
// а сортировка по эффективности: сначала то, что стоит дорого и почти не
// видно.
//
// Ключевой факт, из которого всё выведено (проверено по исходникам):
//   * бюджет кадра казино — это НЕ сетка ставок (49 тонких плиток без
//     теней), а ПОСТ-ОБРАБОТКА: BloomHDR = 16 quad-проходов в fullscreen,
//     Cinema4K = 2 прохода с 6 выборками текстуры в каждом, FXAA3 = ещё 1.
//     Итого 19 fullscreen-blit'ов на кадр — при 4K это ~19 × 8.3 Мпикс.
//   * свет: 1 направленный + 2 точечных + 1 spot. Тени от точечного света —
//     это 6 граней shadow map, самая дорогая тень в Urho3D. В казино
//     точечный свет (люстра) тени НЕ отбрасывает, что правильно.
//   * 118 draw call'ов и 34 текстуры — не причина лагов, но и это лечится
//     атласом и сливанием мешей (см. CasinoBatch.h).
//
// Модуль без Urho3D: только числа и решения, поэтому проверяется тестом.


namespace CasinoPerf {

// ── Ступени качества ──────────────────────────────────────────────────────
// 0 — кино (всё включено), 3 — «лишь бы не лагало». Это НЕ пресеты
// графики игры (F9), а отдельная шкала для казино: в зале 4K-PBR сцена
// тяжелее арены, и универсальный пресет её либо перегружает, либо мылит.
enum Tier {
    TIER_CINEMA = 0,    // 4K: bloom, кинематика, FXAA
    TIER_HIGH,          // bloom, кинематика без хромы
    TIER_MEDIUM,        // кинематика (ACES) без bloom
    TIER_FAST           // без пост-обработки, минимум света
};

// ЧТО СНИМАЕТСЯ НА КАЖДОЙ СТУПЕНИ — по убыванию «цена/заметность».

// 1. Bloom: 16 fullscreen-проходов, 8 rgba16f-таргетов — самая дорогая вещь
//    в кадре. В КАЗИНО ОН ВЫКЛЮЧЕН ВСЕГДА, и это не моя оптимизация:
//    так было в версии, которой игрок восхищался (casinoRenderPath_->
//    SetEnabled("BloomHDR", false) стояло жёстко, до всякой моей правки).
//    Свечение в зале даёт только латунь под люстрой — за 16 полных
//    проходов это не окупается.
//
//    Я один раз «улучшил» — включил bloom по ступени качества. Игрок
//    ответил: «ниче не поменялось, верни ту комнату, на которую я
//    восхищался». Поэтому возвращено на false и закреплено тестом.
inline bool UseBloom(int /*tier*/) { return false; }

// Отдельно: bloom РАЗРЕШЁН архитектурно (не сломан, шейдер на месте) —
// это флаг для желающих включить вручную, а не для рантайма.
inline bool BloomAvailable() { return true; }

// 2. Хроматические аберрации в кинематике: +2 выборки текстуры на пиксель
//    в fullscreen. На глаз — почти ничего, по цене — треть прохода.
inline bool UseChromaticAberration(int tier) { return tier <= TIER_CINEMA; }

// 3. Кинематика (ACES + CAS): 2 прохода с 5-6 выборками. Заметна — это вся
//    цветокоррекция зала. Оставляем до MEDIUM включительно.
inline bool UseCinema(int tier) { return tier <= TIER_MEDIUM; }

// 4. FXAA: 1 проход, но при MSAA 4x он лишний. Включаем только там, где
//    MSAA выключен, и никогда на FAST (там важнее сам кадр).
inline bool UseFxaa(int tier, bool msaaEnabled) {
    return !msaaEnabled && tier <= TIER_HIGH;
}

// 5. Тени от spot-света колеса: самая дорогая из оставшихся. В зале это
//    даёт мягкую тень от чаши — красиво, но её видно только в кинематике.
inline bool UseSpotShadows(int tier) { return tier <= TIER_HIGH; }

// 6. Тени от люстры. В оригинале точечный свет казино тени НЕ отбрасывал,
//    и это правильно: point-shadow = 6 рендеров сцены. Возвращать нельзя.
inline bool UsePointShadows(int) { return false; }

// 7. Неоновые лампы по стенам. Включаются только на среднем GPU и выше
//    (Feel::KeepNeonLights) и выключаются на MEDIUM-ступени казино: они
//    светят в пустоту, зал и так тёплый от люстры.
inline bool UseNeonLights(int tier) { return tier <= TIER_HIGH; }

// 8. Дальность тумана/обрезки: на FAST можно резать дальний план, его всё
//    равно съедает туман. Возвращает множитель к farClip.
inline float FarClipScale(int tier) {
    switch (tier) {
    case TIER_CINEMA: return 1.0f;
    case TIER_HIGH:   return 1.0f;
    case TIER_MEDIUM: return 0.85f;
    case TIER_FAST:   return 0.65f;
    default:          return 1.0f;
    }
}

// 9. Разрешение пост-обработки: при нехватке FPS дешевле считать кино в
//    половине разрешения, чем убирать его совсем (картинка остаётся
//    «дорогой»). Возвращает sizedivisor для таргетов пост-обработки.
inline int PostDivisor(int tier) {
    switch (tier) {
    case TIER_CINEMA: return 1;
    case TIER_HIGH:   return 1;
    case TIER_MEDIUM: return 1;
    case TIER_FAST:   return 2;
    default:          return 1;
    }
}

// 10. Дистанция отсечения мелких объектов (свечи люстры, дефлекторы колеса):
//     на FAST не рисуем мелочь дальше N метров. Сами объекты не удаляются,
//     поэтому картинка «на месте», когда игрок подходит.
inline float SmallObjectDistance(int tier) {
    switch (tier) {
    case TIER_CINEMA: return 60.0f;
    case TIER_HIGH:   return 45.0f;
    case TIER_MEDIUM: return 30.0f;
    case TIER_FAST:   return 18.0f;
    default:          return 60.0f;
    }
}

// ── Выбор ступени по железу ────────────────────────────────────────────────
// gpuTier приходит от автодетекта: 0 — слабая встройка, 1 — средняя,
// 2 — дискретка, 3 — топ. Отдельно: разрешение экрана, потому что 4K
// встройка не тянет даже на FAST-постобработке.
inline int PickTier(int gpuTier, int screenWidth, int screenHeight) {
    const long long px = (long long)screenWidth * (long long)screenHeight;
    const bool huge = px >= 3840LL * 2160LL * 8 / 10;   // 4K и выше
    const bool big  = px >= 2560LL * 1440LL * 8 / 10;   // 1440p+

    int tier = TIER_HIGH;
    switch (gpuTier) {
    case 0: tier = huge ? TIER_FAST : TIER_MEDIUM; break;
    case 1: tier = huge ? TIER_MEDIUM : TIER_HIGH; break;
    case 2: tier = huge ? TIER_HIGH : TIER_CINEMA; break;
    default: tier = TIER_CINEMA; break;
    }
    // Очень большой экран на средней карте — всегда шаг вниз.
    if (big && gpuTier <= 1 && tier < TIER_FAST) ++tier;
    if (tier < TIER_CINEMA) tier = TIER_CINEMA;
    if (tier > TIER_FAST) tier = TIER_FAST;
    return tier;
}

// ── Адаптивная подстройка ─────────────────────────────────────────────────
// Решение по замеру кадра. Возвращает: -1 — снизить качество, +1 — поднять,
// 0 — не трогать. Гистерезис обязателен: без него качество будет «дёргаться»
// на каждой волне эффектов (взрыв конфетти в честь джекпота просаживает FPS
// на 3 кадра, и оптимизатор тут же снимает кино).
//
// avgMs — среднее время кадра, stableSec — сколько секунд держится режим,
// tier — текущая ступень.
inline int NextStep(float avgMs, float stableSec, int tier) {
    constexpr float kSmooth = 24.0f;      // 41 FPS и хуже — пора снимать
    constexpr float kGreat  = 13.0f;      // 77 FPS и лучше — можно вернуть
    constexpr float kHold   = 6.0f;       // держим новый режим 6 секунд

    if (stableSec < kHold) return 0;
    if (avgMs > kSmooth) {
        if (tier < TIER_FAST) return -1;   // снимать, пока не станет быстро
        return 0;
    }
    // Поднимаем обратно ТОЛЬКО если совсем свободно: иначе получим качели
    // «снял-вернул-снял», которые игрок видит как мерцание картинки.
    if (avgMs < kGreat && tier > TIER_CINEMA) return +1;
    return 0;
}

// ── Оценка бюджета кадра ───────────────────────────────────────────────────
// Сколько fullscreen-проходов даёт цепочка пост-обработки на ступени.
// Это метрика, по которой можно проверять регрессии: «стало дороже на 2
// прохода» — видно сразу, без запуска игры.
inline int PostPasses(int tier, bool msaaEnabled) {
    int n = 0;
    if (UseBloom(tier)) n += 16;          // BloomHDR: 8 таргетов × 2 (bright+blur)
    // В казино bloom выключен, поэтому на практике счёт всегда без него.
    if (UseCinema(tier)) n += 2;          // TONEMAP + CAS4K
    if (UseChromaticAberration(tier)) n += 1;  // хрома идёт внутри TONEMAP, но по цене = проход
    if (UseFxaa(tier, msaaEnabled)) n += 1;
    return n;
}

// Сколько источников света рисует кадр на ступени (влияет на все PBR-шейдеры:
// цикл по свету внутри forward-рендера).
inline int LightCount(int tier) {
    int n = 1;                            // направленный заполняющий
    n += 1;                               // люстра (point)
    n += 1;                               // spot на колесо
    if (UseNeonLights(tier)) n += 2;      // два неона
    return n;
}

// «Заметность» шага для игрока, 0..1: чем выше, тем больнее снимать.
// Нужна, чтобы порядок снятия был честным, а не случайным.
inline float VisualImpact(int tier) {
    switch (tier) {
    case TIER_CINEMA: return 0.00f;
    case TIER_HIGH:   return 0.18f;   // потеряли хрому + свет неона
    case TIER_MEDIUM: return 0.45f;   // потеряли bloom и тени колеса
    case TIER_FAST:   return 0.75f;   // потеряли кинематику
    default:          return 0.0f;
    }
}

// ── Что НЕЛЬЗЯ снимать ────────────────────────────────────────────────────
// Это защита от «оптимизации», которая убила визуал в прошлый раз. Модели
// стола, колесо, фишки и разметка — не бюджет: 118 draw call и ~90k
// треугольников для дискретки бесплатны. Если FPS не хватает — режем
// ПОСТ-ОБРАБОТКУ и СВЕТ, а не объекты.
inline bool MustKeepTableGeometry() { return true; }
inline bool MustKeepWheel() { return true; }
inline bool MustKeepChips() { return true; }
inline bool MustKeepLayout() { return true; }

} // namespace CasinoPerf
