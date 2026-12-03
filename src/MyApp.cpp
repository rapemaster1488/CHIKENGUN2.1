// ============================================================================
// MyApp.cpp - Полноценный FPS шутер на Urho3D
// ============================================================================
// Исправления:
// 1. Исправлено движение камеры (теперь работает корректно)
// 2. Добавлено оружие с моделью и анимацией
// 3. Добавлены интерактивные мишени с физикой
// 4. Улучшено освещение и материалы
// 5. Добавлены частицы, звуки и эффекты
// 6. Добавлен интерфейс (прицел, здоровье, патроны)
// 7. Добавлена система стрельбы с рейкастами
// ============================================================================

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#endif

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <cstring>    // strlen для программной техники

// ВАЖНО: Urho3D/Math/Vector3.h подключается ДО всего остального, иначе
// заголовки Graphics/Input/UI (через Variant->Color->Vector4->Vector3)
// могут быть раскрыты раньше и Vector3 не будет виден в глобальной области.
#include <Urho3D/Math/Vector3.h>

#include <Urho3D/Engine/Application.h>
#include <Urho3D/Engine/Engine.h>
#include <Urho3D/Engine/EngineDefs.h>
#include <Urho3D/Core/CoreEvents.h>
#include <Urho3D/Core/Context.h>
#include <Urho3D/Core/Object.h>
#include <Urho3D/Core/Timer.h>
#include <Urho3D/Core/Variant.h>
#include <Urho3D/Graphics/Graphics.h>
#include <Urho3D/Graphics/GraphicsEvents.h>
#include <Urho3D/Graphics/Renderer.h>
#include <Urho3D/Graphics/Viewport.h>
#include <Urho3D/Graphics/Camera.h>
#include <Urho3D/Graphics/Light.h>
#include <Urho3D/Graphics/Material.h>
#include <Urho3D/Graphics/Technique.h> // класс Pass уже определён внутри Technique.h — отдельного Pass.h в этом Urho3D нет
// Texture2D — реальный ресурсный тип (Texture — абстрактная база, в ResourceCache не регистрируется).
// Путь зависит от версии: в 1.8 это Graphics/, в master/fork'ах — GraphicsAPI/.
#if defined(__has_include)
#  if __has_include(<Urho3D/Graphics/Texture2D.h>)
#    include <Urho3D/Graphics/Texture2D.h>
#  elif __has_include(<Urho3D/GraphicsAPI/Texture2D.h>)
#    include <Urho3D/GraphicsAPI/Texture2D.h>
#  endif
#  if __has_include(<Urho3D/Graphics/TextureCube.h>)
#    include <Urho3D/Graphics/TextureCube.h>
#  elif __has_include(<Urho3D/GraphicsAPI/TextureCube.h>)
#    include <Urho3D/GraphicsAPI/TextureCube.h>
#  endif
#endif
#include <Urho3D/Resource/Image.h>
#include <Urho3D/Graphics/Model.h>
#include <Urho3D/Graphics/StaticModel.h>
#include <Urho3D/Graphics/ParticleEmitter.h>
#include <Urho3D/Graphics/ParticleEffect.h>
#include <Urho3D/Graphics/Octree.h>
#include <Urho3D/Graphics/OctreeQuery.h>
#include <Urho3D/UI/Text3D.h>
#include <Urho3D/Graphics/DebugRenderer.h>
#include <Urho3D/Graphics/Skybox.h>
#include <Urho3D/Graphics/RenderPath.h>

#include <Urho3D/Scene/Scene.h>
#include <Urho3D/Graphics/Zone.h>
#include <Urho3D/Math/BoundingBox.h>
#include <Urho3D/Math/Vector2.h>
#include <Urho3D/Math/Vector4.h>
#include <Urho3D/Scene/SceneEvents.h>
#include <Urho3D/Scene/Node.h>
#include <Urho3D/Scene/Component.h>
#include <Urho3D/Scene/LogicComponent.h>

#include <Urho3D/Resource/ResourceCache.h>
#include <Urho3D/Resource/ResourceEvents.h>

#include <Urho3D/Input/Input.h>
#include <Urho3D/Input/InputEvents.h>
#if defined(__has_include)
#  if __has_include(<Urho3D/Input/InputConstants.h>)
#    include <Urho3D/Input/InputConstants.h>
#  endif
#endif

#include <Urho3D/UI/UI.h>
#include <Urho3D/UI/UIElement.h>
#include <Urho3D/UI/BorderImage.h>
#include <Urho3D/UI/Text.h>
#include <Urho3D/UI/Font.h>

#include <Urho3D/Audio/Audio.h>
#include <Urho3D/Audio/Sound.h>
#include <Urho3D/Audio/SoundSource.h>
#include <Urho3D/Audio/SoundSource3D.h>

#include "LitePhysics.h"
#include "CyberSystems.h"
#include "BanyaSim.h"
#include "CasinoSim.h"
#include "CasinoAnimation.h"
#include "CasinoAnim2.h"
#include "CasinoCinematic.h"
#include "KeyboardMap.h"
#include "KeyBinds.h"
#include "Gamepad.h"
#include "Loc.h"        // локализация UI (Data/StringsEnRu.json)    // геймпад: оси/курок -> намерение игрока   // переназначение управления (строки «Управление» в настройках)
#include "RouletteWheel3D.h"
#include "CasinoTable.h"
// Политика качества казино: что снимать при нехватке FPS и в каком порядке.
// Числа проверены tests/test_casino_perf.cpp — «оптимизация» не должна
// вырезать модели, только пост-обработку и свет.
#include "CasinoPerf.h"
#include "CasinoBatch.h"
// HdKit — конструктор геометрии с UV в метрах и слиянием в один меш: одна
// нода = один draw call на материал вместо сотни StaticModel.
#include "HdKit.h"
// Разрешение коллизий игрока: выталкивание ИЗ стены, sweep против
// туннелирования и скольжение вдоль стен. Проверено tests/test_move_solve.cpp.
#include "MoveSolve.h"
// Экономика скинов: магазин, рынок, апгрейдер, кейсы. Логика и баланс
// проверены tests/test_skin_economy.cpp и test_skin_inventory.cpp; здесь
// только состояние игрока и связь с UI.
#include "SkinEconomy.h"
#include "SkinInventory.h"
#include "SkinShopUI.h"
#include "PerfTier.h"
#include "Feel.h"
#include "CombatCore.h"
#include "CasinoRng.h"
#include "GameBalance.h"
#include "Economy.h"
#include "RouletteSim.h"

// Общий генератор для косметики и игровых разбросов (вместо rand()).
// Честность исходов казино живёт в собственных Rng (CasinoRng.h), здесь — не криптостойкий,
// но равномерный и без смещения модуля. Сид — из энтропии ОС при старте.
static Casino::Rng g_gameRng(Casino::EntropySeed());
static int RandMod(int n) { return n <= 1 ? 0 : (int)g_gameRng.Below((uint32_t)n); }
#include "BanyaUv.h"
#include "MaterialTier.h"
#include "ArcadeGames.h"
#include "SplashIntro.h"
#include "MonitorLayout.h"
#include "WindowMonitor.h"
#include "SDLStartup.h"
#include "SettingsParsing.h"

#include <Urho3D/IO/Log.h>
#include <Urho3D/IO/File.h>
#include <Urho3D/IO/FileSystem.h>
#include <Urho3D/Resource/XMLFile.h>
#include <Urho3D/Container/Vector.h>
#include <Urho3D/Container/HashMap.h>
#include <Urho3D/Math/MathDefs.h>
#include <Urho3D/Math/Vector3.h>
#include <Urho3D/Math/Quaternion.h>
#include <Urho3D/Math/Color.h>

#include <Urho3D/Graphics/CustomGeometry.h>
// Technique/Texture2D не инклюдим отдельными заголовками (их нет в этой сборке Urho3D) —
// GetResource<T>() использует только имя ресурса, достаточно ResourceCache.h + Graphics.h
#include <Urho3D/UI/Button.h>

using namespace Urho3D;

// Совместимость Urho3D 1.7.1 / 1.8 (GetInt, без IsAdded) и 1.9+ / master (GetI32, IsAdded)
namespace {
template <typename V, typename = void>
struct UrhoVariantIntGetter {
    static int Get(const V& v) { return v.GetInt(); }
};
template <typename V>
struct UrhoVariantIntGetter<V, std::void_t<decltype(std::declval<const V&>().GetI32())>> {
    static int Get(const V& v) { return static_cast<int>(v.GetI32()); }
};
inline int VarToInt(const Variant& v) { return UrhoVariantIntGetter<Variant>::Get(v); }

// ── Чтение клавиш без зависимости от раскладки ─────────────────────────────
// P_KEY — это SDL_Keycode, то есть СИМВОЛ раскладки. При русской раскладке
// клавиша P приходит как 'п', и `key == KEY_P` не срабатывает никогда.
// Раскладко-независимы только управляющие клавиши (ESC, SPACE, ENTER, TAB,
// стрелки) — поэтому у игрока «работает только эскейп, пробел и энтер».
// См. src/KeyboardMap.h: там же лежит проверка всех таблиц.
inline int KeyFromEvent(VariantMap& eventData) {
    using namespace KeyDown;
    const unsigned scan = (unsigned)VarToInt(eventData[P_SCANCODE]);
    const unsigned key = (unsigned)VarToInt(eventData[P_KEY]);
    return Keys::Resolve(scan, key);
}

// Удержание клавиши по каноническому коду. Опрос идёт по сканкоду, потому что
// Input::GetKeyDown(KEY_W) при русской раскладке возвращает false — WASD
// перестают работать ровно так же, как и меню.
inline bool KeyHeld(Input* input, int canonical) {
    if (!input) return false;
    const unsigned scan = Keys::ScancodeFromCanonical(canonical);
    if (scan != Keys::kUnknown) return input->GetScancodeDown((Scancode)scan);
    return input->GetKeyDown((Key)canonical);
}

inline bool RenderPathHasTag(const RenderPath* rp, const String& tag) {
    if (!rp) return false;
    for (unsigned i = 0; i < (unsigned)rp->commands_.Size(); ++i) {
        if (rp->commands_[i].tag_ == tag) return true;
    }
    return false;
}
} // namespace

// ============================================================================
// Константы и настройки игры
// ============================================================================

// Версия клиента: одна точка правды для заголовка окна, лога и экрана «О игре».
// Держим в согласии с project(... VERSION ...) в CMakeLists.txt — это проверяет
// tests/test_core.cpp, чтобы релиз нельзя было собрать с чужим номером.
#ifndef CHIKENGUN_VERSION
#define CHIKENGUN_VERSION "2.5.6"
#endif
#define CHIKENGUN_VERSION_STR CHIKENGUN_VERSION

namespace GameConstants {
    // Настройки игрока
    constexpr float PLAYER_HEIGHT = 1.7f;         // стоя
    constexpr float PLAYER_HEIGHT_CROUCH = 1.0f;  // присев
    constexpr float CROUCH_TRANSITION_SPEED = 9.0f; // скорость плавного приседания
    constexpr float PLAYER_SPEED = 8.0f;
    constexpr float PLAYER_SPRINT_MULTIPLIER = 1.8f;
    constexpr float PLAYER_CROUCH_MULTIPLIER = 0.5f;   // скорость ползком
    constexpr float MOUSE_SENSITIVITY = 0.15f;
    constexpr float MAX_PITCH = 89.0f;

    // Прыжки / физика игрока
    constexpr float JUMP_IMPULSE = 6.4f;          // начальная вертикальная скорость
    constexpr float GRAVITY = 22.0f;              // "игровая" гравитация (быстрее 9.81 — приятнее в шутере)
    constexpr float COYOTE_TIME = 0.12f;          // сек после схода с края, когда ещё можно прыгнуть
    constexpr float JUMP_BUFFER_TIME = 0.15f;     // сек до приземления, когда нажатие Space засчитывается

    // Динамическая камера от 1-го лица
    constexpr float HEAD_BOB_FREQ = 9.0f;         // частота покачивания головы при ходьбе
    constexpr float HEAD_BOB_AMP = 0.035f;        // амплитуда покачивания (м)
    constexpr float SPRINT_FOV_ADD = 12.0f;       // добавка FOV при беге
    constexpr float ADS_FOV_SUB = 25.0f;          // уменьшение FOV при прицеливании (ПКМ)
    constexpr float LAND_DUCK_AMOUNT = 0.14f;     // просадка камеры при приземлении (м)
    constexpr float LAND_DUCK_RECOVERY = 7.0f;    // скорость восстановления после просадки
    constexpr float FALL_CAM_TILT = 3.0f;         // лёгкий наклон камеры при падении (град/сек скорости)
    constexpr float CAMERA_SHAKE_DECAY = 6.0f;    // затухание тряски от взрывов
    // Интервал отложенной записи settings.ini: чаще незачем, реже — риск
    // потерять прогресс при аварийном завершении.
    constexpr float SETTINGS_FLUSH_INTERVAL = 5.0f;

    // Тени солнца (4 каскада). Каскады/наклон/отступ заданы ОДИН раз, чтобы
    // CreateLighting() и ApplyGraphicsSettings() не расходились.
    constexpr float SHADOW_SPLITS[4] = { 14.0f, 38.0f, 88.0f, 165.0f };
    constexpr float SHADOW_FADE_START = 0.82f;
    constexpr float SHADOW_BIAS_CONSTANT = 0.00022f;  // только остаточная рябь (наклон + normal offset снимают основное)
    constexpr float SHADOW_BIAS_SLOPE = 0.55f;
    constexpr float SHADOW_NORMAL_OFFSET = 0.0012f;   // НОВОЕ: мировой сдвиг по нормали, масштабируется размером каскада
    
    // Настройки оружия
    constexpr int MAX_AMMO = 30;
    constexpr int MAX_RESERVE_AMMO = 120;
    constexpr float FIRE_RATE = 0.1f;  // секунды между выстрелами
    constexpr float RELOAD_TIME = 2.0f;
    constexpr float WEAPON_BOB_FREQUENCY = 10.0f;
    constexpr float WEAPON_BOB_AMOUNT = 0.05f;
    constexpr float RECOIL_AMOUNT = 2.0f;
    constexpr float RECOIL_RECOVERY = 5.0f;
    
    // Настройки пуль
    constexpr float BULLET_DAMAGE = 25.0f;
    constexpr float BULLET_RANGE = 1000.0f;
    constexpr float BULLET_SPREAD = 0.02f;
    
    // Настройки мишеней
    constexpr float TARGET_HEALTH = 100.0f;
    constexpr int NUM_TARGETS = 10;
    
    // Настройки уровня
    constexpr int ARENA_SIZE = 64;      // тайлов на сторону: большая арена 256x256 м
    constexpr float TILE_SIZE = 4.0f;   // крупный тайл для читаемого дальнего пространства
    constexpr float FLOOR_TILE_UV_SCALE = 6.0f; // сколько раз тайл-текстура ложится на плиту пола

    // Пол арены — аналитическая плоскость в Lite-физике (см. RaycastLite).
    constexpr float FLOOR_Y = 0.0f;
    constexpr float FLOOR_UV_TILES = 64.0f; // 256 м / 4 м = 64 повторов текстуры на сторону

    // Пикапы: время респавна после подбора (сек) и радиус подбора (м)
    constexpr float PICKUP_RESPAWN = 18.0f;
    constexpr float PICKUP_RADIUS = 1.4f;
    constexpr float PICKUP_HEAL = 25.0f;
}

// Слои Lite-физики: единая таблица вместо разрозненных «магических» чисел.
// Битовая маска слоя совпадает с tag, поэтому старые рейкасты остаются совместимыми.
namespace Collision {
    enum Tag : int {
        STATIC = 0,
        TARGET = 1,
        ENEMY = 2,
        BARREL = 3,
        MOVING_TARGET = 4,
        REMOVED = 7,
    };
    constexpr int Mask(Tag tag) { return 1 << static_cast<int>(tag); }
    constexpr int STATIC_MASK = Mask(STATIC);
    constexpr int TARGET_MASK = Mask(TARGET);
    constexpr int ENEMY_MASK = Mask(ENEMY);
    constexpr int BARREL_MASK = Mask(BARREL);
    constexpr int MOVING_TARGET_MASK = Mask(MOVING_TARGET);
}

// ============================================================================
// Структуры данных
// ============================================================================

struct TargetData {
    WeakPtr<Node> node_;
    int colliderIdx_ = -1;   // Lite-коллайдер мишени (Collision::TARGET, ptr = Node*)
    float health_;
    bool isActive_;
    int scoreValue_;
    
    TargetData() : health_(GameConstants::TARGET_HEALTH), isActive_(true), scoreValue_(100) {}
};

enum GameMode {
    MODE_RANGE = 0,   // тир с мишенями
    MODE_ARENA,       // бесконечные волны роботов
    MODE_COUNT
};

enum WeaponType {
    W_PISTOL = 0,
    W_SMG,
    W_RIFLE,
    W_SHOTGUN,
    W_SNIPER,
    W_MINIGUN,
    W_LAUNCHER,
    W_RAILGUN,
    W_PLASMA,
    W_ARC,
    W_CRYO,
    W_SAW,
    WEAPON_COUNT
};

struct WeaponDef : Balance::WeaponStats {   // числа — в GameBalance.h
    Color tint;          // базовый цвет модели
};

static const WeaponDef WEAPON_DEFS[WEAPON_COUNT] = {
    { Balance::kWeapons[0], Color(120,120,130) },
    { Balance::kWeapons[1], Color( 90, 95,105) },
    { Balance::kWeapons[2], Color( 70, 80, 70) },
    // ДРОБОВИК: урон 12->16 за дробину (8*16=128 в упор), разброс 0.060->0.045 — живёт дольше на дистанции
    { Balance::kWeapons[3], Color(100, 70, 40) },
    { Balance::kWeapons[4], Color( 60, 60, 66) },
    { Balance::kWeapons[5], Color(110, 85, 60) },
    { Balance::kWeapons[6], Color( 70, 95, 70) },
    { Balance::kWeapons[7], Color( 55,195,255) },
    { Balance::kWeapons[8], Color( 45,240,155) },
    // Тяжёлые стволы: ARC — редкий crowd-control, CRYO — контроль темпа,
    // ION SAW — ближняя высокая скорострельность с падением урона на дистанции.
    { Balance::kWeapons[9], Color(255,190, 45) },
    { Balance::kWeapons[10], Color( 80,215,255) },
    { Balance::kWeapons[11], Color(255,105, 35) },
};

struct SkinDef {
    const char* name;
    Color color;
    bool  emissive;
    float roughness;
    float metallic;
    Color accent;
};

static const SkinDef SKIN_DEFS[] = {
    { "GUNMETAL",     Color(135,142,156), false, 0.28f, 0.88f, Color( 70,190,255) },
    { "GOLD 24K",     Color(255,198, 62), false, 0.14f, 0.98f, Color(255,240,170) },
    { "CYBER NEON",   Color( 35,245,165), true,  0.22f, 0.72f, Color( 40,255,190) },
    { "CRIMSON",      Color(210, 28, 42), false, 0.16f, 0.90f, Color(255, 90, 70) },
    { "ARCTIC",       Color(225,238,252), false, 0.30f, 0.20f, Color( 90,205,255) },
    { "OCEAN PLASMA", Color( 38,135,255), true,  0.18f, 0.84f, Color( 65,220,255) },
    { "VOID QUANTUM", Color(128, 42,215), true,  0.20f, 0.78f, Color(235, 75,255) },
    { "TOXIC BIO",    Color(155,255, 38), true,  0.24f, 0.68f, Color(195,255, 65) },
    { "OBSIDIAN 4K",  Color( 28, 30, 38), true,  0.10f, 0.82f, Color(255,195, 55) },
    { "SOLAR FLARE",  Color(255,108, 24), true,  0.19f, 0.86f, Color(255,215, 60) },
    // Новые покрытия. Имена совпадают с каталогом SkinInventory.h (ГОЛУБЬ, ГОЙ).
    { "ГОЛУБЬ",       Color(122,140,168), false, 0.42f, 0.12f, Color(200,215,240) },
    { "ГОЙ",          Color(196,160,108), false, 0.34f, 0.62f, Color(255,228,170) },
};
constexpr int SKIN_COUNT = 12;

struct WeaponState {
    int currentAmmo_;
    int weaponType_;
    int reserveAmmo_;
    bool isReloading_;
    float reloadTimer_;
    float fireTimer_;
    float recoilX_;
    float recoilY_;
    float weaponBobPhase_;
    
    WeaponState() 
        : currentAmmo_(GameConstants::MAX_AMMO)
        , weaponType_(W_RIFLE)
        , reserveAmmo_(GameConstants::MAX_RESERVE_AMMO)
        , isReloading_(false)
        , reloadTimer_(0.0f)
        , fireTimer_(0.0f)
        , recoilX_(0.0f)
        , recoilY_(0.0f)
        , weaponBobPhase_(0.0f)
    {}
};

struct PendingRemove {
    WeakPtr<Node> node_;
    float ttl_;
};

struct PlayerStats {
    float health_;
    float maxHealth_;
    float armor_;
    float maxArmor_;
    int score_;
    int kills_;
    int headshots_;
    int shotsFired_;
    int shotsHit_;
    
    PlayerStats() 
        : health_(100.0f)
        , maxHealth_(100.0f)
        , armor_(50.0f)
        , maxArmor_(100.0f)
        , score_(0)
        , kills_(0)
        , headshots_(0)
        , shotsFired_(0)
        , shotsHit_(0)
    {}
    
    float GetAccuracy() const {
        if (shotsFired_ == 0) return 0.0f;
        return (float)shotsHit_ / (float)shotsFired_ * 100.0f;
    }
};

// ============================================================================
// Класс приложения
// ============================================================================

class MyApp : public Application {
    URHO3D_OBJECT(MyApp, Application);

private:
    // Подсистемы
    SharedPtr<Scene> scene_;
    Node* cameraNode_ = nullptr;
    Node* weaponNode_ = nullptr;
    Node* wingHandL_ = nullptr;   // куриные «руки» в виде крыльев на вьюмодели
    Node* wingHandR_ = nullptr;
    Node* weaponModelNode_ = nullptr;
    Node* weaponSpinNode_ = nullptr;       // барабан/диск: постоянное вращение и spin-up
    Node* weaponPulseNode_ = nullptr;      // энергетическое ядро: заряд/пульсация
    Node* weaponSlideNode_ = nullptr;      // затвор: короткий откат при выстреле
    Vector3 weaponPulseBaseScale_ = Vector3::ONE;
    Vector3 weaponSlideBasePosition_ = Vector3::ZERO;
    Quaternion weaponSlideBaseRotation_ = Quaternion::IDENTITY;
    float weaponAnimTime_ = 0.0f;
    Light* muzzleLight_ = nullptr;
    Node* muzzleLightNode_ = nullptr;
    
    // Компоненты
    // === Лёгкая физика: реестр коллайдеров уровня (см. namespace Lite) ===
    Vector<Lite::Collider> colliders_;
    int AddBoxCollider(const Vector3& c, const Vector3& half, int tag = Collision::STATIC, void* ptr = nullptr) {
        Lite::Collider col; col.center = c; col.half = half; col.sphere = false; col.tag = tag; col.ptr = ptr;
        if (tag == Collision::STATIC) staticGridDirty_ = true;
        colliders_.Push(col);
        return (int)colliders_.Size() - 1;
    }
    int AddSphereCollider(const Vector3& c, float r, int tag = Collision::STATIC, void* ptr = nullptr) {
        Lite::Collider col; col.center = c; col.half = Vector3(r, r, r); col.sphere = true; col.tag = tag; col.ptr = ptr;
        if (tag == Collision::STATIC) staticGridDirty_ = true;
        colliders_.Push(col);
        return (int)colliders_.Size() - 1;
    }
    int colliderGarbage_ = 0;   // сколько «удалённых» записей ждёт компакции
    // Сетка статики (см. CombatCore.h): PushOut/IsPointFree больше не перебирают весь реестр.
    // Пересобирается лениво, только когда меняется состав статических коллайдеров.
    mutable Combat::StaticGrid staticGrid_;
    mutable bool staticGridDirty_ = true;
    void EnsureStaticGrid() const {
        if (!staticGridDirty_) return;
        staticGrid_.Rebuild(colliders_, Collision::STATIC, Collision::REMOVED, 6.0f);
        staticGridDirty_ = false;
    }

    void RemoveColliderLite(int idx) {
        if (idx >= 0 && idx < (int)colliders_.Size() && colliders_[(unsigned)idx].tag != Collision::REMOVED) {
            if (colliders_[(unsigned)idx].tag == Collision::STATIC) staticGridDirty_ = true;
            colliders_[(unsigned)idx].tag = Collision::REMOVED;
            ++colliderGarbage_;
        }
    }

    // Реестр коллайдеров раньше только рос: удалённые записи оставались в массиве
    // и перебирались в каждом рейкасте. Компакция пересобирает массив и чинит все индексы.
    void CompactColliders() {
        if (colliderGarbage_ <= 0) return;
        Vector<Lite::Collider> compacted;
        compacted.Reserve(colliders_.Size());
        Vector<int> remap;
        remap.Resize(colliders_.Size());
        for (unsigned i = 0; i < (unsigned)colliders_.Size(); ++i) {
            if (colliders_[i].tag == Collision::REMOVED) { remap[i] = -1; continue; }
            remap[i] = (int)compacted.Size();
            compacted.Push(colliders_[i]);
        }
        auto fix = [&remap](int& idx) {
            if (idx >= 0 && idx < (int)remap.Size()) idx = remap[(unsigned)idx];
            else idx = -1;
        };
        for (unsigned i = 0; i < (unsigned)targets_.Size(); ++i) fix(targets_[i].colliderIdx_);
        for (unsigned i = 0; i < (unsigned)enemies_.Size(); ++i) fix(enemies_[i].colliderIdx_);
        for (unsigned i = 0; i < (unsigned)movingTargetsLite_.Size(); ++i) fix(movingTargetsLite_[i].colliderIdx_);
        for (unsigned i = 0; i < (unsigned)barrels_.Size(); ++i) fix(barrels_[i].colliderIdx_);
        colliders_ = compacted;
        colliderGarbage_ = 0;
        staticGridDirty_ = true;   // индексы сменились — сетка должна пересобраться
    }
    void MoveColliderLite(int idx, const Vector3& center) {
        if (idx >= 0 && idx < (int)colliders_.Size() && colliders_[(unsigned)idx].tag != Collision::REMOVED)
            colliders_[(unsigned)idx].center = center;
    }
    void ResizeColliderLite(int idx, const Vector3& half) {
        if (idx >= 0 && idx < (int)colliders_.Size() && colliders_[(unsigned)idx].tag != Collision::REMOVED)
            colliders_[(unsigned)idx].half = half;
    }
    Vector3 HitNormalLite(const Vector3& point, const Vector3& center, const Vector3& half) const {
        Vector3 d = point - center;
        float ax = fabsf(d.x_), ay = fabsf(d.y_), az = fabsf(d.z_);
        float sx = ax / Max(half.x_, 0.001f), sy = ay / Max(half.y_, 0.001f), sz = az / Max(half.z_, 0.001f);
        if (sx >= sy && sx >= sz) return Vector3(d.x_ > 0 ? 1 : -1, 0, 0);
        if (sy >= sx && sy >= sz) return Vector3(0, d.y_ > 0 ? 1 : -1, 0);
        return Vector3(0, 0, d.z_ > 0 ? 1 : -1);
    }
    bool RaycastLite(const Vector3& origin, const Vector3& dir, float maxDist, int tagMask,
                     float& outDist, Vector3& outPoint, int* outTag = nullptr, void** outPtr = nullptr,
                     Vector3* outNormal = nullptr) const {
        float best = maxDist; int bestTag = -1; void* bestPtr = nullptr; bool hit = false;
        Vector3 bestCenter = Vector3::ZERO, bestHalf = Vector3::ONE; bool bestSphere = false;
        bool bestFloor = false;

        // Пол: аналитическая плоскость y = FLOOR_Y, тег 0 (статика).
        // Раньше пола не было в реестре вообще: пули уходили «сквозь» него, а ProbeGround
        // возвращал мусор и HandleMovement подставлял высоту вручную.
        if ((tagMask & Collision::STATIC_MASK) && dir.y_ < -1e-6f) {
            float tFloor = (GameConstants::FLOOR_Y - origin.y_) / dir.y_;
            if (tFloor >= 0.0f && tFloor < best) {
                best = tFloor; bestTag = Collision::STATIC; bestPtr = nullptr; hit = true; bestFloor = true;
            }
        }

        for (unsigned i = 0; i < (unsigned)colliders_.Size(); ++i) {
            const Lite::Collider& c = colliders_[i];
            if (c.tag == Collision::REMOVED || !(tagMask & Collision::Mask(static_cast<Collision::Tag>(c.tag)))) continue; // удалён
            float t = c.sphere ? Lite::RaySphere(origin, dir, c.center, c.half.x_)
                               : Lite::RayBox(origin, dir, c.center, c.half);
            if (t >= 0.0f && t < best) {
                best = t; bestTag = c.tag; bestPtr = c.ptr; hit = true; bestFloor = false;
                bestCenter = c.center; bestHalf = c.half; bestSphere = c.sphere;
            }
        }
        if (hit) {
            outDist = best; outPoint = origin + dir * best;
            if (outTag) *outTag = bestTag;
            if (outPtr) *outPtr = bestPtr;
            if (outNormal) {
                if (bestFloor) *outNormal = Vector3::UP;
                else if (bestSphere) *outNormal = (outPoint - bestCenter).Normalized();
                else *outNormal = HitNormalLite(outPoint, bestCenter, bestHalf);
            }
        }
        return hit;
    }
    // Свободна ли точка для спавна (пересечение с AABB/сферами статики)
    bool IsPointFree(const Vector3& p, float radius) const {
        EnsureStaticGrid();
        return Combat::IsPointFreeT(staticGrid_, colliders_, p, radius, Collision::STATIC, Collision::REMOVED);
    }

    // Выталкивание из статики по горизонтали (4 коротких луча).
    // Раньше роботы двигались «напрямую» и проходили сквозь стены, ящики и платформу.
    Vector3 PushOutOfObstacles(const Vector3& pos, float radius, float probeHeight) {
        EnsureStaticGrid();
        return Combat::PushOutOfStaticsT(staticGrid_, colliders_, pos, radius, probeHeight,
                                         Collision::STATIC, Collision::REMOVED);
    }

    SharedPtr<DebugRenderer> debugRenderer_;
    
    // UI элементы
    SharedPtr<UIElement> crosshairCenter_;
    SharedPtr<UIElement> crosshairTop_;
    SharedPtr<UIElement> crosshairBottom_;
    SharedPtr<UIElement> crosshairLeft_;
    SharedPtr<UIElement> crosshairRight_;
    SharedPtr<Text> ammoText_;
    SharedPtr<Text> healthText_;
    SharedPtr<Text> scoreText_;
    SharedPtr<Text> accuracyText_;
    SharedPtr<Text> messageText_;
    SharedPtr<BorderImage> damageOverlay_;
    
    // Игровые данные
    Vector<TargetData> targets_;
    WeaponState weapon_;
    PlayerStats player_;

    // Патроны по каждому оружию: переключение 1..7 больше не является бесконечным боезапасом.
    // magAmmo_/reserveAmmo_ хранят остаток для слотов, ammoInit_ — инициализирован ли слот.
    int magAmmo_[WEAPON_COUNT] = {};
    int reserveAmmo_[WEAPON_COUNT] = {};
    bool ammoInit_[WEAPON_COUNT] = {};

    // Таймер вспышки дула (свет включается на 1-2 кадра, а не «включается и сразу гаснет»)
    float muzzleFlashTimer_ = 0.0f;

    // Пауза (Esc в игре) и отложенная пересборка UI при ресайзе окна
    bool paused_ = false;
    SharedPtr<UIElement> pausePanel_;
    bool pendingUiRebuild_ = false;
    bool rebuildingUI_ = false;
    float uiRebuildDelay_ = 0.0f;
    bool windowFocusLost_ = false;
    bool focusedOnce_ = false;      // окно хоть раз получало фокус (для восстановления ввода)
    float bootElapsed_ = 0.0f;      // сколько секунд идёт загрузка (сторожевой таймер)
    float layoutWatchdog_ = 2.0f;   // сторож многомониторной раскладки окна
    bool  settingsSanitized_ = false; // настройки экрана поправлены автоматически
    int   savedMonitorW_ = 0;         // размер монитора из прошлой сессии
    int   savedMonitorH_ = 0;
    float lastCrosshairGap_ = -1.0f;
    int uiWidth_ = 0;
    int uiHeight_ = 0;
    SharedPtr<Viewport> mainViewport_;

    // Кэш материалов эффектов: раньше MakeTinted() вызывался на каждый выстрел/снаряд
    // и навсегда оседал в tintedMatStore_ (утечка + churn ресурсов).
    SharedPtr<Material> tracerMat_;
    SharedPtr<Material> railBeamMat_;
    SharedPtr<Material> plasmaOrbMat_;
    SharedPtr<Material> turretLaserMat_;
    SharedPtr<Material> enemyShotMat_;
    // Кэш материалов глаз роботов и «железа» оружия: раньше новые Material создавались
    // на каждого заспавненного врага и на каждое переключение оружия.
    SharedPtr<Material> eyeMatMelee_, eyeMatCharger_, eyeMatShooter_, eyeMatBoss_, eyeMatKamikaze_, eyeMatDrone_;
    SharedPtr<Material> weaponDarkMat_, weaponAccentMat_;
    SharedPtr<Material> arcCoreMat_, cryoCoreMat_, sawGlowMat_;
    
    // Состояние ввода
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    bool isSprinting_ = false;
    bool isCrouching_ = false;      // удерживаемый Ctrl/C — присед
    bool isAiming_ = false;         // прицеливание (удержание ПКМ)
    bool isMouseVisible_ = false;

    // Физика игрока: прыжки, гравитация, рейкаст-пол
    Vector3 playerVelocity_ = Vector3::ZERO;  // горизонтальная скорость (сглаживание)
    float verticalVelocity_ = 0.0f;           // вертикальная скорость (прыжок/падение)
    float eyeHeight_ = GameConstants::PLAYER_HEIGHT; // текущая высота глаз (приседание)
    float groundY_ = 0.0f;                    // высота пола под игроком
    bool onGround_ = true;
    float coyoteTimer_ = 0.0f;                // «коёот-таймер»: запрыгивание на край после схода
    float jumpBufferTimer_ = 0.0f;            // буфер нажатия Space до приземления
    float fallSpeedOnLand_ = 0.0f;            // скорость в момент касания земли

    // Динамическая камера от 1-го лица
    float headBobPhase_ = 0.0f;
    float headBobIntensity_ = 0.0f;           // 0..1, плавное нарастание покачки при разгоне
    float landDuckOffset_ = 0.0f;             // просадка камеры при приземлении
    float camShakeAmount_ = 0.0f;             // тряска от взрывов/отдачи
    float shakePhase_ = 0.0f;                 // фаза детерминированного шума тряски
    // Индикатор направления удара: 4 сектора (перед/право/зад/лево) вспыхивают
    // в ту сторону, ОТКУДА прилетело. Без него игрок вертится наугад.
    SharedPtr<BorderImage> dmgDirArc_[4];
    float dmgDirTimer_ = 0.0f;                // общий таймер жизни
    int   dmgDirSector_ = 0;                  // последний сектор (для яркости)
    float currentFov_ = 75.0f;                // плавно интерполируемый FOV
    
    // Временные переменные
    float messageTimer_ = 0.0f;
    float damageFlashTimer_ = 0.0f;
    float timeAcc_ = 0.0f;
    Vector<PendingRemove> pendingRemoves_;

    // === GAME OVER / смерть игрока ===
    bool gameOver_ = false;
    SharedPtr<UIElement> gameOverPanel_;
    SharedPtr<Text> gameOverStatsText_;
    String lastGameOverStats_;

    // === Game feel: hitmarker, низкое HP, трейсеры, снаряды врагов ===
    float hitMarkerTimer_ = 0.0f;       // >0 — показывать крестик попадания
    float hitKillTimer_ = 0.0f;         // >0 — красная версия (смертельный выстрел)
    Vector<SharedPtr<UIElement>> hitMarkerBars_;
    BorderImage* lowHealthVignette_ = nullptr; // пульсирующая красная рамка при HP<30
    Vector<SharedPtr<BorderImage>> vignetteEdges_; // 4 полосы виньетки низкого HP
    struct TracerData {
        SharedPtr<Node> node_;
        float ttl_ = 0.0f;
    };
    Vector<TracerData> tracers_;        // видимые трассеры пуль
    struct ProjectileData {
        SharedPtr<Node> node_;
        Vector3 vel_;
        float ttl_ = 0.0f;
        float damage_ = 10.0f;
    };
    Vector<ProjectileData> enemyProjectiles_; // снаряды роботов-стрелков
    bool minigunSpinupActive_ = false;    // миниган стреляет → игрок замедлен

    // Новый контент: режимы, оружие, скины, арена
    GameMode gameMode_ = MODE_RANGE;

    // ===== Главное меню / 4K настройки / арена с волнами =====
    bool inMenu_ = true;            // игра стартует в главном меню (после 4K загрузочного экрана)
    int menuSel_ = 0;               // 0 тир, 1 арена, 2 баня, 3 рулетка, 4 миниигры, 5 настройки, 6 выход
    bool inSettings_ = false;
    int settingsSel_ = 0;
    static constexpr int SETTINGS_ROW_COUNT = 22;   // 14 настроек + 1 язык + 6 привязок + «Готово»
    int gfxQualityIdx_ = 2;         // 0=НИЗКИЙ 1=СРЕДНИЙ 2=ВЫСОКИЙ PBR (быстрый 4K баланс) 3=4K УЛЬТРА

    // ── Авто-детект железа (см. src/PerfTier.h) ─────────────────────────────
    // На встройке пресет ставится ДО первого кадра, а не после двух секунд
    // просадки, как это делал adaptive quality.
    int   gpuTier_ = Perf::TIER_UNKNOWN;
    String gpuRendererName_;                 // сырая строка GL_RENDERER для F3
    bool  settingsFileHasGfx_ = false;       // в settings.ini была секция graphics
    // ── Долговечность прогресса и диагностика (см. docs/AUDIT-PRODUCT-2026-12-03.md) ──
    // Запись настроек на каждое мелкое событие (F8, достижение, покупка) давала
    // рывок кадров; вместо этого копим пометку и пишем раз в 5 секунд и при выходе.
    bool  settingsDirty_ = false;
    float settingsFlushTimer_ = 0.0f;
    bool  settingsFlushedOnExit_ = false;   // Stop() уже сохранил — повторно не пишем
    bool  settingsRecovered_ = false;       // битый settings.ini отложен в сторону при старте
    String recoveredSettingsPath_;
    int gfxResIdx_ = 0;             // 0=АВТО(МОНИТОР) 1=3840x2160(4K) 2=2560x1440(2K) 3=1920x1080 4=1280x720
    int gfxDisplayMode_ = 0;        // 0=ОКНО 1=БЕЗ РАМКИ 2=ПОЛНЫЙ ЭКРАН
    int gfxMonitorIdx_ = 0;         // выбранный монитор (для систем с 2+ мониторами)
    int gfxMsaaIdx_ = 1;            // 0=ВЫКЛ 1=2x 2=4x 3=8x
    int gfxShadowIdx_ = 1;          // 0=1024 1=2K PCF 2=4K ULTRA
    int gfxGlowIdx_ = 1;            // 0=ВЫКЛ 1=МЯГКИЙ HDR 2=КИНО HDR
    bool gfxSsao_ = false;          // SSAO4K (опционально, в ВЫСОКОМ по умолчанию выкл для 0 лагов)
    bool gfxHdr_ = true;            // ACES Filmic HDR тонмаппинг
    bool gfxFxaa_ = true;           // FXAA 3.11
    bool gfxSharpen_ = true;        // Contrast-Adaptive 4K Sharpening (CAS)
    bool gfxVsync_ = false;         // вертикальная синхронизация
    int gfxFpsIdx_ = 1;             // 0=60 FPS 1=120 FPS 2=БЕЗ ЛИМИТА 3=240 FPS
    int gfxAnisoIdx_ = 2;           // 0=Билинейная 1=Трилинейная 2=Анизотропная 16x
    float fovBase_ = 90.0f;         // базовый горизонтально-комфортный FOV 4K (75..115)
    float uiScale_ = 1.0f;          // авто-масштаб интерфейса под 1080p / 1440p / 4K UHD (3840x2160 -> 2.0x)
    int S(float px) const { return Max(1, (int)(px * uiScale_ + 0.5f)); }
    int SF(int pt) const  { return Max(9, (int)(pt * uiScale_ + 0.5f)); }
    // Текстуры, к которым применяется настройка фильтрации
    Vector<Texture*> anisoTextures_;
    float sfxVolume_ = 0.8f;
    float musicVolume_ = 0.35f;
    bool disableStartupAudio_ = false; // SDL preflight found no usable output device
    SharedPtr<UIElement> mainMenuPanel_;
    Vector<SharedPtr<Text>> mainMenuItems_;
    // Элементы меню для анимации (заголовок, подзаголовок, плашка, подсказка, частицы)
    SharedPtr<Text> menuTitle_;
    SharedPtr<Text> menuSub_;
    SharedPtr<Text> menuHint_;
    SharedPtr<BorderImage> menuPlate_;
    SharedPtr<BorderImage> menuAccentBar_;
    Vector<SharedPtr<BorderImage>> menuParticles_;
    Vector<float> menuParticlePhase_;
    Vector<float> menuParticleX_;
    Vector<float> menuParticleSpeed_;
    SharedPtr<Text> gameOverTitle_;
    SharedPtr<Text> gameOverHint_;
    float gameOverPulse_ = 0.0f;
    IntVector2 goBasePos_;   bool goBasePosSet_ = false;   // база для пульсации GAME OVER
    IntVector2 menuTitleBase_, menuPlateBase_, menuBarBase_;
    bool menuBasesSet_ = false;                              // базы параллакса меню
    float menuIntroTimer_ = 2.0f;                           // мягкое появление после загрузки
    Vector<UIElement*> menuRows_;                            // подложки строк меню (MenuRow0..3)
    SharedPtr<UIElement> settingsPanel_;
    Vector<SharedPtr<Text>> settingsItems_;
    // Арена: волны роботов-курят (6 пород в 2.2: + Камикадзе с C4 и Реактивная Валькирия-Дрон!)
    enum EnemyType { E_MELEE = 0, E_CHARGER, E_SHOOTER, E_BOSS, E_KAMIKAZE, E_DRONE, E_TYPE_COUNT };
    struct EnemyData {
        WeakPtr<Node> node_;
        int colliderIdx_ = -1;           // индекс в Lite-реестре коллайдеров
        float health_ = 100.0f;
        float maxHealth_ = 100.0f;
        bool alive_ = true;
        Vector3 patrolCenter_;
        float patrolRadius_ = 4.0f;
        float phase_ = 0.0f;
        float speed_ = 1.6f;
        int scoreValue_ = 150;
        // === ИИ нового поколения ===
        EnemyType type_ = E_MELEE;
        float attackTimer_ = 0.0f;      // кулдаун контактной атаки / стрельбы
        float strafePhase_ = 0.0f;      // петляние при сближении
        float burstShots_ = 0.0f;       // очередь выстрелов стрелка
        float burstTimer_ = 0.0f;       // таймер между одиночными в очереди
        float recoilKick_ = 0.0f;       // визуальный «откат» стрелка
        float cryoSlowTimer_ = 0.0f;    // короткое замедление от CRYO LANCE
        float cryoSlowMul_ = 1.0f;
        // === Куриная анимация (ходьба, клевки, взмахи, выпад клювом) ===
        WeakPtr<Node> headNode_, wingLNode_, wingRNode_, legLNode_, legRNode_, tailNode_;
        float animPhase_ = 0.0f;
        float cluckTimer_ = 5.0f;        // случайное кудахтанье в простое
        float lungeTimer_ = 0.0f;        // выпад клювом вперёд при ударе
        bool  enraged_ = false;          // фаза ярости Мега-Индюка (<50% HP)
        // === Реакция на попадание (CombatCore.h) ===
        float stagger_ = 0.0f;           // оглушение: не атакует и стоит на месте
        Vector3 knock_ = Vector3::ZERO;  // откид по XZ, м/с, гаснет экспонентой
    };
    Vector<EnemyData> enemies_;
    struct EnemyCorpse {
        SharedPtr<Node> node_;
        float age_ = 0.0f;
        float maxAge_ = 3.5f;
        float fallSide_ = 1.0f;
        float startY_ = 0.06f;
    };
    Vector<EnemyCorpse> corpses_;
    // enemyNodes_ убран: он держал SharedPtr на уже удалённых роботов (утечка узла на каждое убийство).
    // Живыми нодами владеет сцена, EnemyData хранит WeakPtr.
    // === Lite-мишени и Lite-осколки (без Bullet) ===
    struct MovingTargetLite {
        SharedPtr<Node> node_;
        Vector3 vel_ = Vector3::ZERO;
        int colliderIdx_ = -1;
    };
    Vector<MovingTargetLite> movingTargetsLite_;
    struct DebrisData {
        SharedPtr<Node> node_;
        Vector3 pos_ = Vector3::ZERO;
        Vector3 vel_ = Vector3::ZERO;
        Vector3 spin_ = Vector3::ZERO;
        float ttl_ = 4.0f;
    };
    Vector<DebrisData> debrisLite_;

    // === Пикапы (аптечки, патроны, титановая броня, кибер-овердрайв) ===
    struct PickupData {
        SharedPtr<Node> node_;
        Vector3 home_ = Vector3::ZERO;
        int type_ = 0;             // 0 = аптечка, 1 = патроны, 2 = броня +50, 3 = овердрайв x2
        float respawn_ = 0.0f;     // >0 — подобран, ждёт респавна
    };
    Vector<PickupData> pickups_;
    SharedPtr<Material> pickupHealMat_;
    SharedPtr<Material> pickupAmmoMat_;
    SharedPtr<Material> pickupArmorMat_;
    SharedPtr<Material> pickupOverdriveMat_;

    // === Взрывоопасные бочки (Hazard Barrels, Collision::BARREL) ===
    struct ExplosiveBarrel {
        SharedPtr<Node> node_;
        SharedPtr<Node> beacon_;
        Vector3 home_ = Vector3::ZERO;
        int colliderIdx_ = -1;
        float hp_ = 45.0f;
        bool exploded_ = false;
        float respawn_ = 0.0f;
    };
    Vector<ExplosiveBarrel> barrels_;

    // === Всплывающие 4K цифры урона и КРИТ ХЭДШОТОВ (WorldToScreenPoint) ===
    struct FloatingDmg {
        SharedPtr<Text> label_;
        Vector3 worldPos_;
        Vector3 vel_;
        float life_ = 0.85f;
        float maxLife_ = 0.85f;
        bool crit_ = false;
    };
    Vector<FloatingDmg> floatingDmgs_;

    // === Новые способности игрока: тактический рывок (Dash), удар крылом (Melee), Овердрайв, Лазер, Осмотр ===
    float dashCooldown_ = 0.0f;
    float dashTimer_ = 0.0f;
    Vector3 dashDir_ = Vector3::ZERO;
    float meleeCooldown_ = 0.0f;
    float meleeAnimTimer_ = 0.0f;
    float overdriveTimer_ = 0.0f;
    float inspectTimer_ = 0.0f;
    bool laserOn_ = true;
    SharedPtr<Node> laserDotNode_;
    SharedPtr<Material> laserDotMat_;
    bool photoMode_ = false;
    bool showTelemetry_ = false;
    bool adaptiveQuality_ = true;   // авто-подстройка качества под FPS [F7]
    int  adaptiveTier_ = 0;          // сколько раз уже снижали (не больше MAX)
    float perfAccum_ = 0.0f;         // окно измерения для авто-качества
    unsigned perfFrames_ = 0;
    float telemetryAccum_ = 0.0f;   // окно усреднения FPS
    unsigned telemetryFrames_ = 0;
    float telemetryMinMs_ = 0.0f;
    SharedPtr<Text> telemetryText_;
    SharedPtr<BorderImage> telemetryBg_;

    // === Тактический 4K радар / миникарта (правый верх под счётом или левый верх) ===
    SharedPtr<BorderImage> radarBg_;
    SharedPtr<BorderImage> radarSweep_;
    Vector<SharedPtr<BorderImage>> radarBlips_;
    SharedPtr<BorderImage> hudArmorBarBg_, hudArmorBarFill_;
    SharedPtr<BorderImage> hudDashBarBg_, hudDashBarFill_;
    SharedPtr<Text> statusBuffText_;

    int waveNum_ = 0;
    float waveRespawnTimer_ = 0.0f;
    // Комбо и рекорды
    int comboCount_ = 0;
    float comboTimer_ = 0.0f;
    int bestCombo_ = 0;
    int highScore_ = 0;
    float rangeRespawnTimer_ = 0.0f;
    SharedPtr<Material> robotBodyMat_;

    // === Куриные материалы (перья, гребень, клюв, лапы, яйца) ===
    SharedPtr<Material> chickWhite_, chickBrown_, chickBlack_, chickBoss_, chickKamikaze_, chickDrone_;
    SharedPtr<Material> combMat_, beakMat_, legMat_, eggMat_, featherMat_;

    // === 2.2 CYBER OVERLOAD: Джамп-пады, Плазмомет, Кластерные гранаты [G], Авто-турели [T], Перки [B], Погода [F8], Достижения ===
    struct JumpPadData {
        SharedPtr<Node> node_;
        SharedPtr<Node> ringNode_;
        Vector3 pos_ = Vector3::ZERO;
        float phase_ = 0.0f;
    };
    Vector<JumpPadData> jumpPads_;
    float jumpPadCooldown_ = 0.0f;
    bool airborneFromPad_ = false;

    struct PlasmaBoltData {
        SharedPtr<Node> node_;
        Vector3 vel_ = Vector3::ZERO;
        float damage_ = 56.0f;
        float ttl_ = 2.6f;
        int bouncesLeft_ = 1;
    };
    Vector<PlasmaBoltData> playerPlasmaBolts_;

    struct ThrownGrenade {
        SharedPtr<Node> node_;
        Vector3 pos_ = Vector3::ZERO;
        Vector3 vel_ = Vector3::ZERO;
        float fuse_ = 1.45f;
    };
    Vector<ThrownGrenade> thrownGrenades_;
    float grenadeCooldown_ = 0.0f;

    struct TurretData {
        SharedPtr<Node> node_;
        WeakPtr<Node> headNode_;
        Vector3 pos_ = Vector3::ZERO;
        float ttl_ = 22.0f;
        float fireTimer_ = 0.25f;
    };
    Vector<TurretData> turrets_;
    float turretCooldown_ = 0.0f;

    // Кибер-кредиты и перки прокачки в забеге [B]
    int credits_ = 0;
    int perkHpLvl_  = 0;
    int perkRofLvl_ = 0;
    int perkDmgLvl_ = 0;
    int perkSpdLvl_ = 0;
    bool perkShopOpen_ = false;
    SharedPtr<UIElement> perkShopPanel_;
    SharedPtr<Text> perkShopBody_;

    // Серии быстрых убийств (Multi-Kill) и кинематографический Bullet-Time
    int multiKillCount_ = 0;
    float multiKillTimer_ = 0.0f;
    float slowMoTimer_ = 0.0f;
    int barrelsDetonatedRun_ = 0;

    // 4 атмосферных пресета освещения/тумана арены [F8]
    int atmosphereIdx_ = 0;

    // === 2.3 ULTRA CYBER EVOLUTION: Грэппл-крюк [Z], Орбитальный удар [X], Мутаторы волн, Погода 3D, Музыка [M] ===
    bool grappleActive_ = false;
    float grappleCooldown_ = 0.0f;
    float grappleTime_ = 0.0f;
    Vector3 grappleAnchor_ = Vector3::ZERO;
    SharedPtr<Node> grappleBeamNode_;

    float orbitalCharge_ = 0.0f;
    struct OrbitalStrikeFX {
        SharedPtr<Node> beamNode_;
        SharedPtr<Node> ringNode_;
        Vector3 pos_ = Vector3::ZERO;
        float ttl_ = 1.15f;
        float maxTtl_ = 1.15f;
    };
    Vector<OrbitalStrikeFX> orbitalStrikes_;

    int activeMutator_ = Cyber::MUT_STANDARD;
    int musicTrackIdx_ = 0;

    struct WeatherMote {
        SharedPtr<Node> node_;
        Vector3 offset_ = Vector3::ZERO;
        float speed_ = 3.0f;
        float phase_ = 0.0f;
    };
    Vector<WeatherMote> weatherMotes_;
    int weatherAtmBuilt_ = -1;

    // 14 постоянных достижений (битовая маска в settings.ini, вкл. 2 банных)
    int achievementsMask_ = 0;
    SharedPtr<BorderImage> achievToastBg_;
    SharedPtr<Text> achievToastText_;
    float achievToastTimer_ = 0.0f;

    // === 2.4 СИМУЛЯТОР ПАРНОЙ «КОЧЕТ В БАНЬКЕ» (src/BanyaSim.h: 14 концовок, 57 загадок, баффы Арены) ===
    Banya::Simulator banyaSim_{0xC0C4E7u};
    bool  banyaOpen_          = false;
    bool  banyaFromMenu_      = false;
    bool  banyaRewardApplied_ = false;
    int   banyaBuffTier_      = 0;     // 0=нет, 1=Банный закал (+25 HP/Armor), 2=Ковш Смотрящего (+50 HP/Armor, +15% DMG, +35% Орбита)
    int   banyaBonusCredits_  = 0;     // заработанные в бане кредиты (переносятся в бой)
    float banyaVenikAnim_     = 0.0f;
    float banyaCaptionTimer_  = 0.0f;
    float banyaLastWarnTime_  = -12.0f;
    float banyaSteamAcc_      = 0.0f;
    Vector3 banyaDoorPos_{-28.0f, 0.0f, -30.2f};
    float banyaPromptCooldown_ = 0.0f;

    SharedPtr<UIElement>   banyaPanel_, banyaSceneBox_, banyaRiddleBox_, banyaEndBox_, banyaStatsBox_;
    SharedPtr<BorderImage> banyaHeatWash_, banyaAirWash_, banyaColdWash_, banyaEndTint_;
    SharedPtr<Text>        banyaTempText_, banyaMoodText_, banyaClockText_, banyaCaptionText_, banyaBadgeText_;
    SharedPtr<BorderImage> banyaBarSteam_, banyaBarFire_, banyaBarAir_, banyaBarLife_, banyaBarTime_;
    SharedPtr<Text>        banyaRiddleQ_, banyaRiddleTime_, banyaRiddleFb_;
    SharedPtr<BorderImage> banyaRiddleTimerBar_;
    SharedPtr<BorderImage> banyaRiddleOptBg_[4];
    SharedPtr<Text>        banyaRiddleOptTxt_[4];
    SharedPtr<BorderImage> banyaActBtnBg_[5];
    SharedPtr<BorderImage> banyaStatsBtnBg_;
    SharedPtr<Text>        banyaEndTitle_, banyaEndText_, banyaEndHint_, banyaEndStats_;
    SharedPtr<BorderImage> banyaEndBtnRestart_, banyaEndBtnStats_, banyaEndBtnBack_;
    SharedPtr<Text>        banyaStatsRunText_, banyaStatsAllText_;
    SharedPtr<BorderImage> banyaStatsCloseBtn_;

    // Реалистичная изолированная 3D-сцена парной «КОЧЕТ В БАНЬКЕ» + пул 3D-частиц
    struct Banya3DFxMote {
        SharedPtr<Node> node_;
        SharedPtr<Material> mat_;
        Vector3 pos_ = Vector3::ZERO;
        Vector3 vel_ = Vector3::ZERO;
        float life_ = 0.0f;
        float ttl_ = 1.0f;
        float baseScale_ = 0.2f;
        float spin_ = 0.0f;
        int kind_ = -1; // 0=steam, 1=smoke, 2=drop, 3=leaf, 4=snow, 5=ember, 6=spark
        bool active_ = false;
    };
    SharedPtr<Scene>      banyaScene_;
    SharedPtr<Viewport>   banyaViewport_;
    SharedPtr<RenderPath> banyaRenderPath_;
    SharedPtr<Zone>       banyaZone_;
    SharedPtr<Node>       banyaCamNode_;
    SharedPtr<Node>       banyaRooster3D_, banyaRoosterHead3D_, banyaRoosterWingL3D_, banyaRoosterWingR3D_, banyaRoosterTail3D_;
    SharedPtr<Node>       banyaRoosterCrown3D_, banyaRoosterCap3D_, banyaRoosterEyeL3D_, banyaRoosterEyeR3D_;
    SharedPtr<Node>       banyaVenik3D_, banyaLadle3D_, banyaNeedle3D_, banyaDoor3D_, banyaFlamesRoot3D_;
    SharedPtr<Light>      banyaFireLight_, banyaLampLight_, banyaWindowLight_;
    SharedPtr<Material>   banyaRoosterBodyMat_, banyaCombMat_, banyaEmberBedMat_, banyaFlameMat_, banyaGlassMat_, banyaWaterMat_;
    Vector<SharedPtr<Material>> banyaStoneMats_;
    Vector<SharedPtr<Node>>     banyaWindowSnow3D_;
    Vector<Banya3DFxMote>       banya3DFxPool_;
    int                   banya3DFxCursor_ = 0;
    float                 banyaLadleAnim_ = 0.0f;
    float                 banyaDoorTimer_ = 0.0f;
    String                lastBanyaBadge_, lastBanyaTemp_, lastBanyaMood_, lastBanyaClock_;
    String                lastBanyaRiddleQ_, lastBanyaRiddleTime_, lastBanyaRiddleFb_;
    int                   lastBanyaBarW_[5] = { -1, -1, -1, -1, -1 };

    // === 2.5 НАТИВНОЕ 3D 4K VIP-КАЗИНО [J] («Золотая Рулетка» + «Кибер-Слоты 777», 100% РОФЛ) ===
    struct Casino3DFxMote {
        SharedPtr<Node> node_;
        SharedPtr<Material> mat_;
        Vector3 pos_ = Vector3::ZERO;
        Vector3 vel_ = Vector3::ZERO;
        float life_ = 0.0f;
        float ttl_ = 1.0f;
        float baseScale_ = 0.1f;
        float spin_ = 0.0f;
        int kind_ = 0; // 0=золотая 3D-монета, 1=HDR искра джекпота
        bool active_ = false;
    };
    bool casinoOpen_ = false;
    bool casinoFromMenu_ = true;
    bool casinoSlotsMode_ = false;
    bool casinoDisclaimerAck_ = false;
    bool casinoDisclaimerVisible_ = false;
    Casino::Bet casinoBet_{};
    int casinoBalance_ = 1000;
    // ── Экономика скинов ──────────────────────────────────────────────────
    // Инвентарь и панель живут всё время работы приложения: скины — общий
    // прогресс, а не состояние одного захода в казино.
    // Ступень качества казино (0 кино .. 3 быстро). Считается один раз из
    // автодетекта GPU + разрешения и потом подстраивается по замеру кадра.
    int casinoTier_ = CasinoPerf::TIER_HIGH;
    bool casinoTierResolved_ = false;
    float casinoStableSec_ = 0.0f;     // сколько держится текущий режим
    float casinoSlowMs_ = 0.0f;        // замер кадра для телеметрии (не влияет на вид)
    int   banyaBatchSaved_ = 0;        // сколько draw call снял батч парной
    SharedPtr<Material> contactShadowMat_;  // мягкая контактная тень под объектами
    int lastStuckFrames_ = 0;               // диагностика: сколько кадров игрок был в геометрии
    float casinoPerfAccum_ = 0.0f;     // накопленное время замера
    int   casinoPerfFrames_ = 0;
    SharedPtr<Light> casinoSpotLight_; // spot на колесо (тени по ступени)
    // Диагностика батчинга: сколько draw call'ов в зале и сколько из них
    // можно слить. Заполняется при создании сцены, показывается в F3.
    // Лимит диагностического учёта. Деталей зала после пакета «красиво»
    // стало ~131 — берём 320 с запасом, чтобы счётчик не обрезал профиль.
    static const int kCasinoBatchMax = 320;
    CasinoBatch::Item casinoBatchItems_[kCasinoBatchMax];
    int casinoBatchCount_ = 0;
    int casinoBatchSaved_ = 0;      // сколько вызовов даст слияние
    int casinoBatchCalls_ = 0;      // сколько вызовов сейчас
    void* casinoMatIds_[32];
    int casinoMatIdCount_ = 0;
    SkinInv::Inventory skinInv_;
    std::unique_ptr<SkinShopUI::Panel> skinShop_;
    bool skinShopOpen_ = false;
    int casinoLastResult_ = -1;
    int casinoPendingResult_ = -1;
    int casinoWins_ = 0;
    int casinoLosses_ = 0;
    int casinoMaxWin_ = 0;
    int casinoSessionSpins_ = 0;
    int casinoLastPayout_ = 0;
    float casinoSpinTimer_ = 0.0f;
    float casinoSpinDur_ = 2.8f;
    float casinoResultFlash_ = 0.0f;
    float casinoCamModeBlend_ = 0.0f;
    // ── Кинематика крупного плана рулетки ────────────────────────────────
    // «Приближается колесо, видно как шарик крутится и что выпало, а потом
    // полно». Время идёт непрерывно, фазы и камера считаются в
    // CasinoCinematic.h (там же их проверяет test_casino_cine).
    float casinoCineT_ = 0.0f;        // время кинематики
    float casinoCineSpin_ = 2.85f;    // длительность текущего спина
    bool  casinoCineActive_ = false;
    // Пока показано крупное число, спин уже выплачен, но новый ставить
    // нельзя. Отдельный флаг, потому что продлевать casinoSpinTimer_ нельзя:
    // физика колеса приняла бы это за новый спин и шарик прыгнул обратно
    // на трек.
    bool  casinoCineHold_ = false;
    // Последняя нажатая клавиша — в телеметрии (F3). Позволяет отличить
    // «SDL не отдаёт клавиши» от «раскладка подменила символ».
    unsigned lastScanCode_ = 0;
    int      lastKeyCode_ = 0;
    bool     stitchedDesktopWarned_ = false;
    int      gfxWindowStripe_ = -1;   // -1 = половин нет; 0/1 = половина склейки
    float casinoWheelAngle_ = 0.0f;
    float casinoWheelVel_ = 18.0f;
    float casinoBallAngle_ = 0.0f;
    float casinoBallStartAngle_ = 0.0f;
    float casinoBallDropProg_ = 0.0f;
    int   casinoBallTargetSector_ = 0;
    bool  casinoBallSettled_ = true;
    // Честный RNG казино (xoshiro256**, сид из энтропии) и физическая траектория текущего спина.
    Casino::Rng casinoRng_;
    RouletteSim::Track casinoTrack_;
    size_t casinoEventIdx_ = 0;   // следующий непроигранный удар шарика
    // Экономика (виртуальные кредиты): награды за раунд, ежедневный бонус, помощь.
    int econRoundEarned_ = 0;     // сколько уже заработано в текущей волне (против фарма)
    int econDailyDay_ = 0;        // день последнего ежедневного бонуса (дни с эпохи)
    int econDailyStreak_ = 0;     // серия дней подряд
    int econRescueDay_ = 0;       // день последней помощи при банкротстве
    bool  casinoTrackValid_ = false;
    float casinoTrackBaseWheel_ = 0.0f;
    float casinoSlotAngle_[3] = { 300.0f, 60.0f, 240.0f };
    float casinoSlotStartAngle_[3] = { 0.0f, 0.0f, 0.0f };
    float casinoSlotTargetAngle_[3] = { 300.0f, 60.0f, 240.0f };
    bool  casinoSlotStopped_[3] = { true, true, true };
    float casinoLeverPull_ = 0.0f;
    int slotReels_[3] = { Casino::SYM_SEVEN, Casino::SYM_ROOSTER, Casino::SYM_CROWN };
    int slotPendingReels_[3] = { 0, 0, 0 };
    Vector<int> casinoHistory_;

    SharedPtr<Scene>      casinoScene_;
    SharedPtr<Viewport>   casinoViewport_;
    SharedPtr<RenderPath> casinoRenderPath_;
    SharedPtr<Zone>       casinoZone_;
    SharedPtr<Node>       casinoCamNode_;
    SharedPtr<Light>      casinoChandelierLight_, casinoWheelSpot_, casinoNeonLightL_, casinoNeonLightR_;
    // «Камни» по ободу колеса. Разгораются от скорости вращения — это и есть
    // та самая ювелирная подсветка, которая не выглядит гирляндой.
    Vector<SharedPtr<Node>> casinoRimJewels_;
    // Пул летящих фишек и их полёт (позиция + скорость + вращение).
    Vector<SharedPtr<Node>> casinoFlyingChips_;
    struct FlyingChip {
        bool  active_ = false;
        float t_ = 0.0f;
        Vector3 from_, to_;
        float spinDeg_ = 0.0f;
    };
    Vector<FlyingChip> casinoFlyingChipState_;
    // Лежащие фишки на клетках стола (49) и сколько их на каждой клетке.
    Vector<SharedPtr<Node>> casinoTableChips_;
    int                     casinoTableChipCount_[49] = {};
    // Подсветка-«пульс» клетки на 3D-столе после ставки: 0 — погасла.
    float                   casinoTableCellPulse_[49] = {};
    // Задержка появления стопки на клетке: пока фишка летит, стопки нет.
    float                   casinoTableCellDelay_[49] = {};
    // Прогресс «сгребания» фишек в банк (1 — уже убраны).
    float                   casinoSweepT_ = 1.0f;
    SharedPtr<Node>       casinoChandelierNode_, casinoWheelHub_, casinoWheelDrum_, casinoWheelTurret_, casinoPocketMarker_;
    SharedPtr<Node>       casinoBallPivot_, casinoBallNode_, casinoDollyNode_;
    SharedPtr<Node>       casinoChipStacks_[6];
    // Владельцы материалов фишек: держат их живыми для пула и стола.
    Vector<SharedPtr<Material>> casinoChipMats_;
    SharedPtr<Node>       casinoRoosterNode_, casinoRoosterHead_, casinoRoosterWingL_, casinoRoosterWingR_;
    SharedPtr<Node>       casinoSlotMachineNode_, casinoSlotLever_;
    SharedPtr<Node>       casinoSlotDrum_[3];
    Vector<SharedPtr<Material>> casinoSlotBeaconMats_;
    SharedPtr<Material>   casinoRoosterMoodMat_, casinoNeonSignMat_;
    Vector<Casino3DFxMote> casino3DFxPool_;
    int                   casino3DFxCursor_ = 0;

    SharedPtr<UIElement> casinoPanel_, casinoDisclaimerBox_;
    SharedPtr<BorderImage> casinoWheelCard_, casinoSpinButton_, casinoBetButton_, casinoChipButton_, casinoNumberButton_, casinoTopupButton_, casinoCloseButton_, casinoModeButton_;
    SharedPtr<BorderImage> casinoQuickRedBtn_, casinoQuickBlackBtn_, casinoQuickZeroBtn_, casinoQuickDoubleBtn_, casinoInfoBtn_, casinoDisclaimerBtn_;
    SharedPtr<BorderImage> casinoNumMinusBtn_, casinoNumPlusBtn_, casinoChipMinusBtn_, casinoChipPlusBtn_;
    SharedPtr<Text> casinoTitleText_, casinoRoflBannerText_, casinoBalanceText_, casinoStatusText_, casinoWheelText_, casinoBetText_, casinoResultText_, casinoStatsText_, casinoHistoryText_;
    // Крупное число, которое выпало: видно только во время кинематики,
    // крупным планом над колесом, и гаснет с возвратом камеры в зал.
    float casinoCineFov_ = 0.0f;   // 0 = FOV не подменяется
    bool  casinoCinePocketDone_ = false; // «щелчок» шарика в лунку уже сыгран
    // Наводка камеры на выпавший сектор. Угол колеса за время подлёта уезжает
    // на десятки градусов, а «скачок через 360» вообще развернул бы камеру
    // назад, поэтому цель доводится плавно и по кратчайшей дуге.
    float casinoCineAimDeg_ = 0.0f;
    bool  casinoCineAimValid_ = false;
    SharedPtr<BorderImage> casinoCineBadge_;
    SharedPtr<Text>        casinoCineBadgeText_;
    SharedPtr<Text>        casinoCineBadgeSub_;

    Arcade::PixelArcadeSim arcadeSim_;
    bool                   arcadeOpen_ = false;
    bool                   arcadeFromMenu_ = false;
    SharedPtr<UIElement>   arcadePanel_, arcadeCanvas_;
    SharedPtr<Text>        arcadeTitleText_, arcadeScoreText_, arcadeHintText_, arcadeOverlayText_;
    Vector<SharedPtr<BorderImage>> arcadeRectPool_;
    Vector<SharedPtr<BorderImage>> arcadeGameTabs_;
    SharedPtr<Material> decalMat_;     // пулевые отверстия
    SharedPtr<Material> shockMat_;     // ударная волна взрыва
    SharedPtr<Material> shellMat_;     // латунные гильзы
    SharedPtr<Material> spawnRingMat_;  // круг появления курицы

    struct ShockwaveData { SharedPtr<Node> node_; float ttl_ = 0.6f; float max_ = 0.6f; };
    Vector<ShockwaveData> shockwaves_;
    Vector<SharedPtr<Node>> decals_;   // пулевые отверстия (не копим больше 60)
    // (robotEyeMat_ убран: глаза роботов кэшируются в EnsureEyeMaterials)
    int currentWeapon_ = W_RIFLE;
    int currentSkin_ = 0;
    Vector<SharedPtr<Node>> decoNodes_;

    // Анимированный декор: голограмма над ареной, вращающиеся кольца, качающиеся фонари
    struct AnimatedDeco {
        SharedPtr<Node> node_;
        Vector3 pos_;
        float spin_ = 0.0f;      // градусов в секунду вокруг Y
        float bobAmp_ = 0.0f;    // амплитуда вертикального покачивания
        float bobSpeed_ = 1.0f;
        float phase_ = 0.0f;
    };
    Vector<AnimatedDeco> animatedDeco_;
    Light* neonLightA_ = nullptr;   // пульсирующая подсветка арены
    Light* neonLightB_ = nullptr;
    SharedPtr<Text> weaponNameText_;
    bool armoryOpen_ = false;
    SharedPtr<UIElement> armoryPanel_;
    Vector<SharedPtr<Text>> armoryWeaponRows_;
    Vector<SharedPtr<Text>> armorySkinRows_;
    SharedPtr<UIElement> hudPanelBg_;
    SharedPtr<BorderImage> hudHpBarBg_, hudHpBarFill_, hudAmmoBarBg_, hudAmmoBarFill_;
    static constexpr float HUD_BAR_W = 260.0f;
    SharedPtr<Text> helpText_;
    // === Новые элементы HUD: баннер волны, полоса босса, лента событий ===
    SharedPtr<Text> waveBanner_;
    float waveBannerTimer_ = 0.0f;
    Color waveBannerColor_ = Color(1.0f, 0.85f, 0.25f, 1.0f);  // UIElement::GetColor() в 1.8 требует Corner
    SharedPtr<BorderImage> bossBarBg_, bossBarFill_;
    SharedPtr<Text> bossBarText_;
    SharedPtr<Text> killFeedText_;
    struct FeedEntry { String text_; float ttl_ = 0.0f; };
    Vector<FeedEntry> killFeed_;
    float arenaTime_ = 0.0f;      // время, прожитое в арене (статистика)
    int mouseSensIdx_ = 1;        // 0 — низкая, 1 — обычная, 2 — высокая
    int locLanguage_ = 0;         // Loc::Lang: 0 русский, 1 english, 2 deutsch, 3 latviešu

    // ── Переназначение управления ───────────────────────────────────────────
    // Канонические клавиши (ASCII, как SDLK_*) хранятся в KeyBinds.h; здесь —
    // состояние диалога «нажмите новую клавишу».
    Binds::Binding keyBinds_ = Binds::Defaults();
    bool awaitingKeyBind_ = false;     // ждём нажатия для строки settingsSel_
    String keyBindMessage_;            // «W уже занята: Назад» и подобное

    // ── Геймпад (src/Gamepad.h) ─────────────────────────────────────────────
    // Urho3D отдаёт оси уже в -1..1, поэтому адаптер в RawInput тривиален,
    // а вся логика (зона, курок, присед) живёт в тестируемом модуле.
    Pad::Intent padIntent_;
    bool padConnected_ = false;
    Pad::Device inputDevice_ = Pad::DEVICE_KEYBOARD_MOUSE;
    static constexpr float PAD_AIM_SPEED = 150.0f;   // град/сек на полный наклон стика

    // ── Локализация (src/Loc.h) ─────────────────────────────────────────────
    // Таблицы Data/Strings*.json существовали давно, но код не читал их ни разу.
    Loc::Catalog locCatalog_;
    Loc::Lang locLang_ = Loc::LANG_RU;
    // Перевод по ключу; если в каталоге нет — отдаём переданный русский текст,
    // чтобы новый код не ломался из-за ещё не добавленной строки.
    String Tr(const char* key, const char* fallbackRu) const {
        const std::string translated = locCatalog_.Translate(key, locLang_);
        if (translated.empty() || translated == key) return String(fallbackRu);
        return String(translated.c_str());
    }

    // Справка по управлению (F1). При первом старте показывается автоматически.
    SharedPtr<UIElement> helpPanel_;
    bool helpOpen_ = false;
    bool helpShownOnce_ = false;   // подсказка по управлению: прячется вместе с HUD
    bool firstRunIntro_ = false;   // показать экран «с чего начать» на первом старте
    
    // Ресурсы
    Model* boxModel_ = nullptr;
    Model* sphereModel_ = nullptr;
    Model* planeModel_ = nullptr;
    Model* coneModel_ = nullptr;      // клювы, гребни, хвостовые перья
    Model* cylModel_ = nullptr;       // шеи, лапы, трубы
    Material* stoneMaterial_ = nullptr;
    Material* metalMaterial_ = nullptr;
    Material* targetMaterial_ = nullptr;
    Material* targetHitMaterial_ = nullptr;
    Material* floorMaterialLight_ = nullptr;
    Material* hdStone_ = nullptr;
    Material* hdFloor_ = nullptr;
    Material* hdPanel_ = nullptr;
    Material* hdMetal_ = nullptr;
    Material* hdCrate_ = nullptr;
    Material* hdFeather_ = nullptr;
    Material* hdHazard_ = nullptr;
    Material* hdBanyaLog_ = nullptr;
    Material* hdBanyaRooster_ = nullptr;
    Material* hdBanyaPlank_ = nullptr;
    Material* hdBanyaStone_ = nullptr;
    Material* hdBanyaCopper_ = nullptr;
    Material* hdBanyaBirch_ = nullptr;
    Material* hdCasinoFelt_ = nullptr;
    Material* hdCasinoGold_ = nullptr;
    Material* hdCasinoMarble_ = nullptr;
    Material* hdCasinoMahogany_ = nullptr;
    SharedPtr<Material> pbrBaseMat_;
    SharedPtr<Material> glowBaseMat_;
    SharedPtr<Material> critTracerMat_;
    Material* skyMaterial_ = nullptr;
    Material* fallbackMat_ = nullptr; // гарантия непустого материала, если ни один xml не найден
    Texture* skyTexture_ = nullptr;
    SharedPtr<TextureCube> skyCube_;
    SharedPtr<RenderPath> renderPath_;
    Light* sunLight_ = nullptr;
    Light* moonLight_ = nullptr;
    Light* spotLight_ = nullptr;
    Vector<Light*> floodLights_;
    Zone* sceneZone_ = nullptr;
    Vector<SharedPtr<Material>> weaponTintMats_;
    ParticleEffect* sparkEffect_ = nullptr;
    ParticleEffect* smokeEffect_ = nullptr;
    bool haveParticles_ = false; // .pfx или безопасный процедурный ParticleEffect доступны
    Font* font_ = nullptr;
    
    // Звуки (процедурно-синтезированные WAV в Data/Sounds)
    Sound* shootSounds_[WEAPON_COUNT] = {};
    Sound* reloadSound_ = nullptr;
    Sound* emptyClickSound_ = nullptr;
    Sound* hitSound_ = nullptr;
    Sound* destroySound_ = nullptr;
    Sound* explosionSound_ = nullptr;
    Sound* jumpSound_ = nullptr;
    Sound* landSound_ = nullptr;
    Sound* uiSelectSound_ = nullptr;
    Sound* uiHoverSound_ = nullptr;
    Sound* dashSound_ = nullptr;
    Sound* headshotSound_ = nullptr;
    Sound* armorPickupSound_ = nullptr;
    Sound* overdriveSound_ = nullptr;
    Sound* wingSlapSound_ = nullptr;
    Sound* barrelBoomSound_ = nullptr;
    Sound* comboSound_ = nullptr;
    Sound* jumpPadSound_ = nullptr;
    Sound* turretDeploySound_ = nullptr;
    Sound* turretShotSound_ = nullptr;
    Sound* perkBuySound_ = nullptr;
    Sound* achievementSound_ = nullptr;
    Sound* kamikazeBeepSound_ = nullptr;
    Sound* grappleSound_ = nullptr;
    Sound* orbitalSound_ = nullptr;
    Sound* banyaSteamSound_ = nullptr;
    Sound* banyaVenikSound_ = nullptr;
    Sound* banyaSplashSound_ = nullptr;
    Sound* banyaDoorSound_ = nullptr;
    Sound* casinoSpinSound_ = nullptr;
    Sound* casinoChipSound_ = nullptr;
    Sound* casinoSlotStopSound_ = nullptr;
    Sound* casinoJackpotSound_ = nullptr;
    SoundSource* soundSource_ = nullptr;   // 2D-микшер на камере
    SharedPtr<SoundSource> musicSource_;       // фоновая музыка
    SoundSource3D* explosionSource3D_ = nullptr; // взрывы в мировом пространстве

    // === Куриные звуки (см. tools/gen_sounds.py — синтезируются без внешних ассетов) ===
    Sound* cluckSounds_[2] = {};
    Sound* squawkSound_ = nullptr;
    Sound* eggSplatSound_ = nullptr;
    Sound* bossRoarSound_ = nullptr;
    Sound* waveStartSound_ = nullptr;
    Vector<SharedPtr<SoundSource3D>> sfx3DPool_;   // пул позиционных источников
    int sfx3DNext_ = 0;

    // === Полноценный многокадровый 4K ЗАГРУЗОЧНЫЙ ЭКРАН + экран высадки на миссию ===
    bool loadingScreenActive_ = false;
    bool loadingFadingOut_ = false;
    float loadingFadeAlpha_ = 1.0f;
    float loadProgress_ = 0.0f;
    float loadTargetProgress_ = 0.0f;
    float bootStageTimer_ = 0.0f;
    int loadStepIndex_ = 0;
    int loadingTipIdx_ = 0;
    float loadingTipTimer_ = 0.0f;
    SharedPtr<UIElement> loadingPanel_;
    SharedPtr<BorderImage> loadingBgImg_;
    SharedPtr<BorderImage> loadingCurtain_;
    SharedPtr<Text> loadingTitleText_;
    SharedPtr<Text> loadingSubText_;
    SharedPtr<Text> loadingStageText_;
    SharedPtr<Text> loadingPctText_;
    SharedPtr<Text> loadingTipText_;
    SharedPtr<Text> loadingSpecText_;
    SharedPtr<BorderImage> loadingBarTrack_;
    SharedPtr<BorderImage> loadingBarFill_;
    SharedPtr<BorderImage> loadingBarShimmer_;
    Vector<SharedPtr<BorderImage>> loadingEmblemParts_;
    Vector<SharedPtr<Text>> loadingCheckRows_;
    Vector<String> loadSteps_;

    // === Кинематографичное вступление: koch.studios -> fall.os -> CHICKENCUM 2.1 ===
    bool splashActive_ = false;
    SplashIntro::Timeline splashTimeline_;
    SharedPtr<UIElement> splashPanel_;
    SharedPtr<UIElement> splashGlyphGlowLayer_;
    SharedPtr<UIElement> splashGlyphLayer_;
    SharedPtr<BorderImage> splashBackground_;
    SharedPtr<BorderImage> splashGlow_;
    SharedPtr<BorderImage> splashCoreGlow_;
    SharedPtr<BorderImage> splashSheen_;
    SharedPtr<BorderImage> splashLineGlow_;
    SharedPtr<BorderImage> splashLine_;
    SharedPtr<Text> splashMeasure_;
    SharedPtr<Text> splashHint_;
    SharedPtr<Texture2D> splashGlowTexture_;
    Font* splashTitleFont_ = nullptr;       // ресурс принадлежит ResourceCache
    SharedPtr<Scene> splashScene_;
    SharedPtr<Node> kochMusicNode_;
    SoundSource* kochThemeSrc_ = nullptr;   // компонент временной сцены — владеется нодой
    SoundSource* splashSfxSrc_ = nullptr;
    String splashFullText_;
    Vector<SharedPtr<Text>> splashGlyphs_;
    Vector<SharedPtr<BorderImage>> splashGlyphHalos_;
    Vector<Vector2> splashGlyphBase_;
    Vector<float> splashGlyphWidths_;
    Vector<int> splashGlyphIndex_;
    Vector<SharedPtr<BorderImage>> splashMotes_;
    float splashTextLeft_ = 0.0f;
    float splashTextWidth_ = 0.0f;
    int splashTextY_ = 0;
    int splashTextHeight_ = 0;
    int splashFontSize_ = 0;
    int splashLineY_ = 0;

    // Быстрый загрузочный оверлей десантирования при входе в режим (АРЕНА / ТИР)
    bool deployActive_ = false;
    float deployTimer_ = 0.0f;
    float deployDuration_ = 1.05f;
    GameMode pendingDeployMode_ = MODE_ARENA;
    bool deployExecuted_ = false;
    SharedPtr<UIElement> deployPanel_;
    SharedPtr<BorderImage> deployBarFill_;
    SharedPtr<Text> deployTitleText_;
    SharedPtr<Text> deployTipText_;

public:
    MyApp(Context* context, bool disableStartupAudio = false)
        : Application(context), disableStartupAudio_(disableStartupAudio) {}

    // Ограничители временных FX. Взрывная волна или длинная очередь могут
    // породить сотни узлов за секунду; старые эффекты удаляем сразу, чтобы
    // сцена и SharedPtr-реестры не росли быстрее TTL.
    static constexpr unsigned MAX_PENDING_REMOVES = 512;
    static constexpr unsigned MAX_TRACERS = 256;
    static constexpr unsigned MAX_SHOCKWAVES = 96;
    static constexpr unsigned MAX_DEBRIS = 384;
    // Сколько обломков реально живёт одновременно: 384 частицы на встройке —
    // это заметная просадка в момент взрыва бочки. Потолок по классу железа.
    int DebrisBudget() const { return (gpuTier_ <= 1) ? 120 : (gpuTier_ == 2 ? 260 : (int)MAX_DEBRIS); }
    static constexpr unsigned MAX_ENEMY_PROJECTILES = 128;
    static constexpr unsigned MAX_PLASMA_BOLTS = 32;
    static constexpr unsigned MAX_THROWN_GRENADES = 8;
    static constexpr unsigned MAX_TURRETS = 8;
    static constexpr unsigned MAX_ORBITAL_STRIKES = 8;

    void QueuePendingRemove(Node* node, float ttl) {
        if (!node) return;
        if ((unsigned)pendingRemoves_.Size() >= MAX_PENDING_REMOVES) {
            if (pendingRemoves_[0].node_) pendingRemoves_[0].node_->Remove();
            pendingRemoves_.Erase(0);
        }
        PendingRemove pr;
        pr.node_ = node;
        pr.ttl_ = Max(0.02f, ttl);
        pendingRemoves_.Push(pr);
    }

    void AddTracer(Node* node, float ttl) {
        if (!node) return;
        if ((unsigned)tracers_.Size() >= MAX_TRACERS) {
            if (tracers_[0].node_) tracers_[0].node_->Remove();
            tracers_.Erase(0);
        }
        TracerData tr;
        tr.node_ = node;
        tr.ttl_ = Max(0.01f, ttl);
        tracers_.Push(tr);
    }

    void AddShockwave(const ShockwaveData& wave) {
        if (!wave.node_) return;
        if ((unsigned)shockwaves_.Size() >= MAX_SHOCKWAVES) {
            if (shockwaves_[0].node_) shockwaves_[0].node_->Remove();
            shockwaves_.Erase(0);
        }
        shockwaves_.Push(wave);
    }

    void AddDebris(const DebrisData& debris) {
        if (!debris.node_) return;
        if (debrisLite_.Size() >= DebrisBudget()) {
            if (debrisLite_[0].node_) debrisLite_[0].node_->Remove();
            debrisLite_.Erase(0);
        }
        debrisLite_.Push(debris);
    }

    // Удаляет все FX, которые относятся к предыдущему забегу. Это важно при
    // частом переключении «тир/арена»: TTL-очередь сама по себе ограничена,
    // но не должна держать старые SharedPtr до их естественного истечения.
    void ClearTransientEffects() {
        for (unsigned i = 0; i < (unsigned)pendingRemoves_.Size(); ++i)
            if (pendingRemoves_[i].node_) pendingRemoves_[i].node_->Remove();
        pendingRemoves_.Clear();

        for (unsigned i = 0; i < (unsigned)tracers_.Size(); ++i)
            if (tracers_[i].node_) tracers_[i].node_->Remove();
        tracers_.Clear();

        for (unsigned i = 0; i < (unsigned)shockwaves_.Size(); ++i)
            if (shockwaves_[i].node_) shockwaves_[i].node_->Remove();
        shockwaves_.Clear();

        for (unsigned i = 0; i < (unsigned)debrisLite_.Size(); ++i)
            if (debrisLite_[i].node_) debrisLite_[i].node_->Remove();
        debrisLite_.Clear();

        for (unsigned i = 0; i < (unsigned)decals_.Size(); ++i)
            if (decals_[i]) decals_[i]->Remove();
        decals_.Clear();

        for (unsigned i = 0; i < (unsigned)floatingDmgs_.Size(); ++i)
            if (floatingDmgs_[i].label_) floatingDmgs_[i].label_->Remove();
        floatingDmgs_.Clear();

        for (unsigned i = 0; i < (unsigned)corpses_.Size(); ++i)
            if (corpses_[i].node_) corpses_[i].node_->Remove();
        corpses_.Clear();
    }

    // После обновления сцены удаляем записи, чьи узлы были сняты другими
    // системами в этом же кадре. Так SharedPtr/WeakPtr-реестры не копят
    // «призраков», а компакция Lite-коллайдеров не попадает в середину рейкаста.
    void PruneTransientEffectsAfterSceneUpdate() {
        for (unsigned i = pendingRemoves_.Size(); i-- > 0; ) {
            Node* n = pendingRemoves_[i].node_.Get();
            if (!n || !n->GetScene()) pendingRemoves_.Erase(i);
        }
        for (unsigned i = tracers_.Size(); i-- > 0; ) {
            Node* n = tracers_[i].node_.Get();
            if (!n || !n->GetScene()) tracers_.Erase(i);
        }
        for (unsigned i = shockwaves_.Size(); i-- > 0; ) {
            Node* n = shockwaves_[i].node_.Get();
            if (!n || !n->GetScene()) shockwaves_.Erase(i);
        }
        for (unsigned i = debrisLite_.Size(); i-- > 0; ) {
            Node* n = debrisLite_[i].node_.Get();
            if (!n || !n->GetScene()) debrisLite_.Erase(i);
        }
    }

    // =========================================================================
    // Setup() — вызывается ДО создания окна OpenGL: выставляет 4K UHD / монитор,
    // MSAA, HighDPI, TripleBuffer, Anisotropy 16x и максимальное качество PBR!
    // =========================================================================
    // Apply before loading materials, not after allocating the full 4K set.
    // ФИКС «графика калла»: раньше здесь было gfxQualityIdx_>=3 → QUALITY_MAX,
    // >=2 → QUALITY_MEDIUM. Но все 17 PBR-материалов объявляют PBR-технику под
    // quality="2", а quality="1" — это старый DiffNormalSpec БЕЗ PBR. То есть на
    // дефолтном ВЫСОКОМ пресете PBR не включался вообще, и баня/казино рисовались
    // упрощённым освещением. Теперь отображение живёт в src/MaterialTier.h с тестами.
    auto MiniTextureQuality() const -> decltype(QUALITY_LOW) {
        return (decltype(QUALITY_LOW))MatTier::TextureQualityForPreset(gfxQualityIdx_);
    }


    void ApplyStartupRecovery() {
        // ── Автоматическое восстановление многомониторной раскладки ────────
        // Выполняется ВСЕГДА, до оконных параметров. Причины:
        //   * второй монитор отключили, а в settings.ini остался его индекс —
        //     окно создаётся «в пустоте»: игра идёт, но её не видно, и
        //     клавиатура в неё не попадает;
        //   * полный экран с разрешением больше монитора на мультимониторе
        //     растягивает кадр на оба экрана;
        //   * сохранено 4K, а монитор 1080p — окно шире экрана.
        {
            // Полный экран с ФИКСИРОВАННЫМ разрешением — самый частый источник
            // «растянутости»: выбрали 4K, монитор 1080p, драйвер растянул кадр
            // (а на мультимониторе — ещё и на оба экрана). Переводим полный
            // экран на нативное разрешение монитора: масштабировать нечего.
            // Выбранный монитор НЕ сбрасываем — его правильность проверяет
            // движок и сторож раскладки уже после старта.
            if (gfxDisplayMode_ == 2 && gfxResIdx_ != 0) {
                gfxResIdx_ = 0;
                settingsSanitized_ = true;
            }
            // Сохранённый размер монитора (если есть) — страховка на старте:
            // по нему ограничивается окно, пока Graphics ещё не поднят.
            if (savedMonitorW_ > 0 && savedMonitorH_ > 0) {
                if (gfxResIdx_ > 0) {
                    static const int kResW[5] = { 0, 3840, 2560, 1920, 1600 };
                    static const int kResH[5] = { 0, 2160, 1440, 1080,  900 };
                    const int i = Clamp(gfxResIdx_, 0, 4);
                    if (kResW[i] > savedMonitorW_ || kResH[i] > savedMonitorH_) {
                        gfxResIdx_ = 0;   // запрошенное больше монитора — на АВТО
                        settingsSanitized_ = true;
                    }
                }
            }
        }

        if (!GetArguments().Contains(String("--safe-mode"))) {
            if (settingsSanitized_) SaveSettingsFile();
            return;
        }
        // Explicit recovery from saved Ultra/4K settings, without deleting settings.ini.
        gfxQualityIdx_ = 0;
        gfxResIdx_ = 4; // 1600x900
        gfxDisplayMode_ = 0;
        gfxMonitorIdx_ = 0;
        gfxMsaaIdx_ = gfxShadowIdx_ = gfxGlowIdx_ = gfxAnisoIdx_ = 0;
        gfxHdr_ = gfxSsao_ = gfxFxaa_ = gfxSharpen_ = false;
        gfxFpsIdx_ = 0;
    }

    void Setup() override {
        LoadSettingsFile();
        ApplyStartupRecovery();

        if (!engineParameters_.Contains(EP_RESOURCE_PREFIX_PATHS)) {
            String prefixes = ".;..;bin;../bin";
            if (auto* fs = GetSubsystem<FileSystem>()) {
                String progDir = fs->GetProgramDir();
                while (progDir.Length() > 1 && (progDir.Back() == '/' || progDir.Back() == '\\'))
                    progDir.Resize(progDir.Length() - 1);
                if (!progDir.Empty()) {
                    prefixes = progDir + ";" + progDir + "/..;" + progDir + "/../share/chikengun;" +
                               progDir + "/../Resources;" + prefixes;
                }
            }
            if (const char* envPrefix = std::getenv("CHIKENGUN_RESOURCE_PREFIX_PATHS")) {
                if (envPrefix[0] != '\0')
                    prefixes = String(envPrefix) + ";" + prefixes;
            }
            engineParameters_[EP_RESOURCE_PREFIX_PATHS] = prefixes;
        }

        // Лог-файл рядом с настройками: без него «игра не запустилась» невозможно
        // разобрать — на двойном клике по иконке stderr никто не видит.
        // Путь вычисляем здесь (FileSystem ещё доступен), а движок пишет сам.
        if (!engineParameters_.Contains(EP_LOG_NAME)) {
            if (auto* fsLog = GetSubsystem<FileSystem>()) {
                String logDir = fsLog->GetAppPreferencesDir("CHIKENGUN", "CHIKENGUN2.1");
                if (!logDir.Empty()) {
                    if (!fsLog->DirExists(logDir)) fsLog->CreateDir(logDir);
                    engineParameters_[EP_LOG_NAME] = AddTrailingSlash(logDir) + "chikengun.log";
                }
            }
            if (!engineParameters_.Contains(EP_LOG_NAME))
                engineParameters_[EP_LOG_NAME] = "chikengun.log";
        }
        if (!engineParameters_.Contains(EP_LOG_LEVEL)) engineParameters_[EP_LOG_LEVEL] = LOG_INFO;

        // ── Диагностика до создания окна ────────────────────────────────────
        // На Windows/macOS не было аналога --diagnose-sdl: при проблеме с
        // драйвером игрок видел «окно не открылось» и ничего больше. Теперь
        // выбранный видеодрайвер и версия ОС попадают в лог на любой платформе.
        // CHIKENGUN_SDL_VIDEO=offscreen|dummy|x11|windows позволяет проверить
        // систему без монитора, не пересобирая клиент.
        {
            const char* videoDriver = std::getenv("CHIKENGUN_SDL_VIDEO");
            if (videoDriver && videoDriver[0] != '\0') {
#if defined(_WIN32)
                _putenv_s("SDL_VIDEODRIVER", videoDriver);
#else
                setenv("SDL_VIDEODRIVER", videoDriver, 1);
#endif
                Log::WriteRaw(String("[CHIKENGUN] видеодрайвер задан вручную: ") + videoDriver + "\n");
            }
            Log::WriteRaw(String("[CHIKENGUN] ОС: ") + "платформа " +
                          #if defined(_WIN32)
                          "Windows"
                          #elif defined(__APPLE__)
                          "macOS"
                          #else
                          "Linux"
                          #endif
                          + ", драйвер SDL: " + (videoDriver && videoDriver[0] ? videoDriver : "авто") + "\n");
        }

        // Иконка окна: без неё на панели задач висит стандартная иконка Urho3D.
        engineParameters_[EP_WINDOW_ICON] = "Textures/SplashGlow.png";
        // Версия видна и в заголовке окна, и в логе: по скриншоту понятно, чья сборка.
        engineParameters_[EP_WINDOW_TITLE] =
            String("CHIKENGUN ") + CHIKENGUN_VERSION + " — ПЕРО СУДЬБЫ (4K ULTRA)";
        // Отключаем EP_HIGH_DPI и resizable для borderless/fullscreen: на системах
        // с 2+ мониторами разного масштаба HighDPI+resizable рвёт геометрию окна и ломает мышь.
        engineParameters_[EP_HIGH_DPI] = false;
        engineParameters_[EP_WINDOW_RESIZABLE] = (gfxDisplayMode_ == 0);
        engineParameters_[EP_MONITOR] = Max(0, gfxMonitorIdx_);
        engineParameters_[EP_TRIPLE_BUFFER] = true;
        engineParameters_[EP_VSYNC] = gfxVsync_;
        // Preserve the engine's -nosound flag; a failed SDL audio preflight is
        // also nonfatal and disables sound rather than preventing the window.
        if (disableStartupAudio_) engineParameters_[EP_SOUND] = false;
        else if (!engineParameters_.Contains(EP_SOUND)) engineParameters_[EP_SOUND] = true;

        static const int kMsaaTable[4] = { 1, 2, 4, 8 };
        static const int kAnisoTable[3] = { 1, 4, 16 };
        engineParameters_[EP_MULTI_SAMPLE] = kMsaaTable[Clamp(gfxMsaaIdx_, 0, 3)];
        engineParameters_[EP_TEXTURE_ANISOTROPY] = kAnisoTable[Clamp(gfxAnisoIdx_, 0, 2)];
        engineParameters_[EP_TEXTURE_FILTER_MODE] = (gfxAnisoIdx_ >= 2) ? FILTER_ANISOTROPIC
                                                  : (gfxAnisoIdx_ == 1 ? FILTER_TRILINEAR : FILTER_BILINEAR);
        engineParameters_[EP_TEXTURE_QUALITY] = MiniTextureQuality();
        engineParameters_[EP_MATERIAL_QUALITY] = (gfxQualityIdx_ >= 2) ? QUALITY_HIGH
                                               : (gfxQualityIdx_ == 1 ? QUALITY_MEDIUM : QUALITY_LOW);

        static const int kResW[5] = { 0, 3840, 2560, 1920, 1600 };
        static const int kResH[5] = { 0, 2160, 1440, 1080,  900 };
        int rIdx = Clamp(gfxResIdx_, 0, 4);
        int w = kResW[rIdx];
        int h = kResH[rIdx];

        // ── Мультимонитор на старте ────────────────────────────────────────
        // Раньше размер окна брался ТОЛЬКО из таблицы пресетов. На сетапе
        // «ноутбук 1920x1080 + внешний 2560x1440» выбор 4K давал окно 3840
        // шириной, и SDL честно рисовал его поперёк обоих экранов —
        // «растянулось на два моника». Теперь размер всегда ограничен
        // физическим размером выбранного монитора, а позиция считается
        // от его угла, а не от (0,0) виртуального рабочего стола.
        MonitorLayout::Rect monitorRect{0, 0, 1920, 1080};
        int monitorCount = 1;
        {
            WindowMonitor::Display display;
            if (WindowMonitor::Query(display)) {
                monitorCount = display.count;
                monitorRect = display.desktop;
            }
        }
        const int monitorIndex = MonitorLayout::ClampMonitor(gfxMonitorIdx_, monitorCount);
        engineParameters_[EP_MONITOR] = monitorIndex;

        // Страховка для случая, когда видео ещё не поднято и Query() вернула
        // умолчание 1920x1080: берём размер монитора из прошлой сессии.
        if (savedMonitorW_ > 0 && savedMonitorH_ > 0 &&
            monitorRect.w == 1920 && monitorRect.h == 1080) {
            monitorRect.w = savedMonitorW_;
            monitorRect.h = savedMonitorH_;
        }

        const bool fullScreen = (gfxDisplayMode_ == 2);
        const MonitorLayout::Rect usable =
            MonitorLayout::FitToMonitor(monitorRect, 0, 0);
        int winW = w, winH = h;
        if (winW > 0 && winH > 0)
            MonitorLayout::ClampResolutionToMonitor(winW, winH, usable);
        else
            MonitorLayout::ResolveWindowSize(usable, 0, 0, winW, winH);

        if (fullScreen) {
            engineParameters_[EP_FULL_SCREEN] = true;
            engineParameters_[EP_BORDERLESS] = false;
            // В полноэкранном режиме размер должен совпасть с монитором ровно,
            // иначе драйвер растянет кадр на оба экрана (растяжение по моде).
            engineParameters_[EP_WINDOW_WIDTH] = winW;
            engineParameters_[EP_WINDOW_HEIGHT] = winH;
        } else {
            engineParameters_[EP_FULL_SCREEN] = false;
            engineParameters_[EP_BORDERLESS] = (gfxDisplayMode_ == 1);
            if (winW <= 0 || winH <= 0) { winW = 1600; winH = 900; }
            MonitorLayout::ClampResolutionToMonitor(winW, winH, usable);
            if (winW <= 0) winW = 1600;
            if (winH <= 0) winH = 900;
            engineParameters_[EP_WINDOW_WIDTH] = winW;
            engineParameters_[EP_WINDOW_HEIGHT] = winH;
            if (!engineParameters_.Contains(EP_WINDOW_POSITION_X)) {
                const MonitorLayout::Rect placed =
                    MonitorLayout::CenterOnMonitor(usable, winW, winH);
                engineParameters_[EP_WINDOW_POSITION_X] = placed.x;
                engineParameters_[EP_WINDOW_POSITION_Y] = placed.y;
            }
        }
    }

    void RefreshUIScale() {
        auto* gfx = GetSubsystem<Graphics>();
        if (!gfx) { uiScale_ = 1.0f; return; }
        float sx = (float)Max(640, gfx->GetWidth()) / 1920.0f;
        float sy = (float)Max(480, gfx->GetHeight()) / 1080.0f;
        uiScale_ = Clamp(Min(sx, sy), 0.72f, 2.50f);
    }

    void StyleCrispText(Text* t, bool stroke = false) {
        if (!t) return;
        t->SetTextEffect(stroke ? TE_STROKE : TE_SHADOW);
        t->SetEffectColor(Color(0.0f, 0.01f, 0.03f, 0.88f));
        if (stroke) t->SetEffectStrokeThickness(Max(1, S(1.4f)));
        else t->SetEffectShadowOffset(IntVector2(Max(1, S(2.0f)), Max(1, S(2.0f))));
    }

    void StyleFadingText(Text* t, bool stroke = false) {
        if (!t) return;
        // Urho3D Text ignores parent opacity by default, unlike BorderImage.
        t->SetUseDerivedOpacity(true);
        StyleCrispText(t, stroke);
    }

    void Start() override {
        // Инициализация случайных чисел
        casinoRng_.Seed(Casino::EntropySeed());
        g_gameRng.Seed(Casino::EntropySeed());

        LogStartupEnvironment();
        LoadLocalization();

        // Фикс "Failed to add resource path 'Data'/'CoreData'".
        // Application уже добавил абсолютный путь Data/ (от exeDir или cwd).
        // Если он не существует — удаляем и пересоздаём в правильной директории,
        // затем добавляем CoreData как отдельный префикс.
        {
            ResourceCache* cache = GetSubsystem<ResourceCache>();
            FileSystem* fs = GetSubsystem<FileSystem>();
            // Директория исполняемого файла (кроссплатформенно через Urho3D FileSystem:
            // Win32 GetModuleFileName / macOS _NSGetExecutablePath / Linux /proc/self/exe)
            String exeDir;
            if (fs) {
                exeDir = fs->GetProgramDir();
                while (exeDir.Length() > 1 && (exeDir.Back() == '/' || exeDir.Back() == '\\'))
                    exeDir.Resize(exeDir.Length() - 1);
            }
            auto dirOk = [fs](const String& p) -> bool {
                return fs && !p.Empty() && fs->DirExists(p);
            };

            // 1) Корректный абсолютный путь к Data/ (проверяем наличие Materials и Fonts,
            // чтобы частичный build/Data с одними Textures от CMake не затенял корневую Data/).
            auto dataDirOk = [&dirOk](const String& p) -> bool {
                return dirOk(p) && dirOk(p + "/Materials") && dirOk(p + "/Fonts");
            };
            String goodData;
            if (const char* envData = std::getenv("CHIKENGUN_DATA_DIR")) {
                if (dataDirOk(String(envData))) goodData = String(envData);
            }
            if (goodData.Empty() && !exeDir.Empty()) {
                if (dataDirOk(exeDir + "/Data"))                        goodData = exeDir + "/Data";
                else if (dataDirOk(exeDir + "/../Data"))                goodData = exeDir + "/../Data";
                else if (dataDirOk(exeDir + "/../share/chikengun/Data")) goodData = exeDir + "/../share/chikengun/Data";
                else if (dataDirOk(exeDir + "/../Resources/Data"))      goodData = exeDir + "/../Resources/Data";
            }
            if (goodData.Empty() && dataDirOk("./Data"))                  goodData = "./Data";
            else if (goodData.Empty() && dataDirOk("../Data"))            goodData = "../Data";

            // 2) Ставим правильный Data ПЕРВЫМ префиксом.
            //    Методы Get/SetResourcePrefixPaths в этой сборке private —
            //    но AddResourceDir(path, priority=0) вставляет путь перед
            //    стандартными PRIORITY_LAST-записями Application, т.е. выше битого Data/.
            if (!goodData.Empty()) {
                cache->RemoveResourceDir(goodData);
                cache->AddResourceDir(goodData, 0);
                URHO3D_LOGINFO("Папка ресурсов добавлена (priority 0): " + goodData);
            } else {
                URHO3D_LOGWARNING("Папка Data/ не найдена ни рядом с бинарником, ни в cwd!");
            }
            if (!exeDir.Empty() && dirOk(exeDir + "/Data/Textures") && exeDir + "/Data" != goodData) {
                cache->RemoveResourceDir(exeDir + "/Data");
                cache->AddResourceDir(exeDir + "/Data", 0);
            }

            // 3) CoreData: ищем через env, рядом с exe, в Nix/FHS share, macOS bundle и parent-каталогах
            Vector<String> coreCandidates;
            if (const char* envCore = std::getenv("CHIKENGUN_COREDATA_DIR")) {
                if (envCore[0] != '\0') coreCandidates.Push(String(envCore));
            }
            if (!exeDir.Empty()) {
                coreCandidates.Push(exeDir + "/CoreData");
                coreCandidates.Push(exeDir + "/../CoreData");
                coreCandidates.Push(exeDir + "/../share/chikengun/CoreData");
                coreCandidates.Push(exeDir + "/../Resources/CoreData");
            }
            if (!goodData.Empty())   coreCandidates.Push(goodData + "/CoreData");
            coreCandidates.Push("./CoreData");
            coreCandidates.Push("../CoreData");
            bool coreAdded = false;
            for (unsigned i = 0; i < (unsigned)coreCandidates.Size(); ++i) {
                if (dirOk(coreCandidates[i])) {
                    cache->AddResourceDir(coreCandidates[i]);
                    URHO3D_LOGINFO("CoreData найден и добавлен: " + coreCandidates[i]);
                    coreAdded = true;
                    break;
                }
            }
            if (!coreAdded)
                URHO3D_LOGWARNING("CoreData не найден! Убедитесь, что каталог CoreData/ находится в корне проекта или рядом с бинарником.");
        }

        // Пользовательские настройки графики/звука (settings.ini) + 4K движок
        LoadSettingsFile();
        ApplyStartupRecovery();
        ApplyDailyBonus();   // после последней загрузки, иначе бонус перезапишется
        // Класс железа определяем ДО первого кадра: на встройке сразу уходим на
        // низкий пресет и 1600x900, а не ждём двух секунд лагов от adaptive quality.
        // Если игрок уже сохранял настройки graphics в settings.ini — не трогаем.
        AutoDetectHardware();
        SetupEngineSettings();
        RefreshUIScale();

        // Подключаем обработчики событий СРАЗУ, чтобы многокадровый 4K загрузочный экран
        // рендерился на GPU в реальном времени при 60+ FPS, а не уничтожался до 1-го кадра!
        SubscribeToEvents();

        // Показываем полноценный 4K UHD загрузочный экран и запускаем поэтапную загрузку
        CreateLoadingScreen();
        loadingScreenActive_ = true;
        loadingFadingOut_ = false;
        loadingFadeAlpha_ = 1.0f;
        loadStepIndex_ = 0;
        loadProgress_ = 0.02f;
        loadTargetProgress_ = 0.12f;
        bootStageTimer_ = 0.0f;

        // Медленная интро-заставка koch.studios -> powered by fall.os -> CHICKENCUM 2.1
        CreateSplashIntro();
    }

private:
    // =========================================================================
    // Инициализация 4K HDR PBR конвейера
    // =========================================================================

    static Color NormByteColor(const Color& c) {
        if (c.r_ > 1.5f || c.g_ > 1.5f || c.b_ > 1.5f)
            return Color(Clamp(c.r_ / 255.0f, 0.0f, 1.0f),
                         Clamp(c.g_ / 255.0f, 0.0f, 1.0f),
                         Clamp(c.b_ / 255.0f, 0.0f, 1.0f), 1.0f);
        return Color(Clamp(c.r_, 0.0f, 1.0f), Clamp(c.g_, 0.0f, 1.0f), Clamp(c.b_, 0.0f, 1.0f), c.a_);
    }

    void SetupEngineSettings() {
        auto* graphics = GetSubsystem<Graphics>();
        auto* renderer = GetSubsystem<Renderer>();
        if (!graphics || !renderer) return;

        // ВАЖНО: отключаем аппаратный GL_FRAMEBUFFER_SRGB на бэкбафере!
        // Раньше SetSRGB(true) высветлял все тёмные плашки UI в «молоко» и давал белый экран в HDR.
        // Теперь тональная компрессия ACES Filmic и цветокоррекция выполняются шейдером Cinema4K.glsl!
        static const int kAniso[3] = { 1, 4, 16 };
        static const unsigned kShadowSizes[3] = { 1024, 2048, 4096 };
        graphics->SetSRGB(false);
        graphics->SetDefaultTextureAnisotropy((unsigned)kAniso[Clamp(gfxAnisoIdx_, 0, 2)]);
        graphics->SetDefaultTextureFilterMode((gfxAnisoIdx_ >= 2) ? FILTER_ANISOTROPIC
                                            : (gfxAnisoIdx_ == 1 ? FILTER_TRILINEAR : FILTER_BILINEAR));

        renderer->SetTextureQuality(MiniTextureQuality());
        renderer->SetMaterialQuality((gfxQualityIdx_ >= 2) ? QUALITY_HIGH
                                   : (gfxQualityIdx_ == 1 ? QUALITY_MEDIUM : QUALITY_LOW));
        renderer->SetSpecularLighting(gfxQualityIdx_ >= 1);
        renderer->SetDynamicInstancing(true);
        renderer->SetDrawShadows(gfxQualityIdx_ > 0);
        renderer->SetShadowMapSize(kShadowSizes[Clamp(gfxShadowIdx_, 0, 2)]);
        renderer->SetShadowQuality(gfxQualityIdx_ >= 2 ? SHADOWQUALITY_PCF_24BIT : SHADOWQUALITY_PCF_16BIT);
        renderer->SetShadowSoftness(gfxQualityIdx_ >= 3 ? 1.15f : 1.0f);
        renderer->SetHDRRendering(gfxHdr_ || gfxGlowIdx_ >= 1);
        if (engine_) engine_->SetMaxFps(CasinoAnimation::FpsLimit(gfxFpsIdx_));
    }

    void LoadCoreModelsAndFont() {
        auto* cache = GetSubsystem<ResourceCache>();
        boxModel_    = cache->GetResource<Model>("Models/Box.mdl");
        sphereModel_ = cache->GetResource<Model>("Models/Sphere.mdl");
        coneModel_   = cache->GetResource<Model>("Models/Cone.mdl");
        cylModel_    = cache->GetResource<Model>("Models/Cylinder.mdl");
        planeModel_  = cache->GetResource<Model>("Models/Plane.mdl");
        if (!font_) {
            font_ = cache->GetResource<Font>("Fonts/Anonymous Pro.ttf");
            if (!font_) font_ = cache->GetResource<Font>("Fonts/BlueHighway.ttf");
            if (!font_) font_ = cache->GetResource<Font>("Fonts/DejaVuSans.ttf");
            if (!font_) font_ = cache->GetResource<Font>("Fonts/Anonymous Pro.sdf");
        }
    }

    void LoadAudioAssets() {
        auto* cache = GetSubsystem<ResourceCache>();
        static const char* shotFiles[WEAPON_COUNT] = {
            "Sounds/Shot_Pistol.wav", "Sounds/Shot_SMG.wav", "Sounds/Shot_Rifle.wav",
            "Sounds/Shot_Shotgun.wav", "Sounds/Shot_Sniper.wav", "Sounds/Shot_Minigun.wav",
            "Sounds/Shot_Grenade.wav", "Sounds/Shot_Railgun.wav", "Sounds/Shot_Plasma.wav",
            "Sounds/Shot_Railgun.wav", "Sounds/Shot_Plasma.wav", "Sounds/Shot_Shotgun.wav"
        };
        for (int i2 = 0; i2 < WEAPON_COUNT; ++i2) {
            shootSounds_[i2] = cache->GetResource<Sound>(shotFiles[i2]);
            if (shootSounds_[i2]) shootSounds_[i2]->SetLooped(false);
        }

        reloadSound_      = cache->GetResource<Sound>("Sounds/Reload.wav");
        emptyClickSound_  = cache->GetResource<Sound>("Sounds/EmptyClick.wav");
        hitSound_         = cache->GetResource<Sound>("Sounds/HitMarker.wav");
        destroySound_     = cache->GetResource<Sound>("Sounds/TargetDestroy.wav");
        explosionSound_   = cache->GetResource<Sound>("Sounds/Explosion.wav");
        jumpSound_        = cache->GetResource<Sound>("Sounds/Jump.wav");
        landSound_        = cache->GetResource<Sound>("Sounds/Land.wav");
        uiSelectSound_    = cache->GetResource<Sound>("Sounds/UI_Select.wav");
        uiHoverSound_     = cache->GetResource<Sound>("Sounds/UI_Hover.wav");
        dashSound_        = cache->GetResource<Sound>("Sounds/Dash.wav");
        headshotSound_    = cache->GetResource<Sound>("Sounds/Headshot.wav");
        armorPickupSound_ = cache->GetResource<Sound>("Sounds/ArmorPickup.wav");
        overdriveSound_   = cache->GetResource<Sound>("Sounds/Overdrive.wav");
        wingSlapSound_    = cache->GetResource<Sound>("Sounds/WingSlap.wav");
        barrelBoomSound_  = cache->GetResource<Sound>("Sounds/BarrelBoom.wav");
        comboSound_       = cache->GetResource<Sound>("Sounds/Combo.wav");
        jumpPadSound_     = cache->GetResource<Sound>("Sounds/JumpPad.wav");
        turretDeploySound_= cache->GetResource<Sound>("Sounds/TurretDeploy.wav");
        turretShotSound_  = cache->GetResource<Sound>("Sounds/TurretShot.wav");
        perkBuySound_     = cache->GetResource<Sound>("Sounds/PerkBuy.wav");
        achievementSound_ = cache->GetResource<Sound>("Sounds/Achievement.wav");
        kamikazeBeepSound_= cache->GetResource<Sound>("Sounds/KamikazeBeep.wav");
        grappleSound_     = cache->GetResource<Sound>("Sounds/Grapple.wav");
        orbitalSound_     = cache->GetResource<Sound>("Sounds/OrbitalStrike.wav");
        banyaSteamSound_  = cache->GetResource<Sound>("Sounds/BanyaSteam.wav");
        banyaVenikSound_  = cache->GetResource<Sound>("Sounds/BanyaVenik.wav");
        banyaSplashSound_ = cache->GetResource<Sound>("Sounds/BanyaSplash.wav");
        banyaDoorSound_   = cache->GetResource<Sound>("Sounds/BanyaDoor.wav");
        casinoSpinSound_     = cache->GetResource<Sound>("Sounds/CasinoWheelSpin.wav");
        casinoChipSound_     = cache->GetResource<Sound>("Sounds/CasinoChipClick.wav");
        casinoSlotStopSound_ = cache->GetResource<Sound>("Sounds/CasinoSlotStop.wav");
        casinoJackpotSound_  = cache->GetResource<Sound>("Sounds/CasinoJackpot.wav");

        cluckSounds_[0] = cache->GetResource<Sound>("Sounds/Chicken_Cluck.wav");
        if (!cluckSounds_[0]) cluckSounds_[0] = cache->GetResource<Sound>("Sounds/ChickenCluck.wav");
        cluckSounds_[1] = cache->GetResource<Sound>("Sounds/Chicken_Cluck2.wav");
        if (!cluckSounds_[1]) cluckSounds_[1] = cluckSounds_[0];
        squawkSound_    = cache->GetResource<Sound>("Sounds/Chicken_Squawk.wav");
        if (!squawkSound_) squawkSound_ = cache->GetResource<Sound>("Sounds/ChickenDie.wav");
        eggSplatSound_  = cache->GetResource<Sound>("Sounds/Chicken_Egg.wav");
        bossRoarSound_  = cache->GetResource<Sound>("Sounds/Chicken_Boss.wav");
        if (!bossRoarSound_) bossRoarSound_ = cache->GetResource<Sound>("Sounds/RoosterBoss.wav");
        waveStartSound_ = cache->GetResource<Sound>("Sounds/Wave_Start.wav");
        if (!waveStartSound_) waveStartSound_ = cache->GetResource<Sound>("Sounds/WaveStart.wav");
    }

    void StartMusicPlayback() {
        auto* cache = GetSubsystem<ResourceCache>();
        if (!cache || !cameraNode_ || musicSource_ || kochThemeSrc_) return;
        Sound* music = cache->GetResource<Sound>("Music/Game_Theme_Loop.ogg");
        if (music) {
            music->SetLooped(true);
            musicSource_ = cameraNode_->CreateComponent<SoundSource>();
            if (musicSource_) {
                musicSource_->SetGain(musicVolume_);
                musicSource_->Play(music);
            }
        }
    }

    // Единственная точка «поставить пометку, что состояние изменилось».
    // Пишем не сразу: запись = XMLFile + инвентарь + temp + rename, и делать её
    // на каждую покупку/достижение/F8 означало рывок кадра.
    void MarkSettingsDirty() { settingsDirty_ = true; }

    // Периодический flush из HandleUpdate: не чаще раза в settingsFlushInterval_.
    void FlushSettingsIfNeeded(float timeStep, bool force = false) {
        if (!settingsDirty_) return;
        settingsFlushTimer_ += timeStep;
        if (!force && settingsFlushTimer_ < GameConstants::SETTINGS_FLUSH_INTERVAL) return;
        settingsFlushTimer_ = 0.0f;
        settingsDirty_ = false;
        SaveSettingsFile();
    }

    void Stop() override {
        // Прогресс сохраняется и при обычном закрытии окна (крестик WM),
        // а не только после GAME OVER/изменения меню. Пишем здесь напрямую:
        // Update() к этому моменту уже не вызывается, откладывать некуда.
        if (!settingsFlushedOnExit_) {
            settingsFlushedOnExit_ = true;
            settingsDirty_ = false;
            SaveSettingsFile();
        }
        if (musicSource_) musicSource_->Stop();
        Application::Stop();
    }

    bool LoadResources() {
        LoadCoreModelsAndFont();
        CreateMaterials();
        CreateParticleEffects();
        LoadAudioAssets();
        return true;
    }
    // Хранилище и O(1)-кэш дедупликации процедурно клонированных материалов (фикс утечки при долгой игре)
    Vector<SharedPtr<Material>> tintedMatStore_;
    HashMap<unsigned, SharedPtr<Material>> matCache_;
    SharedPtr<Material> baseMat_;

    void CycleMusicTrack() {
        auto* cache = GetSubsystem<ResourceCache>();
        if (!cache || !cameraNode_) return;
        musicTrackIdx_ = (musicTrackIdx_ + 1) % 3;
        if (!musicSource_) musicSource_ = cameraNode_->CreateComponent<SoundSource>();
        if (!musicSource_) return;
        if (musicTrackIdx_ == 2) {
            musicSource_->Stop();
            ShowMessage("Музыка: ВЫКЛЮЧЕНА [M]");
            return;
        }
        const char* tracks[2] = { "Music/Game_Theme_Loop.ogg", "Music/Ninja Gods.ogg" };
        const char* names[2]  = { "CYBER ARENA LOOP", "NINJA GODS OVERDRIVE" };
        Sound* mus = cache->GetResource<Sound>(tracks[musicTrackIdx_]);
        if (mus) {
            mus->SetLooped(true);
            musicSource_->SetGain(musicVolume_);
            musicSource_->Play(mus);
            ShowMessage(String("Музыка [M]: ") + names[musicTrackIdx_]);
        }
    }

    SharedPtr<Material> MakeTinted(Texture* diff, Texture* norm, const Color& c) {
        Color nc = NormByteColor(c);
        uint64_t h = 1469598103934665603ULL;
        const void* dp = diff; const void* np = norm;
        h = Lite::HashMixBytes(h, &dp, sizeof(dp));
        h = Lite::HashMixBytes(h, &np, sizeof(np));
        h = Lite::HashFloatQ(h, nc.r_); h = Lite::HashFloatQ(h, nc.g_);
        h = Lite::HashFloatQ(h, nc.b_); h = Lite::HashFloatQ(h, nc.a_);
        unsigned key = (unsigned)(h ^ (h >> 32)) ^ 0xA11CE001u;
        auto it = matCache_.Find(key);
        if (it != matCache_.End() && it->second_) return it->second_;

        auto* cache = GetSubsystem<ResourceCache>();
        if (!baseMat_) {
            static const char* kBaseMats[] = {
                "Materials/Game/GlowUnlit.xml", "Materials/Game/TintUnlit.xml",
                "Materials/VColUnlit.xml", "Materials/DefaultGrey.xml"
            };
            for (const char* cand : kBaseMats) {
                Material* t = cache->GetResource<Material>(String(cand));
                if (t && t->GetTechniques().Size()) { baseMat_ = t; break; }
            }
            if (!baseMat_) baseMat_ = new Material(context_);
        }
        SharedPtr<Material> m = baseMat_->Clone();
        if (diff) m->SetTexture(TU_DIFFUSE, diff);
        if (norm) m->SetTexture(TU_NORMAL, norm);
        m->SetShaderParameter("MatDiffColor", Variant(nc));
        tintedMatStore_.Push(m);
        matCache_[key] = m;
        return m;
    }

    // HDR Emissive Unlit — значения R/G/B > 1.0 дают настоящий физический ореол в BloomHDR!
    SharedPtr<Material> MakeHDRGlow(const Color& hdrLinearColor, float intensity = 1.0f) {
        Color scaled(hdrLinearColor.r_ * intensity, hdrLinearColor.g_ * intensity, hdrLinearColor.b_ * intensity, hdrLinearColor.a_);
        uint64_t h = 1469598103934665603ULL;
        h = Lite::HashFloatQ(h, scaled.r_); h = Lite::HashFloatQ(h, scaled.g_);
        h = Lite::HashFloatQ(h, scaled.b_); h = Lite::HashFloatQ(h, scaled.a_);
        unsigned key = (unsigned)(h ^ (h >> 32)) ^ 0xB22DF002u;
        auto it = matCache_.Find(key);
        if (it != matCache_.End() && it->second_) return it->second_;

        auto* cache = GetSubsystem<ResourceCache>();
        if (!glowBaseMat_) {
            Material* g = cache->GetResource<Material>("Materials/Game/GlowUnlit.xml");
            if (!g) g = cache->GetResource<Material>("Materials/Game/TintUnlit.xml");
            glowBaseMat_ = g ? SharedPtr<Material>(g) : MakeTinted(nullptr, nullptr, Color(255, 255, 255));
        }
        SharedPtr<Material> m = glowBaseMat_->Clone();
        m->SetShaderParameter("MatDiffColor", Variant(scaled));
        tintedMatStore_.Push(m);
        matCache_[key] = m;
        return m;
    }

    // Полноценный микрофасетный GGX PBR материал (металл, золото 24K, оружейная сталь, пластик, клювы)
    SharedPtr<Material> MakePBR(const Color& albedo, float roughness, float metallic,
                                const Color& emissive = Color::BLACK) {
        Color col = NormByteColor(albedo);
        uint64_t h = 1469598103934665603ULL;
        h = Lite::HashFloatQ(h, col.r_); h = Lite::HashFloatQ(h, col.g_); h = Lite::HashFloatQ(h, col.b_);
        h = Lite::HashFloatQ(h, roughness); h = Lite::HashFloatQ(h, metallic);
        h = Lite::HashFloatQ(h, emissive.r_); h = Lite::HashFloatQ(h, emissive.g_); h = Lite::HashFloatQ(h, emissive.b_);
        unsigned key = (unsigned)(h ^ (h >> 32)) ^ 0xC33EF003u;
        auto it = matCache_.Find(key);
        if (it != matCache_.End() && it->second_) return it->second_;

        auto* cache = GetSubsystem<ResourceCache>();
        if (!pbrBaseMat_) {
            Material* pm = cache->GetResource<Material>("Materials/Game/PBRSolid.xml");
            if (pm && pm->GetTechniques().Size()) pbrBaseMat_ = pm;
            else {
                pbrBaseMat_ = new Material(context_);
                Technique* tPbr = cache->GetResource<Technique>("Techniques/PBR/PBRNoTexture.xml");
                Technique* tLow = cache->GetResource<Technique>("Techniques/NoTexture.xml");
                if (tPbr) pbrBaseMat_->SetTechnique(0, tPbr, QUALITY_HIGH);
                if (tLow) pbrBaseMat_->SetTechnique(tPbr ? 1 : 0, tLow, QUALITY_LOW);
            }
        }
        SharedPtr<Material> m = pbrBaseMat_->Clone();
        float specPow = Lerp(16.0f, 160.0f, 1.0f - Clamp(roughness, 0.05f, 1.0f));
        float specStr = Lerp(0.35f, 0.95f, Clamp(metallic, 0.0f, 1.0f));
        m->SetShaderParameter("MatDiffColor", Variant(col));
        m->SetShaderParameter("MatSpecColor", Variant(Color(specStr, specStr, specStr, specPow)));
        m->SetShaderParameter("MatEmissiveColor", Variant(emissive));
        m->SetShaderParameter("Roughness", Variant(Clamp(roughness, 0.06f, 0.98f)));
        m->SetShaderParameter("Metallic", Variant(Clamp(metallic, 0.0f, 1.0f)));
        tintedMatStore_.Push(m);
        matCache_[key] = m;
        return m;
    }

    // Перьевой 4K PBR материал с рельефной картой бородок пера (FeatherPBRNormal) + тинтом породы
    SharedPtr<Material> MakeFeatheredPBR(const Color& tint, float extraRough = 0.0f) {
        if (hdFeather_) {
            SharedPtr<Material> m = hdFeather_->Clone();
            Color col = NormByteColor(tint);
            m->SetShaderParameter("MatDiffColor", Variant(col));
            m->SetShaderParameter("Roughness", Variant(extraRough));
            m->SetShaderParameter("Metallic", Variant(0.0f));
            m->SetShaderParameter("UOffset", Variant(Vector4(2.0f, 0, 0, 0)));
            m->SetShaderParameter("VOffset", Variant(Vector4(0, 2.0f, 0, 0)));
            tintedMatStore_.Push(m);
            return m;
        }
        return MakePBR(tint, Clamp(0.58f + extraRough, 0.15f, 0.95f), 0.02f);
    }

    // Загрузка или процедурный синтез бесшовного 6-гранного 360° Skybox + IBL Cubemap прямо в ОЗУ
    void EnsureSkyCubemap() {
        if (skyCube_) return;
        auto* cache = GetSubsystem<ResourceCache>();
        TextureCube* loaded = cache->GetResource<TextureCube>("Textures/Skybox4K.xml");
        if (loaded && loaded->GetWidth() > 0) {
            skyCube_ = SharedPtr<TextureCube>(loaded);
            skyCube_->SetFilterMode(FILTER_TRILINEAR);
            return;
        }

        // Автономный fallback в RAM: строим бесшовный 6-гранный 360° TextureCube с закатом и мегаполисом
        SharedPtr<TextureCube> cube(new TextureCube(context_));
        cube->SetName("Textures/ProceduralSkybox4K");
        cube->SetNumLevels(0); // автогенерация полной цепочки mip-уровней для IBL.glsl!
        cube->SetFilterMode(FILTER_TRILINEAR);
        const int CS = 256;
        const Vector3 sunDir = Vector3(0.58f, 0.50f, 0.52f).Normalized();
        for (int f = 0; f < MAX_CUBEMAP_FACES; ++f) {
            SharedPtr<Image> img(new Image(context_));
            img->SetSize(CS, CS, 4);
            for (int y = 0; y < CS; ++y) {
                float t = 2.0f * (y + 0.5f) / float(CS) - 1.0f;
                for (int x = 0; x < CS; ++x) {
                    float s = 2.0f * (x + 0.5f) / float(CS) - 1.0f;
                    Vector3 d;
                    switch (f) {
                        case FACE_POSITIVE_X: d = Vector3( 1.0f, -t, -s); break;
                        case FACE_NEGATIVE_X: d = Vector3(-1.0f, -t,  s); break;
                        case FACE_POSITIVE_Y: d = Vector3( s,  1.0f,  t); break;
                        case FACE_NEGATIVE_Y: d = Vector3( s, -1.0f, -t); break;
                        case FACE_POSITIVE_Z: d = Vector3( s, -t,  1.0f); break;
                        default:              d = Vector3(-s, -t, -1.0f); break;
                    }
                    d.Normalize();
                    float sunDot = Max(0.0f, d.DotProduct(sunDir));
                    float up = Clamp(d.y_, 0.0f, 1.0f);
                    float hor = expf(-fabsf(d.y_) * 5.0f);
                    float r = Lerp(0.28f, 0.035f, powf(up, 0.55f)) + powf(sunDot, 5.0f) * 0.65f + powf(sunDot, 80.0f);
                    float g = Lerp(0.20f, 0.055f, powf(up, 0.62f)) + powf(sunDot, 5.0f) * 0.35f + powf(sunDot, 80.0f) * 0.8f;
                    float b = Lerp(0.38f, 0.145f, powf(up, 0.48f)) + hor * 0.08f + powf(sunDot, 80.0f) * 0.5f;
                    if (d.y_ < 0.02f) { float k = Clamp(-d.y_ * 4.0f, 0.0f, 1.0f); r = Lerp(r, 0.03f, k); g = Lerp(g, 0.04f, k); b = Lerp(b, 0.07f, k); }
                    img->SetPixel(x, y, Color(Clamp(r, 0.0f, 1.0f), Clamp(g, 0.0f, 1.0f), Clamp(b, 0.0f, 1.0f), 1.0f));
                }
            }
            cube->SetData(static_cast<CubeMapFace>(f), img);
        }
        cache->AddManualResource(cube);
        skyCube_ = cube;
    }



    // ── Контактные тени (запечённые, бесплатные в кадре) ───────────────────
    // ЗАЧЕМ. На арене объекты «висят» над полом: у ворот, опор и балкона нет
    // тёмного стыка с землёй, потому что солнечная тень ложится далеко и
    // размыто, а SSAO на низких пресетах выключен. Глаз читает это как
    // наклеенные картинки.
    //
    // ЧТО ДЕЛАЕМ. Считаем мягкое пятно затемнения на CPU (HdKit), кладём его
    // ПЛОСКОСТЬЮ на пол чуть выше уровня пола и рисуем одним unlit-мешем с
    // альфой. Это не блюр и не пост-проход: геометрия, один draw call на всю
    // арену, ноль проходов по экрану. В отличие от AO-карты через UV, пятно
    // лежит там, где нужно, а не тайлится вместе с плиткой пола.
    // Мягкое пятно контактной тени: кольца с затухающей вершинной альфой.
    // Общий хелпер для арены, казино и парной — один и тот же вид тени во
    // всех сценах, иначе зал и арена «светятся по-разному».
    static void AddShadowBlob(Hd::Mesh& spot, float cx, float cz, float radius, float y) {
        const int segs = 22;
        const int rings = 5;
        auto alphaAt = [](int ring) {
            const float t = (float)ring / 5.0f;
            return 0.62f * (1.0f - t) * (1.0f - t);   // ядро плотнее, край прозрачный
        };
        for (int ring = 0; ring < rings; ++ring) {
            const float r0 = radius * (float)ring / (float)rings;
            const float r1 = radius * (float)(ring + 1) / (float)rings;
            const float a0 = alphaAt(ring);
            const float a1 = alphaAt(ring + 1);
            for (int i = 0; i < segs; ++i) {
                const float t0 = (float)i / (float)segs * 2.0f * Hd::kPi;
                const float t1 = (float)(i + 1) / (float)segs * 2.0f * Hd::kPi;
                const float p0x = cx + std::cos(t0) * r0, p0z = cz + std::sin(t0) * r0;
                const float p1x = cx + std::cos(t0) * r1, p1z = cz + std::sin(t0) * r1;
                const float p2x = cx + std::cos(t1) * r1, p2z = cz + std::sin(t1) * r1;
                const float p3x = cx + std::cos(t1) * r0, p3z = cz + std::sin(t1) * r0;
                Hd::AddTriC(spot, p0x, y, p0z, p1x, y, p1z, p2x, y, p2z,
                            1, 1, 1, a0, 1, 1, 1, a1, 1, 1, 1, a1, 0.0f, 1.0f, 0.0f);
                Hd::AddTriC(spot, p0x, y, p0z, p2x, y, p2z, p3x, y, p3z,
                            1, 1, 1, a0, 1, 1, 1, a1, 1, 1, 1, a0, 0.0f, 1.0f, 0.0f);
            }
        }
    }

    // Выгрузка пятен в сцену одним unlit-мешем с альфой.
    void EmitShadowBlobs(Scene* sc, Hd::Mesh& spot, const char* name) {
        if (!sc || spot.Empty()) return;
        auto* cache = GetSubsystem<ResourceCache>();
        if (!cache) return;
        if (!contactShadowMat_) {
            // VCol-вариант: альфа задаётся вершинным цветом, поэтому пятно
            // затухает плавно внутри одного меша (без наложений и без блюра).
            Technique* t = cache->GetResource<Technique>("Techniques/DiffVColUnlitAlpha.xml");
            if (!t) t = cache->GetResource<Technique>("Techniques/DiffUnlitAlpha.xml");
            if (!t) return;
            SharedPtr<Material> m(new Material(context_));
            m->SetTechnique(0, t);
            // Тень чуть холодная, а не чисто чёрная: чёрное пятно на обсидиане
            // читается как дырка в полу.
            m->SetShaderParameter("MatDiffColor", Variant(Color(0.02f, 0.03f, 0.05f, 1.0f)));
            tintedMatStore_.Push(m);
            contactShadowMat_ = m;
        }
        Node* n = sc->CreateChild(name);
        CustomGeometry* cg = n->CreateComponent<CustomGeometry>();
        cg->BeginGeometry(0, TRIANGLE_LIST);
        for (const Hd::Vertex& v : spot.verts) {
            cg->DefineVertex(Vector3(v.x, v.y, v.z));
            cg->DefineNormal(Vector3(v.nx, v.ny, v.nz));
            cg->DefineTexCoord(Vector2(v.u, v.v));
            cg->DefineTangent(Vector4(v.tx, v.ty, v.tz, v.tw));
            cg->DefineColor(Color(v.cr, v.cg, v.cb, v.ca));
        }
        cg->Commit();
        cg->SetMaterial(contactShadowMat_.Get());
        cg->SetCastShadows(false);
        if (sc == scene_) decoNodes_.Push(SharedPtr<Node>(n));
    }

    void BuildContactShadows() {
        if (!scene_) return;
        Hd::Mesh spot;
        const float y = GameConstants::FLOOR_Y + 0.012f;   // чуть выше пола
        const float half = GameConstants::ARENA_SIZE * GameConstants::TILE_SIZE * 0.5f;
        // Ворота (две, z = ±40): пятна под стойками.
        for (int sgn = -1; sgn <= 1; sgn += 2) {
            const float gz = (float)sgn * 40.0f;
            AddShadowBlob(spot, -5.2f, gz, 1.25f, y);
            AddShadowBlob(spot,  5.2f, gz, 1.25f, y);
        }
        // Опоры мишеней по углам.
        const float tOff = half * 0.6f;
        AddShadowBlob(spot,  tOff,  tOff, 1.45f, y);
        AddShadowBlob(spot, -tOff,  tOff, 1.45f, y);
        AddShadowBlob(spot,  tOff, -tOff, 1.45f, y);
        AddShadowBlob(spot, -tOff, -tOff, 1.45f, y);
        // Постамент центральной мишени.
        AddShadowBlob(spot, 0.0f, -15.0f, 1.05f, y);
        EmitShadowBlobs(scene_, spot, "ContactShadows");
    }

    void CreateMaterials() {
        auto* cache = GetSubsystem<ResourceCache>();
        if (!fallbackMat_) {
            SharedPtr<Material> fb = MakePBR(Color(150, 155, 165), 0.5f, 0.1f);
            fallbackMat_ = fb.Get();
        }

        // --- 4K PBR материалы поверхности арены (проверка PNG перед активацией) ---
        auto loadPbrMaterial = [cache](const char* materialName, const char* diffuse,
                                       const char* normal, const char* roughMetal) -> Material* {
            if (!cache->GetResource<Texture2D>(String(diffuse)) ||
                !cache->GetResource<Texture2D>(String(normal)) ||
                !cache->GetResource<Texture2D>(String(roughMetal))) {
                URHO3D_LOGWARNING("Отсутствует или повреждена текстура PBR для " + String(materialName) + " — используем fallback-материал");
                return nullptr;
            }
            return cache->GetResource<Material>(String(materialName));
        };
        hdStone_   = loadPbrMaterial("Materials/Game/StoneHD.xml",      "Textures/StoneHDDiffuse.png",      "Textures/StoneHDNormal.png",      "Textures/StoneHDRoughMetal.png");
        hdFloor_   = loadPbrMaterial("Materials/Game/FloorTile.xml",    "Textures/FloorTileDiffuse.png",    "Textures/FloorTileNormal.png",    "Textures/FloorTileRoughMetal.png");
        hdPanel_   = loadPbrMaterial("Materials/Game/MetalPanel.xml",   "Textures/MetalPanelDiffuse.png",   "Textures/MetalPanelNormal.png",   "Textures/MetalPanelRoughMetal.png");
        hdMetal_   = loadPbrMaterial("Materials/Game/BrushedMetal.xml", "Textures/BrushedMetalDiffuse.png", "Textures/BrushedMetalNormal.png", "Textures/BrushedMetalRoughMetal.png");
        hdCrate_   = loadPbrMaterial("Materials/Game/CrateWood.xml",    "Textures/CrateWoodDiffuse.png",    "Textures/CrateWoodNormal.png",    "Textures/CrateWoodRoughMetal.png");
        hdFeather_ = loadPbrMaterial("Materials/Game/FeatherPBR.xml",   "Textures/FeatherPBRDiffuse.png",   "Textures/FeatherPBRNormal.png",   "Textures/FeatherPBRRoughMetal.png");
        hdHazard_  = loadPbrMaterial("Materials/Game/HazardMetal.xml",  "Textures/HazardMetalDiffuse.png",  "Textures/HazardMetalNormal.png",  "Textures/HazardMetalRoughMetal.png");
        hdBanyaLog_     = loadPbrMaterial("Materials/Game/BanyaLog.xml",     "Textures/BanyaLogDiffuse.png",     "Textures/BanyaLogNormal.png",     "Textures/BanyaLogRoughMetal.png");
        hdBanyaRooster_ = loadPbrMaterial("Materials/Game/BanyaRooster.xml", "Textures/BanyaRoosterDiffuse.png", "Textures/BanyaRoosterNormal.png", "Textures/BanyaRoosterRoughMetal.png");
        hdBanyaPlank_   = loadPbrMaterial("Materials/Game/BanyaPlank.xml",   "Textures/BanyaPlankDiffuse.png",   "Textures/BanyaPlankNormal.png",   "Textures/BanyaPlankRoughMetal.png");
        hdBanyaStone_   = loadPbrMaterial("Materials/Game/BanyaStone.xml",   "Textures/BanyaStoneDiffuse.png",   "Textures/BanyaStoneNormal.png",   "Textures/BanyaStoneRoughMetal.png");
        hdBanyaCopper_  = loadPbrMaterial("Materials/Game/BanyaCopper.xml",  "Textures/BanyaCopperDiffuse.png",  "Textures/BanyaCopperNormal.png",  "Textures/BanyaCopperRoughMetal.png");
        hdBanyaBirch_   = loadPbrMaterial("Materials/Game/BanyaBirch.xml",   "Textures/BanyaBirchDiffuse.png",   "Textures/BanyaBirchNormal.png",   "Textures/BanyaBirchRoughMetal.png");
        hdCasinoFelt_     = loadPbrMaterial("Materials/Game/CasinoFelt.xml",     "Textures/CasinoFeltDiffuse.png",     "Textures/CasinoFeltNormal.png",     "Textures/CasinoFeltRoughMetal.png");
        hdCasinoGold_     = loadPbrMaterial("Materials/Game/CasinoGold.xml",     "Textures/CasinoGoldDiffuse.png",     "Textures/CasinoGoldNormal.png",     "Textures/CasinoGoldRoughMetal.png");
        hdCasinoMarble_   = loadPbrMaterial("Materials/Game/CasinoMarble.xml",   "Textures/CasinoMarbleDiffuse.png",   "Textures/CasinoMarbleNormal.png",   "Textures/CasinoMarbleRoughMetal.png");
        hdCasinoMahogany_ = loadPbrMaterial("Materials/Game/CasinoMahogany.xml", "Textures/CasinoMahoganyDiffuse.png", "Textures/CasinoMahoganyNormal.png", "Textures/CasinoMahoganyRoughMetal.png");
        skyTexture_ = cache->GetResource<Texture2D>("Textures/SkyDay.png");
        EnsureSkyCubemap();

        {
            const char* hdTexNames[] = {
                "Textures/StoneHDDiffuse.png",      "Textures/StoneHDNormal.png",      "Textures/StoneHDRoughMetal.png",
                "Textures/FloorTileDiffuse.png",    "Textures/FloorTileNormal.png",    "Textures/FloorTileRoughMetal.png",
                "Textures/MetalPanelDiffuse.png",   "Textures/MetalPanelNormal.png",   "Textures/MetalPanelRoughMetal.png",
                "Textures/BrushedMetalDiffuse.png", "Textures/BrushedMetalNormal.png", "Textures/BrushedMetalRoughMetal.png",
                "Textures/CrateWoodDiffuse.png",    "Textures/CrateWoodNormal.png",    "Textures/CrateWoodRoughMetal.png",
                "Textures/FeatherPBRDiffuse.png",   "Textures/FeatherPBRNormal.png",   "Textures/FeatherPBRRoughMetal.png",
                "Textures/HazardMetalDiffuse.png",  "Textures/HazardMetalNormal.png",  "Textures/HazardMetalRoughMetal.png",
                "Textures/BanyaLogDiffuse.png",     "Textures/BanyaLogNormal.png",     "Textures/BanyaLogRoughMetal.png",
                "Textures/BanyaRoosterDiffuse.png", "Textures/BanyaRoosterNormal.png", "Textures/BanyaRoosterRoughMetal.png",
                "Textures/BanyaPlankDiffuse.png",   "Textures/BanyaPlankNormal.png",   "Textures/BanyaPlankRoughMetal.png",
                "Textures/BanyaStoneDiffuse.png",   "Textures/BanyaStoneNormal.png",   "Textures/BanyaStoneRoughMetal.png",
                "Textures/BanyaCopperDiffuse.png",  "Textures/BanyaCopperNormal.png",  "Textures/BanyaCopperRoughMetal.png",
                "Textures/BanyaBirchDiffuse.png",   "Textures/BanyaBirchNormal.png",   "Textures/BanyaBirchRoughMetal.png",
                "Textures/CasinoFeltDiffuse.png",   "Textures/CasinoFeltNormal.png",   "Textures/CasinoFeltRoughMetal.png",
                "Textures/CasinoGoldDiffuse.png",   "Textures/CasinoGoldNormal.png",   "Textures/CasinoGoldRoughMetal.png",
                "Textures/CasinoMarbleDiffuse.png", "Textures/CasinoMarbleNormal.png", "Textures/CasinoMarbleRoughMetal.png",
                "Textures/CasinoMahoganyDiffuse.png","Textures/CasinoMahoganyNormal.png","Textures/CasinoMahoganyRoughMetal.png",
                "Textures/SkyDay.png"
            };
            anisoTextures_.Clear();
            for (const char* tn : hdTexNames) {
                Texture2D* t = cache->GetResource<Texture2D>(String(tn));
                if (t && !anisoTextures_.Contains(t)) anisoTextures_.Push(t);
            }
            ApplyTextureFiltering();
        }

        stoneMaterial_ = hdStone_ ? hdStone_ : cache->GetResource<Material>("Materials/Stone.xml");
        if (!stoneMaterial_) stoneMaterial_ = fallbackMat_;
        metalMaterial_ = hdMetal_ ? hdMetal_ : stoneMaterial_;

        {
            auto tileMat = [](Material* m, float tiles) {
                if (!m) return;
                m->SetShaderParameter("UOffset", Variant(Vector4(tiles, 0, 0, 0)));
                m->SetShaderParameter("VOffset", Variant(Vector4(0, tiles, 0, 0)));
            };
            tileMat(hdStone_, 1.5f);    // 4K архитектурный бетон/базальт 2x2 без мыльного перетайлинга
            tileMat(hdFloor_, 0.90f);   // у пола UV 48x48 в CustomGeometry -> 2x2 сланцевые плиты ~3 м!
            tileMat(hdPanel_, 1.5f);    // 4K титановые бронепанели с читаемыми жалюзи и лючками
            tileMat(hdMetal_, 2.0f);    // 4K шлифованная оружейная сталь
            tileMat(hdCrate_, 1.0f);    // 4K дубовые ящики со стальной оковкой
            tileMat(hdHazard_, 1.0f);   // 4K взрывоопасные бочки
            tileMat(hdBanyaLog_, 1.5f);     // 4K липовый сруб баньки
            tileMat(hdBanyaRooster_, 1.5f); // 4K оперение Кочета Смотрящего
            tileMat(hdBanyaPlank_, 2.0f);   // 4K распаренная липовая вагонка и полок
            tileMat(hdBanyaStone_, 1.5f);   // 4K габбро-диабаз каменки
            tileMat(hdBanyaCopper_, 1.0f);  // 4K чеканная полированная медь
            tileMat(hdBanyaBirch_, 1.5f);   // 4K листва берёзового веника
            tileMat(hdCasinoFelt_, 2.0f);     // 4K изумрудное сукно VIP-стола
            tileMat(hdCasinoGold_, 1.0f);     // 4K полированное 24К золото
            tileMat(hdCasinoMarble_, 4.0f);   // 4K полированный чёрно-золотой мрамор пола
            tileMat(hdCasinoMahogany_, 1.5f); // 4K лакированное красное дерево
        }

        // Мишени тира: насыщенный PBR с лёгким HDR-само-свечением, чтобы читались на любой дистанции
        {
            SharedPtr<Material> tMat = MakePBR(Color(235, 45, 55), 0.25f, 0.35f, Color(0.35f, 0.04f, 0.05f));
            SharedPtr<Material> tHit = MakeHDRGlow(Color(2.2f, 1.85f, 0.55f, 1.0f));
            targetMaterial_ = tMat.Get();
            targetHitMaterial_ = tHit.Get();
        }

        // --- Перьевые и анатомические 4K PBR-материалы кур (теперь с рельефом перьев, тенями и бликами!) ---
        chickWhite_    = MakeFeatheredPBR(Color(248, 246, 238),  0.00f);  // белая клуша-штурмовик
        chickBrown_    = MakeFeatheredPBR(Color(220, 110,  38), -0.06f);  // огненный петух-чарджер
        chickBlack_    = MakeFeatheredPBR(Color( 46,  48,  64), -0.10f);  // спецназ-стрелок (вороной блеск)
        chickBoss_     = MakeFeatheredPBR(Color(238, 242, 255), -0.14f);  // кибер-индюк босс (перламутр)
        chickKamikaze_ = MakeFeatheredPBR(Color(255,  72,  24), -0.08f);  // камикадзе-цыплёнок с C4
        chickDrone_    = MakeFeatheredPBR(Color( 75, 215, 255), -0.12f);  // реактивная куро-валькирия (дрон)
        combMat_    = MakePBR(Color(228,  28,  42), 0.32f, 0.04f, Color(0.18f, 0.01f, 0.02f));
        beakMat_    = MakePBR(Color(255, 182,  35), 0.20f, 0.08f);     // глянцевый роговой клюв
        legMat_     = MakePBR(Color(238, 168,  48), 0.42f, 0.04f);
        eggMat_     = MakePBR(Color(255, 248, 230), 0.26f, 0.02f, Color(0.18f, 0.16f, 0.10f));
        featherMat_ = MakeFeatheredPBR(Color(252, 250, 245),  0.04f);

        floorMaterialLight_ = hdFloor_ ? hdFloor_ : stoneMaterial_;
        RefreshWeaponMaterials();
    }

    void RefreshWeaponMaterials() {
        weaponTintMats_.Clear();
        weaponAccentMat_ = nullptr;
        if (hdMetal_) {
            SharedPtr<Material> dm = hdMetal_->Clone();
            dm->SetShaderParameter("MatDiffColor", Variant(Color(0.24f, 0.27f, 0.33f, 1.0f)));
            dm->SetShaderParameter("Roughness", Variant(0.08f));
            dm->SetShaderParameter("Metallic", Variant(-0.08f));
            dm->SetShaderParameter("UOffset", Variant(Vector4(2.0f, 0, 0, 0)));
            dm->SetShaderParameter("VOffset", Variant(Vector4(0, 2.0f, 0, 0)));
            weaponDarkMat_ = dm;
        } else {
            weaponDarkMat_ = MakePBR(Color(30, 33, 40), 0.34f, 0.78f); // вороненая оружейная сталь
        }
        const SkinDef& skin = SKIN_DEFS[Clamp(currentSkin_, 0, SKIN_COUNT - 1)];
        Color skinCol = NormByteColor(skin.color);
        Color accCol  = NormByteColor(skin.accent);
        weaponAccentMat_ = skin.emissive
            ? MakeHDRGlow(Color(accCol.r_ * 2.4f, accCol.g_ * 2.4f, accCol.b_ * 2.4f, 1.0f))
            : MakePBR(accCol, 0.18f, 0.94f);

        for (int w = 0; w < WEAPON_COUNT; ++w) {
            Color base = NormByteColor(WEAPON_DEFS[w].tint);
            Color c(Lerp(base.r_, skinCol.r_, 0.72f),
                    Lerp(base.g_, skinCol.g_, 0.72f),
                    Lerp(base.b_, skinCol.b_, 0.72f), 1.0f);
            Color emi = skin.emissive ? Color(c.r_ * 0.22f, c.g_ * 0.22f, c.b_ * 0.22f) : Color::BLACK;
            SharedPtr<Material> m;
            if (hdMetal_) {
                // Клонируем PBR-материал шлифованной стали: реальный Diff + Normal + RoughMetal в руках!
                m = hdMetal_->Clone();
                m->SetShaderParameter("MatDiffColor", Variant(Color(
                    Clamp(c.r_ * 1.25f, 0.05f, 1.0f),
                    Clamp(c.g_ * 1.25f, 0.05f, 1.0f),
                    Clamp(c.b_ * 1.25f, 0.05f, 1.0f), 1.0f)));
                m->SetShaderParameter("MatEmissiveColor", Variant(emi));
                m->SetShaderParameter("Roughness", Variant(Clamp(skin.roughness - 0.26f, -0.22f, 0.65f)));
                m->SetShaderParameter("Metallic", Variant(Clamp(skin.metallic - 0.90f, -0.88f, 0.08f)));
                m->SetShaderParameter("UOffset", Variant(Vector4(2.0f, 0, 0, 0)));
                m->SetShaderParameter("VOffset", Variant(Vector4(0, 2.0f, 0, 0)));
            } else {
                m = MakePBR(c, skin.roughness, skin.metallic, emi);
            }
            weaponTintMats_.Push(m);
        }
    }

    static Color ClampColor(Color c) {
        return NormByteColor(c);
    }
    
    void CreateParticleEffects() {
        auto* cache = GetSubsystem<ResourceCache>();

        static const char* kSparkCandidates[] = {
            "Particle/Burst.xml", "Particle/Fire.xml", "Particle/SnowExplosionBig.xml",
            "Particle/Spark.pfx", "Particle/SparkBig.pfx", "Particle/ExplosionBig.pfx"
        };
        for (const char* p : kSparkCandidates) {
            ParticleEffect* e = cache->GetResource<ParticleEffect>(String(p));
            if (e && !e->GetName().Empty() && e->GetMaterial() != nullptr) { sparkEffect_ = e; break; }
        }
        static const char* kSmokeCandidates[] = {
            "Particle/Dust.xml", "Particle/SmokeStack.xml", "Particle/SnowExplosionFade.xml",
            "Particle/Smoke.pfx", "Particle/Dust.pfx", "Particle/Mist.pfx"
        };
        for (const char* p : kSmokeCandidates) {
            ParticleEffect* e = cache->GetResource<ParticleEffect>(String(p));
            if (e && !e->GetName().Empty() && e->GetMaterial() != nullptr) { smokeEffect_ = e; break; }
        }

        // Если ни один .pfx не загрузился (Data неполный / битые файлы), строим
        // эффекты прямо в памяти на базе процедурных ParticleEffect и локальных
        // материалов ParticleAdditive/ParticleAlphaBlend.
        if (!sparkEffect_) {
            sparkEffectStore_ = MakeProceduralParticles("Materials/ParticleAdditive.xml",
                                                        120, 60.0f, 0.05f, 0.25f, 0.8f, true);
            sparkEffect_ = sparkEffectStore_;
        }
        if (!smokeEffect_) {
            smokeEffectStore_ = MakeProceduralParticles("Materials/ParticleAlphaBlend.xml",
                                                        80, 30.0f, 0.3f, 0.9f, 1.6f, false);
            smokeEffect_ = smokeEffectStore_;
        }
        haveParticles_ = (sparkEffect_ != nullptr) || (smokeEffect_ != nullptr);
        if (haveParticles_)
            URHO3D_LOGINFO(String("Частицы активны: ") + (sparkEffect_ ? "искры " : "") + (smokeEffect_ ? "дым" : ""));
        else
            URHO3D_LOGINFO("Частицы недоступны: нет .pfx и материалов — включены Lite-декали/осколки.");
    }

    SharedPtr<ParticleEffect> sparkEffectStore_, smokeEffectStore_; // владение fallback-эффектами

    // Программный ParticleEffect из стоковых материалов проекта.
    // Нужен как fallback, если .pfx отсутствует в неполной portable-копии Data/.
    SharedPtr<ParticleEffect> MakeProceduralParticles(const char* materialName, int maxParticles,
                                                      float emissionRate, float minSize, float maxSize,
                                                      float ttl, bool additive) {
        auto* cache = GetSubsystem<ResourceCache>();
        if (!cache) return SharedPtr<ParticleEffect>();
        Material* material = cache->GetResource<Material>(String(materialName));
        if (!material)
            material = cache->GetResource<Material>(additive ? "Materials/ParticleAdditive.xml"
                                                              : "Materials/ParticleAlphaBlend.xml");
        if (!material) material = cache->GetResource<Material>("Materials/Particle.xml");
        if (!material) return SharedPtr<ParticleEffect>();

        SharedPtr<ParticleEffect> effect(new ParticleEffect(context_));
        effect->SetMaterial(material);
        effect->SetNumParticles((unsigned)Max(1, maxParticles));
        effect->SetEmitterType(EMITTER_BOX);
        effect->SetEmitterSize(Vector3(0.25f, 0.25f, 0.25f));
        effect->SetMinDirection(Vector3(-20.0f, 45.0f, -20.0f));
        effect->SetMaxDirection(Vector3(20.0f, 90.0f, 20.0f));
        effect->SetConstantForce(additive ? Vector3(0.0f, -42.0f, 0.0f)
                                          : Vector3(0.0f, -18.0f, 0.0f));
        effect->SetDampingForce(0.25f);
        effect->SetMinEmissionRate(Max(1.0f, emissionRate * 0.70f));
        effect->SetMaxEmissionRate(Max(1.0f, emissionRate * 1.30f));
        effect->SetMinParticleSize(Vector2(minSize, minSize));
        effect->SetMaxParticleSize(Vector2(maxSize, maxSize));
        effect->SetMinTimeToLive(Max(0.05f, ttl * 0.55f));
        effect->SetMaxTimeToLive(Max(0.10f, ttl));
        effect->SetMinVelocity(additive ? 2.0f : 0.8f);
        effect->SetMaxVelocity(additive ? 6.0f : 3.0f);
        effect->SetMinRotation(-180.0f);
        effect->SetMaxRotation(180.0f);
        effect->SetMinRotationSpeed(-90.0f);
        effect->SetMaxRotationSpeed(90.0f);
        effect->SetSizeMul(0.72f);
        effect->SetNumColorFrames(2);
        effect->SetColorFrame(0, ColorFrame(additive ? Color(1.0f, 0.82f, 0.40f, 1.0f)
                                                       : Color(0.82f, 0.90f, 1.0f, 0.55f), 0.0f));
        effect->SetColorFrame(1, ColorFrame(additive ? Color(1.0f, 0.18f, 0.04f, 0.0f)
                                                       : Color(0.35f, 0.45f, 0.62f, 0.0f), 1.0f));
        return effect;
    }



    // =========================================================================
    // Создание сцены
    // =========================================================================
    
    void CreateScene() {
        scene_ = new Scene(context_);
        
        // Физика — лёгкий движок (Lite), компонент PhysicsWorld/Bullet не создаётся
        colliders_.Clear(); // на случай повторного создания сцены (рестарт)
        
        // Отладочный рендерер
        debugRenderer_ = scene_->CreateComponent<DebugRenderer>();
        
        // Создаем октодерево
        scene_->CreateComponent<Octree>();
        
        // Создаем уровень
        CreateFloor();
        CreateWalls();
        // Потолок убран: арена открыта небу — прыжки и динамическая камера смотрят на skybox
        CreateObstacles();
        CreateStructures();
        CreateTargets();
        
        // Небо и декорации новой арены
        CreateSky();
        CreateArenaDecor();
        BuildContactShadows();
        CreateExplosiveBarrels();
        CreateJumpPads();
        CreatePickups();

        // Создаем освещение
        CreateLighting();

        // Зона рендеринга: IBL Cubemap отражения + атмосферная дымка
        CreateZone();

        // Позиционные звуки: пул источников создаётся один раз на сцену
        InitSfx3DPool();
    }

    void CreateZone() {
        Node* zoneNode = scene_->CreateChild("Zone");
        Zone* zone = zoneNode->CreateComponent<Zone>();
        sceneZone_ = zone;
        zone->SetBoundingBox(BoundingBox(-850.0f, 850.0f));
        // Альфа-канал AmbientColor (0.68) задаёт силу IBL отражений в шейдере IBL.glsl!
        zone->SetAmbientColor(Color(0.24f, 0.28f, 0.38f, 0.68f));
        zone->SetAmbientGradient(true);
        zone->SetFogColor(Color(0.14f, 0.12f, 0.22f));
        zone->SetFogStart(75.0f);
        zone->SetFogEnd(265.0f);
        zone->SetHeightFog(true);
        zone->SetFogHeight(-4.5f);
        zone->SetFogHeightScale(0.055f);
        EnsureSkyCubemap();
        if (skyCube_) zone->SetZoneTexture(skyCube_);
    }

    void CreateSky() {
        auto* cache = GetSubsystem<ResourceCache>();
        EnsureSkyCubemap();
        Node* skyNode = scene_->CreateChild("Sky");

        // Истинный 360° бесшовный Cubemap Skybox через Techniques/DiffSkybox.xml
        Material* baseSky = cache->GetResource<Material>("Materials/Skybox.xml");
        if (baseSky && skyCube_) {
            SharedPtr<Material> sm = baseSky->Clone();
            sm->SetTexture(TU_DIFFUSE, skyCube_);
            sm->SetShaderParameter("MatDiffColor", Variant(Color(1.05f, 1.02f, 1.08f, 1.0f)));
            tintedMatStore_.Push(sm);
            skyMaterial_ = sm.Get();
            Skybox* sky = skyNode->CreateComponent<Skybox>();
            sky->SetModel(boxModel_);
            sky->SetMaterial(skyMaterial_);
            return;
        }

        // Резервный 2D скайбокс
        SharedPtr<Material> skyM = MakeTinted(nullptr, nullptr, Color(150, 185, 235));
        skyMaterial_ = skyM.Get();
        if (skyTexture_) {
            skyMaterial_->SetTexture(TU_DIFFUSE, skyTexture_);
            skyMaterial_->SetCullMode(CULL_NONE);
            Skybox* sky = skyNode->CreateComponent<Skybox>();
            sky->SetModel(boxModel_);
            sky->SetMaterial(skyMaterial_);
        }
    }

    void CreateJumpPads() {
        jumpPads_.Clear();
        const Vector3 padCoords[4] = {
            Vector3( 19.0f, 0.04f,  19.0f),
            Vector3(-19.0f, 0.04f,  19.0f),
            Vector3( 19.0f, 0.04f, -19.0f),
            Vector3(-19.0f, 0.04f, -19.0f)
        };
        SharedPtr<Material> padGlow = MakeHDRGlow(Color(0.20f, 2.4f, 2.8f, 1.0f));
        SharedPtr<Material> padGold = MakeHDRGlow(Color(2.6f, 1.8f, 0.25f, 1.0f));
        Material* baseMetal = hdPanel_ ? hdPanel_ : metalMaterial_;
        Model* cyl = cylModel_ ? cylModel_ : boxModel_;

        for (int i = 0; i < 4; ++i) {
            Node* pad = scene_->CreateChild("JumpPad", LOCAL);
            pad->SetPosition(padCoords[i]);
            AddPart(pad, Vector3(0, 0.05f, 0), Vector3(2.8f, 0.12f, 2.8f), baseMetal, cyl, true);
            AddPart(pad, Vector3(0, 0.12f, 0), Vector3(2.25f, 0.05f, 2.25f), padGlow.Get(), cyl, false);
            Node* hoverRing = AddPart(pad, Vector3(0, 0.42f, 0), Vector3(1.55f, 0.06f, 1.55f), padGold.Get(), cyl, false);

            JumpPadData jp;
            jp.node_ = pad;
            jp.ringNode_ = hoverRing;
            jp.pos_ = padCoords[i];
            jp.phase_ = (float)i * 1.57f;
            jumpPads_.Push(jp);
        }
    }

    void UpdateJumpPads(float dt) {
        if (jumpPadCooldown_ > 0.0f) jumpPadCooldown_ = Max(0.0f, jumpPadCooldown_ - dt);
        if (!cameraNode_) return;
        Vector3 camPos = cameraNode_->GetPosition();
        Vector3 feet(camPos.x_, camPos.y_ - eyeHeight_, camPos.z_);

        for (unsigned i = 0; i < (unsigned)jumpPads_.Size(); ++i) {
            JumpPadData& jp = jumpPads_[i];
            if (jp.ringNode_) {
                float h = 0.36f + 0.18f * (0.5f + 0.5f * sinf(timeAcc_ * 4.5f + jp.phase_));
                float sc = 1.40f + 0.25f * sinf(timeAcc_ * 4.5f + jp.phase_);
                jp.ringNode_->SetPosition(Vector3(0, h, 0));
                jp.ringNode_->SetScale(Vector3(sc, 0.05f, sc));
            }
            if (jumpPadCooldown_ <= 0.0f && !inMenu_ && !gameOver_) {
                float dx = feet.x_ - jp.pos_.x_;
                float dz = feet.z_ - jp.pos_.z_;
                if (dx * dx + dz * dz < 2.65f && fabsf(feet.y_ - jp.pos_.y_) < 1.25f) {
                    jumpPadCooldown_ = 0.65f;
                    verticalVelocity_ = 14.6f;
                    onGround_ = false;
                    airborneFromPad_ = true;
                    playerVelocity_ *= 1.28f;
                    AddCameraShake(0.07f);
                    if (soundSource_ && jumpPadSound_) {
                        soundSource_->SetGain(SfxGain(0.85f));
                        soundSource_->Play(jumpPadSound_);
                    }
                    CreateShockwave(jp.pos_ + Vector3(0, 0.2f, 0), nullptr, 0.45f);
                }
            }
        }
    }

    void CreateExplosiveBarrels() {
        barrels_.Clear();
        const Vector3 posList[] = {
            Vector3( 16.0f, 0.85f,   0.0f), Vector3(-16.0f, 0.85f,   0.0f),
            Vector3(  0.0f, 0.85f,  16.0f), Vector3(  0.0f, 0.85f, -16.0f),
            Vector3( 26.0f, 0.85f,  18.0f), Vector3(-26.0f, 0.85f,  18.0f),
            Vector3( 26.0f, 0.85f, -18.0f), Vector3(-26.0f, 0.85f, -18.0f),
            Vector3( 18.0f, 0.85f,  28.0f), Vector3(-18.0f, 0.85f, -28.0f),
            Vector3( 40.0f, 0.85f,   0.0f), Vector3(-40.0f, 0.85f,   0.0f),
            Vector3(  0.0f, 0.85f,  40.0f), Vector3(  0.0f, 0.85f, -40.0f)
        };
        SharedPtr<Material> ledRed = MakeHDRGlow(Color(3.2f, 0.25f, 0.18f, 1.0f));
        SharedPtr<Material> fallbackHaz = MakePBR(Color(215, 35, 30), 0.30f, 0.55f);
        Material* bMat = hdHazard_ ? hdHazard_ : fallbackHaz.Get();
        Model* cyl = cylModel_ ? cylModel_ : boxModel_;
        Model* sph = sphereModel_ ? sphereModel_ : boxModel_;

        for (const auto& bp : posList) {
            Node* bn = scene_->CreateChild("HazardBarrel", LOCAL);
            bn->SetPosition(bp);
            Node* body = AddPart(bn, Vector3::ZERO, Vector3(1.05f, 1.70f, 1.05f), bMat, cyl, true);
            (void)body;
            Node* led = AddPart(bn, Vector3(0.0f, 0.92f, 0.0f), Vector3(0.22f, 0.12f, 0.22f), ledRed.Get(), sph, false);

            ExplosiveBarrel eb;
            eb.node_ = bn;
            eb.beacon_ = led;
            eb.home_ = bp;
            eb.hp_ = 42.0f;
            eb.exploded_ = false;
            eb.respawn_ = 0.0f;
            // tag = 3 (битовая маска 1<<3 = 8): попадают пули и взрывы + игрок не проходит сквозь бочку!
            eb.colliderIdx_ = AddBoxCollider(bp, Vector3(0.56f, 0.88f, 0.56f), Collision::BARREL, bn);
            barrels_.Push(eb);
        }
    }

    void DetonateBarrel(ExplosiveBarrel& eb) {
        if (eb.exploded_) return;
        eb.exploded_ = true;
        eb.respawn_ = 22.0f;
        Vector3 center = eb.home_;
        RemoveColliderLite(eb.colliderIdx_);
        eb.colliderIdx_ = -1;
        if (eb.node_) eb.node_->SetEnabled(false);

        CreateExplosionEffect(center);
        CreateShockwave(center, nullptr, 0.72f);
        CreateDebrisBurst(center);
        if (barrelBoomSound_) PlaySfx3D(center, barrelBoomSound_, 1.0f);
        else PlayExplosionAt(center);
        AddCameraShake(0.24f);
        PushKillFeed("ДЕТОНАЦИЯ ТОПЛИВНОЙ БОЧКИ!");
        ++barrelsDetonatedRun_;
        if (barrelsDetonatedRun_ >= 5) UnlockAchievement(2, "ПИРОМАН КУРЯТНИКА (5 бочек за забег)");

        // Мощный взрыв по площади (радиус 9.5 м, урон до 185 + цепная реакция соседних бочек!)
        const float rad = 9.5f;
        for (unsigned i = 0; i < (unsigned)enemies_.Size(); ++i) {
            if (!enemies_[i].alive_ || !enemies_[i].node_) continue;
            float d = (enemies_[i].node_->GetPosition() - center).Length();
            if (d < rad) {
                float dmg = 185.0f * (1.0f - d / rad * 0.75f);
                SpawnFloatingDamage(enemies_[i].node_->GetPosition() + Vector3(0, 1.5f, 0), (int)dmg, true);
                DamageEnemy(enemies_[i], dmg);
            }
        }
        for (unsigned i = 0; i < (unsigned)targets_.Size(); ++i) {
            if (!targets_[i].isActive_ || !targets_[i].node_) continue;
            float d = (targets_[i].node_->GetPosition() - center).Length();
            if (d < rad) {
                targets_[i].health_ -= 180.0f * (1.0f - d / rad);
                if (targets_[i].health_ <= 0.0f) DestroyTarget(targets_[i]);
            }
        }
        if (cameraNode_ && !gameOver_) {
            float pd = (cameraNode_->GetPosition() - center).Length();
            if (pd < rad * 0.75f) DamagePlayer(55.0f * (1.0f - pd / (rad * 0.75f)));
        }
        // Цепная реакция по соседним бочкам
        for (unsigned i = 0; i < (unsigned)barrels_.Size(); ++i) {
            if (barrels_[i].exploded_) continue;
            float d = (barrels_[i].home_ - center).Length();
            if (d < rad * 0.85f) {
                barrels_[i].hp_ -= 120.0f * (1.0f - d / rad);
                if (barrels_[i].hp_ <= 0.0f) DetonateBarrel(barrels_[i]);
            }
        }
    }

    void UpdateExplosiveBarrels(float dt) {
        for (unsigned i = 0; i < (unsigned)barrels_.Size(); ++i) {
            ExplosiveBarrel& eb = barrels_[i];
            if (eb.exploded_) {
                eb.respawn_ -= dt;
                if (eb.respawn_ <= 0.0f) {
                    eb.exploded_ = false;
                    eb.hp_ = 42.0f;
                    if (eb.node_) eb.node_->SetEnabled(true);
                    eb.colliderIdx_ = AddBoxCollider(eb.home_, Vector3(0.56f, 0.88f, 0.56f), Collision::BARREL, eb.node_.Get());
                }
            } else if (eb.beacon_) {
                float p = 0.75f + 0.45f * sinf(timeAcc_ * 6.5f + (float)i * 1.3f);
                eb.beacon_->SetScale(Vector3(0.20f * p, 0.12f * p, 0.20f * p));
            }
        }
    }

    void CreateArenaDecor() {
        auto* cache = GetSubsystem<ResourceCache>();
        SharedPtr<Material> glowRed   = MakeHDRGlow(Color(2.8f, 0.22f, 0.20f, 1.0f));
        SharedPtr<Material> glowCyan  = MakeHDRGlow(Color(0.20f, 2.15f, 2.95f, 1.0f));
        SharedPtr<Material> glowGreen = MakeHDRGlow(Color(0.30f, 2.55f, 0.95f, 1.0f));
        SharedPtr<Material> glowPink  = MakeHDRGlow(Color(2.8f, 0.22f, 1.35f, 1.0f));
        const float half = GameConstants::ARENA_SIZE * GameConstants::TILE_SIZE / 2.0f;

        // ===== АРХИТЕКТУРА ПЕРИМЕТРА (стены больше не «одна доска на 256 м») =====
        // Было: четыре бокса во всю длину + неоновая тяга сверху. На дистанции
        // 100+ м такая стена читается как плоский забор: на ней нет ни одного
        // вертикального ритма, глазу не за что зацепиться, и он не понимает ни
        // масштаб, ни расстояние до стены.
        //
        // Ставим архитектурный ордер: пилястры через 16 м, три горизонтальных
        // пояса (цоколь, середина, карниз) и тонкое ребро между поясами. Всё с
        // UV в метрах (HdKit) и одним мешем на материал: 3 draw call на весь
        // 256-метровый периметр вместо сотен нод.
        {
            const float w = half;              // половина арены в метрах
            const float pillarStep = 16.0f;
            Hd::Mesh mPanel;   // пилястры: HD-титан
            Hd::Mesh mStoneT;  // цоколь и карниз: камень
            Hd::Mesh mMetalT;  // пояса и рёбра: сталь

            // Координаты стороны: 0 = север (-Z), 1 = юг (+Z), 2 = запад (-X),
            // 3 = восток (+X). alongX — сторона тянется вдоль X.
            auto sidePlane = [&](int side) {
                return (side == 0 || side == 2) ? -w : w;
            };
            auto alongAxis = [](int side) { return side < 2; };

            // 1. Пилястры: вертикальные лопатки с базой и капителью.
            //    Именно они дают вертикальный ритм и «объясняют» высоту стены.
            for (int side = 0; side < 4; ++side) {
                const bool alongX = alongAxis(side);
                const float plane = sidePlane(side);
                const float inward = (plane < 0.0f) ? 1.0f : -1.0f;
                for (float t = -w + pillarStep * 0.5f; t <= w - 0.5f; t += pillarStep) {
                    const float out = inward * 0.18f;      // выступ из стены
                    const float sx = alongX ? 1.05f : 0.36f;
                    const float sz = alongX ? 0.36f : 1.05f;
                    const float cx = alongX ? t : plane + out * 0.5f;
                    const float cz = alongX ? plane + out * 0.5f : t;
                    Hd::AddChamfer(mPanel, cx, 4.90f, cz, sx, 7.60f, sz, 0.05f, 1.6f);
                    Hd::AddChamfer(mStoneT, cx, 1.15f, cz, sx * 1.35f, 0.30f, sz * 1.35f, 0.04f, 1.4f);
                    Hd::AddChamfer(mStoneT, cx, 8.62f, cz, sx * 1.45f, 0.34f, sz * 1.45f, 0.05f, 1.4f);
                }
            }

            // 2. Пояса: три длинных блока на сторону (в 16 раз короче, чем
            //    «по куску на каждый пролёт»).
            const float len = w * 2.0f;
            for (int side = 0; side < 4; ++side) {
                const bool alongX = alongAxis(side);
                const float plane = sidePlane(side);
                const float inward = (plane < 0.0f) ? 1.0f : -1.0f;
                const float off = inward * 0.06f;
                auto belt = [&](float y, float h, float thick, Hd::Mesh& mesh, float tile) {
                    Hd::AddChamfer(mesh,
                                   alongX ? 0.0f : plane + off,
                                   y,
                                   alongX ? plane + off : 0.0f,
                                   alongX ? len : thick,
                                   h,
                                   alongX ? thick : len,
                                   0.03f, tile);
                };
                belt(0.55f, 0.34f, 0.16f, mStoneT, 1.2f);   // цоколь
                belt(4.30f, 0.16f, 0.10f, mMetalT, 1.0f);   // середина
                belt(6.60f, 0.06f, 0.04f, mMetalT, 1.0f);   // ребро
                belt(9.05f, 0.40f, 0.22f, mStoneT, 1.2f);   // карниз
            }

            // 3. Тонкие вертикальные рёбра между пилястрами — «шагрень» на
            //    крупных плоскостях, чтобы вблизи стена не была пустой.
            for (int side = 0; side < 4; ++side) {
                const bool alongX = alongAxis(side);
                const float plane = sidePlane(side);
                const float inward = (plane < 0.0f) ? 1.0f : -1.0f;
                for (float t = -w; t <= w - 0.5f; t += pillarStep * 0.5f) {
                    const float cx = alongX ? t : plane + inward * 0.03f;
                    const float cz = alongX ? plane + inward * 0.03f : t;
                    Hd::AddBox(mMetalT, cx, 7.05f, cz,
                               alongX ? 0.06f : 0.05f, 4.30f, alongX ? 0.05f : 0.06f, 0.0f, 1.0f);
                }
            }

            auto emitArenaMesh = [this](Hd::Mesh& mesh, Material* mat, const char* name) {
                if (mesh.Empty()) return;
                Node* n = scene_->CreateChild(name);
                CustomGeometry* cg = n->CreateComponent<CustomGeometry>();
                cg->BeginGeometry(0, TRIANGLE_LIST);
                for (const Hd::Vertex& v : mesh.verts) {
                    cg->DefineVertex(Vector3(v.x, v.y, v.z));
                    cg->DefineNormal(Vector3(v.nx, v.ny, v.nz));
                    cg->DefineTexCoord(Vector2(v.u, v.v));
                    cg->DefineTangent(Vector4(v.tx, v.ty, v.tz, v.tw));
                    cg->DefineColor(Color::WHITE);
                }
                cg->Commit();
                cg->SetMaterial(mat ? mat : fallbackMat_);
                // Периметр не отбрасывает тени: это чистая архитектура, а
                // теневая карта на 256 м всё равно ничего не покажет.
                cg->SetCastShadows(false);
                decoNodes_.Push(SharedPtr<Node>(n));
            };
            emitArenaMesh(mPanel,  hdPanel_ ? hdPanel_ : metalMaterial_, "PerimeterPanels");
            emitArenaMesh(mStoneT, hdStone_ ? hdStone_ : stoneMaterial_, "PerimeterStone");
            emitArenaMesh(mMetalT, hdMetal_ ? hdMetal_ : metalMaterial_, "PerimeterMetal");
        }

        // Светящиеся неоновые полосы вдоль стен
        for (int side = 0; side < 4; ++side) {
            for (int seg = 0; seg < 6; ++seg) {
                Node* strip = scene_->CreateChild("NeonStrip");
                float t = -half + (half * 2.0f) * (seg / 5.0f);
                if (side == 0) { strip->SetPosition(Vector3(t, 0.15f, -half + 0.6f)); strip->SetScale(Vector3(half/3.2f, 0.06f, 0.12f)); }
                else if (side == 1) { strip->SetPosition(Vector3(t, 0.15f, half - 0.6f)); strip->SetScale(Vector3(half/3.2f, 0.06f, 0.12f)); }
                else if (side == 2) { strip->SetPosition(Vector3(-half + 0.6f, 0.15f, t)); strip->SetScale(Vector3(0.12f, 0.06f, half/3.2f)); }
                else { strip->SetPosition(Vector3(half - 0.6f, 0.15f, t)); strip->SetScale(Vector3(0.12f, 0.06f, half/3.2f)); }
                StaticModel* sm = strip->CreateComponent<StaticModel>();
                sm->SetModel(boxModel_);
                sm->SetMaterial((seg % 2) ? glowCyan : glowGreen);
                decoNodes_.Push(SharedPtr<Node>(strip));
            }
        }

        // Ящики-укрытия с деревянной HD текстурой
        const Vector3 cratePos[] = {
            Vector3(14, 1, 14), Vector3(-16, 1, 10), Vector3(12, 1, -18),
            Vector3(-14, 1, -14), Vector3(22, 1, 4), Vector3(-30, 1, 7)
        };
        for (const auto& pos : cratePos) {
            Node* crate = scene_->CreateChild("Crate");
            crate->SetPosition(pos);
            crate->SetScale(Vector3(2.0f, 2.0f, 2.0f));
            crate->SetRotation(Quaternion(0, (float)(RandMod(90) - 45), 0));
            StaticModel* cm = crate->CreateComponent<StaticModel>();
            cm->SetModel(boxModel_);
            SharedPtr<Material> tintedWood = MakeTinted(nullptr, nullptr,
                Color(180 + (RandMod(50)), 140 + (RandMod(40)), 90 + (RandMod(30))));
            cm->SetMaterial(hdCrate_ ? hdCrate_ : tintedWood.Get());
            AddBoxCollider(pos, Vector3(1.0f, 1.0f, 1.0f)); // Lite-коллайдер вместо Bullet
        }

        // Бочки с металлической HD-текстурой (укрытия в центре)
        const Vector3 barrelPos[] = {
            Vector3(5, 0.9f, -6), Vector3(-7, 0.9f, 5), Vector3(9, 0.9f, 9),
            Vector3(-4, 0.9f, -11), Vector3(14, 0.9f, -6), Vector3(-12, 0.9f, -8)
        };
        for (const auto& bp : barrelPos) {
            Node* barrel = scene_->CreateChild("Barrel");
            barrel->SetPosition(bp);
            barrel->SetScale(Vector3(1.1f, 1.8f, 1.1f));
            StaticModel* bm2 = barrel->CreateComponent<StaticModel>();
            Model* cylM = cache->GetResource<Model>("Models/Cylinder.mdl");
            bm2->SetModel(cylM ? cylM : boxModel_);
            SharedPtr<Material> barrelTint = MakeTinted(nullptr, nullptr,
                Color(60 + (RandMod(40)), 90 + (RandMod(60)), 110 + (RandMod(50))));
            bm2->SetMaterial(hdMetal_ ? hdMetal_ : barrelTint.Get());
            AddBoxCollider(bp, Vector3(0.55f, 0.9f, 0.55f)); // Lite-коллайдер вместо Bullet
        }

        // Фонари вдоль дорожек — тёплый свет
        const Vector3 lampPos[] = {
            Vector3(18, 0, 0), Vector3(-18, 0, 0), Vector3(0, 0, 18), Vector3(0, 0, -18)
        };
        for (const auto& lp : lampPos) {
            Node* pole = scene_->CreateChild("LampPole");
            pole->SetPosition(lp + Vector3(0, 2.5f, 0));
            pole->SetScale(Vector3(0.2f, 5.0f, 0.2f));
            StaticModel* pm = pole->CreateComponent<StaticModel>();
            pm->SetModel(boxModel_);
            pm->SetMaterial(metalMaterial_);
            Node* head = scene_->CreateChild("LampHead");
            head->SetPosition(lp + Vector3(0, 5.1f, 0));
            head->SetScale(0.6f);
            StaticModel* hm = head->CreateComponent<StaticModel>();
            hm->SetModel(sphereModel_ ? sphereModel_ : boxModel_);
            { SharedPtr<Material> hmM = MakeTinted(nullptr, nullptr, Color(255, 230, 160)); if (hmM) hm->SetMaterial(hmM.Get()); }
            Node* ln2 = scene_->CreateChild("LampLight");
            ln2->SetPosition(lp + Vector3(0, 5.0f, 0));
            Light* l2 = ln2->CreateComponent<Light>();
            l2->SetLightType(LIGHT_POINT);
            l2->SetColor(Color(1.0f, 0.85f, 0.55f));
            l2->SetRange(14.0f);
            l2->SetBrightness(0.9f);
            decoNodes_.Push(SharedPtr<Node>(pole)); decoNodes_.Push(SharedPtr<Node>(head)); decoNodes_.Push(SharedPtr<Node>(ln2));
        }

        // Дополнительные ящики-пирамидки
        const Vector3 stackPos[] = { Vector3(20, 1, 20), Vector3(-20, 1, -20), Vector3(20, 3, 20) };
        for (const auto& sp : stackPos) {
            Node* crate2 = scene_->CreateChild("CrateStack");
            crate2->SetPosition(sp);
            crate2->SetScale(Vector3(1.4f, 1.4f, 1.4f));
            crate2->SetRotation(Quaternion(0, (float)(RandMod(90)), 0));
            StaticModel* cm2 = crate2->CreateComponent<StaticModel>();
            cm2->SetModel(boxModel_);
            cm2->SetMaterial(hdCrate_ ? hdCrate_ : stoneMaterial_);
            AddBoxCollider(sp, Vector3(0.7f, 0.7f, 0.7f)); // Lite-коллайдер вместо Bullet
        }

        // Антенны-вышки по углам с красными маяками
        const float off = half - 4.0f;
        const Vector3 towers[] = { Vector3(off,0,off), Vector3(-off,0,off), Vector3(off,0,-off), Vector3(-off,0,-off) };
        for (const auto& tp : towers) {
            Node* mast = scene_->CreateChild("Mast");
            mast->SetPosition(tp + Vector3(0, 6, 0));
            mast->SetScale(Vector3(0.35f, 12.0f, 0.35f));
            StaticModel* mm = mast->CreateComponent<StaticModel>();
            mm->SetModel(boxModel_);
            mm->SetMaterial(metalMaterial_);
            Node* beacon = scene_->CreateChild("Beacon");
            beacon->SetPosition(tp + Vector3(0, 12.4f, 0));
            beacon->SetScale(0.5f);
            StaticModel* bm = beacon->CreateComponent<StaticModel>();
            bm->SetModel(sphereModel_ ? sphereModel_ : boxModel_);
            bm->SetMaterial(glowRed);
            // Маяки светятся материалом (unlit + bloom), а не отдельным Light:
            // 4 лишних динамических источника в forward-рендере = лишние проходы на каждом объекте.
            decoNodes_.Push(SharedPtr<Node>(mast)); decoNodes_.Push(SharedPtr<Node>(beacon));

            // Вращающийся маячный венец делает дальние углы заметными даже в тумане.
            Node* ring = scene_->CreateChild("PerimeterBeaconRing");
            ring->SetPosition(tp + Vector3(0, 11.5f, 0));
            for (int r = 0; r < 8; ++r) {
                float a = (float)r * 45.0f * 0.0174533f;
                Node* marker = ring->CreateChild("Marker");
                marker->SetPosition(Vector3(cosf(a) * 1.0f, 0.0f, sinf(a) * 1.0f));
                marker->SetScale(Vector3(0.26f, 0.08f, 0.08f));
                marker->SetRotation(Quaternion(-a * 57.29578f, Vector3::UP));
                StaticModel* rsm = marker->CreateComponent<StaticModel>();
                rsm->SetModel(boxModel_);
                rsm->SetMaterial((r % 2) ? glowCyan.Get() : glowRed.Get());
                rsm->SetCastShadows(false);
            }
            AnimatedDeco beaconAnim;
            beaconAnim.node_ = SharedPtr<Node>(ring);
            beaconAnim.pos_ = ring->GetPosition();
            beaconAnim.spin_ = (tp.x_ * tp.z_ > 0.0f) ? 34.0f : -34.0f;
            beaconAnim.bobAmp_ = 0.12f;
            beaconAnim.bobSpeed_ = 2.0f;
            beaconAnim.phase_ = tp.x_ + tp.z_;
            animatedDeco_.Push(beaconAnim);
        }

        // Четыре дальних «сектора» с арками и цветовой маркировкой. Они создают
        // читаемые входы на карту и разбивают длинные 256-метровые линии обзора.
        const Vector3 gatePos[] = {
            Vector3(0, 0, -half * 0.76f), Vector3(0, 0, half * 0.76f),
            Vector3(-half * 0.76f, 0, 0), Vector3(half * 0.76f, 0, 0)
        };
        for (int i = 0; i < 4; ++i) {
            bool horizontal = (i < 2);
            Material* glow = (i % 2) ? glowPink.Get() : glowCyan.Get();
            Vector3 gp = gatePos[i];
            Vector3 side = horizontal ? Vector3(1, 0, 0) : Vector3(0, 0, 1);
            Vector3 inward = horizontal ? Vector3(0, 0, (gp.z_ < 0 ? 1 : -1))
                                       : Vector3((gp.x_ < 0 ? 1 : -1), 0, 0);
            Node* gate = scene_->CreateChild("SectorGate");
            gate->SetPosition(gp);
            Vector3 postL = gp + side * -3.6f + Vector3(0, 2.6f, 0);
            Vector3 postR = gp + side *  3.6f + Vector3(0, 2.6f, 0);
            AddPart(gate, side * -3.6f + Vector3(0, 2.6f, 0), Vector3(1.2f, 5.2f, 1.2f), hdPanel_ ? hdPanel_ : metalMaterial_, boxModel_, true);
            AddPart(gate, side *  3.6f + Vector3(0, 2.6f, 0), Vector3(1.2f, 5.2f, 1.2f), hdPanel_ ? hdPanel_ : metalMaterial_, boxModel_, true);
            AddBoxCollider(postL, Vector3(0.6f, 2.6f, 0.6f));
            AddBoxCollider(postR, Vector3(0.6f, 2.6f, 0.6f));
            AddPart(gate, Vector3(0, 5.1f, 0), horizontal ? Vector3(8.4f, 0.8f, 1.2f) : Vector3(1.2f, 0.8f, 8.4f), glow, boxModel_, false);
            Node* sign = AddPart(gate, Vector3(0, 4.3f, 0), Vector3(3.4f, 0.12f, 0.12f), glow, boxModel_, false);
            sign->SetRotation(Quaternion(horizontal ? 0.0f : 90.0f, Vector3::UP));
            (void)inward;
        }
    }
    
    void CreateFloor() {
        // Один меш на всю большую арену с UV-тайлингом: вместо тысяч плиток — один draw call.
        const float size = GameConstants::ARENA_SIZE * GameConstants::TILE_SIZE; // 256 м
        const float uv = GameConstants::FLOOR_UV_TILES;

        Node* floorNode = scene_->CreateChild("Floor");
        floorNode->SetPosition(Vector3(0.0f, GameConstants::FLOOR_Y, 0.0f));

        CustomGeometry* floorGeom = floorNode->CreateComponent<CustomGeometry>();
        floorGeom->BeginGeometry(0, TRIANGLE_LIST);
        auto addVertex = [floorGeom](const Vector3& pos, float u, float v) {
            floorGeom->DefineVertex(pos);
            floorGeom->DefineNormal(Vector3::UP);
            floorGeom->DefineTexCoord(Vector2(u, v));
            floorGeom->DefineTangent(Vector4(1.0f, 0.0f, 0.0f, 1.0f)); // для normal-map техник
            floorGeom->DefineColor(Color::WHITE);
        };
        const float h = size * 0.5f;
        // Обход против часовой стрелки (вид сверху) — нормаль смотрит вверх
        addVertex(Vector3(-h, 0.0f, -h), 0.0f, 0.0f);
        addVertex(Vector3(-h, 0.0f,  h), 0.0f, uv);
        addVertex(Vector3( h, 0.0f,  h), uv,   uv);
        addVertex(Vector3(-h, 0.0f, -h), 0.0f, 0.0f);
        addVertex(Vector3( h, 0.0f,  h), uv,   uv);
        addVertex(Vector3( h, 0.0f, -h), uv,   0.0f);
        floorGeom->Commit();
        if (floorMaterialLight_) floorGeom->SetMaterial(floorMaterialLight_);

        // Коллайдер полу не нужен: пол — аналитическая плоскость y = FLOOR_Y внутри RaycastLite.
    }
    
    void CreateWalls() {
        const float wallHeight = 9.5f;    // высокая кибер-стена: большая арена читается как стадион
        const float wallThickness = 2.0f;
        const float arenaSize = GameConstants::ARENA_SIZE * GameConstants::TILE_SIZE / 2.0f;
        
        // ВАЖНО: куб 1x1 растягивается на ВСЮ длину стороны (2 * arenaSize),
        // иначе каждая стена закрывала только половину периметра и в углах были дыры.
        const float wallLength = arenaSize * 2.0f;
        // Северная стена
        CreateWall(Vector3(0, wallHeight/2, -arenaSize), Vector3(wallLength, wallHeight, wallThickness));
        // Южная стена
        CreateWall(Vector3(0, wallHeight/2, arenaSize), Vector3(wallLength, wallHeight, wallThickness));
        // Западная стена
        CreateWall(Vector3(-arenaSize, wallHeight/2, 0), Vector3(wallThickness, wallHeight, wallLength));
        // Восточная стена
        CreateWall(Vector3(arenaSize, wallHeight/2, 0), Vector3(wallThickness, wallHeight, wallLength));

        // Верхний светящийся пояс по периметру (без физики — только красота в тумане)
        SharedPtr<Material> neonStrip = MakeTinted(nullptr, nullptr, Color(60, 220, 255));
        const float topY = wallHeight - 0.4f;
        Node* sN = scene_->CreateChild("TrimN"); sN->SetPosition(Vector3(0, topY, -arenaSize + 0.6f)); sN->SetScale(Vector3(arenaSize*2, 0.25f, 0.15f));
        Node* sS = scene_->CreateChild("TrimS"); sS->SetPosition(Vector3(0, topY,  arenaSize - 0.6f)); sS->SetScale(Vector3(arenaSize*2, 0.25f, 0.15f));
        Node* sW = scene_->CreateChild("TrimW"); sW->SetPosition(Vector3(-arenaSize + 0.6f, topY, 0)); sW->SetScale(Vector3(0.15f, 0.25f, arenaSize*2));
        Node* sE = scene_->CreateChild("TrimE"); sE->SetPosition(Vector3( arenaSize - 0.6f, topY, 0)); sE->SetScale(Vector3(0.15f, 0.25f, arenaSize*2));
        Node* trims[4] = { sN, sS, sW, sE };
        for (Node* t : trims) {
            StaticModel* sm = t->CreateComponent<StaticModel>();
            sm->SetModel(boxModel_);
            sm->SetMaterial(neonStrip);
            sm->SetCastShadows(false);
            decoNodes_.Push(SharedPtr<Node>(t));
        }
    }
    
    void CreateWall(const Vector3& position, const Vector3& scale) {
        Node* wallNode = scene_->CreateChild("Wall");
        wallNode->SetPosition(position);
        wallNode->SetScale(scale);
        
        StaticModel* model = wallNode->CreateComponent<StaticModel>();
        model->SetModel(boxModel_);
        Material* wallMat = stoneMaterial_;
        if (stoneMaterial_ && Max(scale.x_, scale.z_) > 20.0f) {
            // Пропорциональный тайлинг для 256-метровых стен без горизонтального растягивания плит
            SharedPtr<Material> wm = stoneMaterial_->Clone();
            float len = Max(scale.x_, scale.z_);
            float uTiles = Max(1.0f, floorf(len / Max(4.0f, scale.y_) + 0.5f));
            wm->SetShaderParameter("UOffset", Variant(Vector4(uTiles, 0, 0, 0)));
            wm->SetShaderParameter("VOffset", Variant(Vector4(0, 1.0f, 0, 0)));
            tintedMatStore_.Push(wm);
            wallMat = wm.Get();
        }
        model->SetMaterial(wallMat);
        
        // Физика: Lite-коллайдер (половина scale = half-extents)
        AddBoxCollider(position, scale * 0.5f);
    }
    
    void CreateObstacles() {
        // =====================================================================
        // Карта арены: центральный подиум со ступенями, кольцо укрытий,
        // бетонные блоки, бочки, ящики и угловые бункеры.
        // Всё, во что можно упереться, получает Lite-коллайдер.
        // =====================================================================
        const float half = GameConstants::ARENA_SIZE * GameConstants::TILE_SIZE / 2.0f;

        SharedPtr<Material> neonCyan = MakeTinted(nullptr, nullptr, Color(40, 220, 255));
        SharedPtr<Material> neonPink = MakeTinted(nullptr, nullptr, Color(255, 70, 140));
        SharedPtr<Material> neonGold = MakeHDRGlow(Color(2.2f, 1.65f, 0.25f, 1.0f));

        // Универсальный «блок»: визуал (с авто-подгонкой пропорций UV без растяжения!) + коллайдер
        auto block = [this](const Vector3& pos, const Vector3& size, Material* mat, bool collide = true) {
            Node* n = scene_->CreateChild("Block");
            n->SetPosition(pos);
            n->SetScale(size);
            StaticModel* sm = n->CreateComponent<StaticModel>();
            sm->SetModel(boxModel_);
            Material* useMat = mat ? mat : fallbackMat_;
            if (mat && (mat == stoneMaterial_ || mat == metalMaterial_ || mat == hdPanel_)) {
                float horiz = Max(size.x_, size.z_);
                if (horiz > size.y_ * 2.2f || size.y_ > horiz * 2.2f) {
                    float unit = Max(1.6f, Min(horiz, size.y_));
                    float uT = Clamp(floorf(horiz / unit + 0.5f), 1.0f, 24.0f);
                    float vT = Clamp(floorf(size.y_ / unit + 0.5f), 1.0f, 12.0f);
                    SharedPtr<Material> bm = mat->Clone();
                    bm->SetShaderParameter("UOffset", Variant(Vector4(uT, 0, 0, 0)));
                    bm->SetShaderParameter("VOffset", Variant(Vector4(0, vT, 0, 0)));
                    tintedMatStore_.Push(bm);
                    useMat = bm.Get();
                }
            }
            sm->SetMaterial(useMat);
            sm->SetCastShadows(true);
            if (collide) AddBoxCollider(pos, size * 0.5f);
            return n;
        };

        // ------------------------- центральная площадь 2.5 «ПЕРО СУДЬБЫ» ----
        // Намеренно БЕЗ высокой платформы: враги не умеют запрыгивать (у них фиксированная
        // высота и выталкивание), поэтому подиум стал бы «безопасной точкой», откуда
        // игрок безнаказанно расстреливает арену. Вместо него — открытая площадь
        // с ритуальным двойным кольцом (циан + золото), 4 световыми полосами и колоннами.
        Node* plaza = scene_->CreateChild("Plaza");
        for (int ring = 0; ring < 2; ++ring) {
            Node* disc = plaza->CreateChild("Ring");
            disc->SetPosition(Vector3(0, 0.03f + (float)ring * 0.004f, 0));
            disc->SetScale(Vector3(9.6f - (float)ring * 3.2f, 0.03f, 9.6f - (float)ring * 3.2f));
            StaticModel* dm = disc->CreateComponent<StaticModel>();
            dm->SetModel(cylModel_ ? cylModel_ : boxModel_);
            dm->SetMaterial(ring == 0 ? neonCyan.Get() : neonGold.Get());
            dm->SetCastShadows(false);
        }
        // Четыре неоновые взлётные полосы от центра по сторонам света
        block(Vector3( 8.5f, 0.03f, 0.0f), Vector3(7.0f, 0.02f, 0.35f), neonCyan.Get(), false);
        block(Vector3(-8.5f, 0.03f, 0.0f), Vector3(7.0f, 0.02f, 0.35f), neonCyan.Get(), false);
        block(Vector3(0.0f, 0.03f,  8.5f), Vector3(0.35f, 0.02f, 7.0f), neonGold.Get(), false);
        block(Vector3(0.0f, 0.03f, -8.5f), Vector3(0.35f, 0.02f, 7.0f), neonGold.Get(), false);

        // Колонны-укрытия: 4 штуки по диагоналям, с неоновым поясом
        for (int i = 0; i < 4; ++i) {
            float ang = 45.0f + (float)i * 90.0f;
            float rad = ang * 0.0174533f;
            Vector3 cp(cosf(rad) * 11.0f, 3.5f, sinf(rad) * 11.0f);
            block(cp, Vector3(1.6f, 7.0f, 1.6f), hdPanel_ ? hdPanel_ : metalMaterial_);
            block(cp + Vector3(0, 2.4f, 0), Vector3(1.9f, 0.14f, 1.9f),
                  (i % 2) ? neonPink.Get() : neonCyan.Get(), false);
            block(cp + Vector3(0, -2.4f, 0), Vector3(1.9f, 0.14f, 1.9f), neonCyan.Get(), false);
        }

        // Четыре жёлтых hazard-ежа на ближних диагоналях (перенос из 2.5 «Перо Судьбы»)
        const Vector3 hazards[] = {
            Vector3( 15.0f, 0.7f,  15.0f), Vector3(-15.0f, 0.7f,  15.0f),
            Vector3( 15.0f, 0.7f, -15.0f), Vector3(-15.0f, 0.7f, -15.0f)
        };
        for (const auto& hpos : hazards) {
            Material* hMat = hdHazard_ ? hdHazard_ : metalMaterial_;
            block(hpos, Vector3(1.4f, 1.4f, 1.4f), hMat, true);
            block(hpos + Vector3(0.0f, 0.78f, 0.0f), Vector3(1.52f, 0.14f, 1.52f), neonGold.Get(), false);
        }

        // ------------------------- кольцо укрытий -----------------------------
        // Четыре длинных бетонных блока в 24 м от центра (разрывают линии огня)
        block(Vector3(0, 1.2f,  24.0f), Vector3(16.0f, 2.4f, 1.4f), metalMaterial_);
        block(Vector3(0, 1.2f, -24.0f), Vector3(16.0f, 2.4f, 1.4f), metalMaterial_);
        block(Vector3( 24.0f, 1.2f, 0), Vector3(1.4f, 2.4f, 16.0f), metalMaterial_);
        block(Vector3(-24.0f, 1.2f, 0), Vector3(1.4f, 2.4f, 16.0f), metalMaterial_);

        // Угловые бункеры (Г-образные стены) — дальние «точки» для перестрелок.
        // Позиция масштабируется вместе с большой ареной, чтобы внешний пояс не пустовал.
        const float bunkerOffset = half * 0.58f;
        const Vector3 bunkers[] = { Vector3(bunkerOffset, 0, bunkerOffset), Vector3(-bunkerOffset, 0, bunkerOffset),
                                    Vector3(bunkerOffset, 0, -bunkerOffset), Vector3(-bunkerOffset, 0, -bunkerOffset) };
        for (const auto& bpos : bunkers) {
            float sx = (bpos.x_ > 0) ? 1.0f : -1.0f;
            float sz = (bpos.z_ > 0) ? 1.0f : -1.0f;
            block(Vector3(bpos.x_, 1.4f, bpos.z_), Vector3(10.0f, 2.8f, 1.2f), stoneMaterial_);
            block(Vector3(bpos.x_ + sx * 4.4f, 1.4f, bpos.z_ + sz * 4.4f), Vector3(1.2f, 2.8f, 10.0f), stoneMaterial_);
        }

        // Бочки по кольцу r=32 (между укрытиями) — металл + светящийся обод
        for (int i = 0; i < 8; ++i) {
            float ang = (float)i * 45.0f + 22.5f;
            float rad = ang * 0.0174533f;
            Vector3 bp(cosf(rad) * 32.0f, 0.8f, sinf(rad) * 32.0f);
            Node* barrel = scene_->CreateChild("Barrel");
            barrel->SetPosition(bp);
            barrel->SetScale(Vector3(1.0f, 1.6f, 1.0f));
            StaticModel* bm = barrel->CreateComponent<StaticModel>();
            bm->SetModel(cylModel_ ? cylModel_ : boxModel_);
            bm->SetMaterial(metalMaterial_);
            bm->SetCastShadows(true);
            block(bp + Vector3(0, 0.78f, 0), Vector3(0.86f, 0.10f, 0.86f),
                  (i % 2) ? neonPink.Get() : neonCyan.Get(), false);
            AddSphereCollider(bp, 0.55f);
        }

        // Ящики-штабеля между укрытиями
        const Vector3 crates[] = {
            Vector3(38, 0, 14), Vector3(38, 0, -14), Vector3(-38, 0, 14), Vector3(-38, 0, -14),
            Vector3(14, 0, 38), Vector3(14, 0, -38), Vector3(-14, 0, 38), Vector3(-14, 0, -38)
        };
        int crateIdx = 0;
        for (const auto& cpos : crates) {
            block(cpos + Vector3(0, 0.8f, 0), Vector3(1.6f, 1.6f, 1.6f), hdCrate_ ? hdCrate_ : stoneMaterial_);
            if (crateIdx % 2 == 0) // второй ящик сверху — «пирамидка»
                block(cpos + Vector3(0.3f, 2.3f, 0.2f), Vector3(1.2f, 1.2f, 1.2f), hdCrate_ ? hdCrate_ : stoneMaterial_);
            ++crateIdx;
        }

        (void)half;
    }

    // Структуры декора: технический балкон на стене, трубы, голограмма, площадки спавна
    void CreateStructures() {
        SharedPtr<Material> neonCyan = MakeTinted(nullptr, nullptr, Color(40, 220, 255));
        SharedPtr<Material> neonPink = MakeTinted(nullptr, nullptr, Color(255, 70, 140));

        auto box = [this](Node* parent, const Vector3& pos, const Vector3& size, Material* mat) {
            Node* n = parent ? parent->CreateChild("Part") : scene_->CreateChild("Part");
            n->SetPosition(pos);
            n->SetScale(size);
            StaticModel* sm = n->CreateComponent<StaticModel>();
            sm->SetModel(boxModel_);
            sm->SetMaterial(mat ? mat : fallbackMat_);
            sm->SetCastShadows(false);
            return n;
        };

        // ── Батчинг статики арены ────────────────────────────────────────────
        // Балкон — это 14 сегментов по 6 боксов: 84 отдельные ноды, у каждой
        // своя матрица, свой draw call и своя проверка в октодереве. Пиксели
        // здесь ни при чём: кадр держат именно мелкие вызовы, особенно на
        // встроенной графике. Собираем их в несколько мешей по материалу —
        // силуэт, размеры и текстуры те же (UV в метрах, HdKit).
        struct StaticBatch {
            Material* mat = nullptr;
            Hd::Mesh mesh;
        };
        Vector<StaticBatch> batches;
        auto batchBox = [&](const Vector3& pos, const Vector3& size, Material* mat) {
            if (!mat) mat = fallbackMat_;
            for (i32 i = 0; i < batches.Size(); ++i) {
                if (batches[i].mat == mat) {
                    Hd::AddBox(batches[i].mesh, pos.x_, pos.y_, pos.z_,
                               size.x_, size.y_, size.z_, 0.0f, 1.8f);
                    return;
                }
            }
            StaticBatch sb;
            sb.mat = mat;
            Hd::AddBox(sb.mesh, pos.x_, pos.y_, pos.z_, size.x_, size.y_, size.z_, 0.0f, 1.8f);
            batches.Push(sb);
        };
        auto flushBatches = [&](const char* name) {
            for (i32 i = 0; i < batches.Size(); ++i) {
                if (batches[i].mesh.Empty()) continue;
                Node* n = scene_->CreateChild(name);
                CustomGeometry* cg = n->CreateComponent<CustomGeometry>();
                cg->BeginGeometry(0, TRIANGLE_LIST);
                for (const Hd::Vertex& v : batches[i].mesh.verts) {
                    cg->DefineVertex(Vector3(v.x, v.y, v.z));
                    cg->DefineNormal(Vector3(v.nx, v.ny, v.nz));
                    cg->DefineTexCoord(Vector2(v.u, v.v));
                    cg->DefineTangent(Vector4(v.tx, v.ty, v.tz, v.tw));
                    cg->DefineColor(Color::WHITE);
                }
                cg->Commit();
                cg->SetMaterial(batches[i].mat);
                cg->SetCastShadows(false);
                decoNodes_.Push(SharedPtr<Node>(n));
            }
            batches.Clear();
        };

        const float half = GameConstants::ARENA_SIZE * GameConstants::TILE_SIZE / 2.0f;

        // --- Технический балкон вдоль северной стены (высота 4.5 м) ---
        // Балкон теперь действительно проходит по дальней стене 256-метровой карты.
        // Координаты сразу мировые: узел балкона больше не нужен — его роль
        // играет общий меш. Z = -half + 6 для всех сегментов.
        const float catZ = -half + 6.0f;
        const int catSegments = 14;
        const float catStep = (half * 2.0f - 14.0f) / (float)(catSegments - 1);
        for (int i = 0; i < catSegments; ++i) {
            float x = -half + 7.0f + (float)i * catStep;
            batchBox(Vector3(x, 4.5f, catZ), Vector3(catStep + 0.4f, 0.3f, 6.0f), hdPanel_ ? hdPanel_ : metalMaterial_);
            // перила
            batchBox(Vector3(x, 5.5f, catZ + 2.9f), Vector3(catStep + 0.4f, 0.1f, 0.1f), metalMaterial_);
            batchBox(Vector3(x, 5.5f, catZ - 2.9f), Vector3(catStep + 0.4f, 0.1f, 0.1f), metalMaterial_);
            // стойки перил
            for (int p = -1; p <= 1; ++p)
                batchBox(Vector3(x + (float)p * (catStep * 0.42f), 5.0f, catZ + 2.9f),
                         Vector3(0.1f, 1.0f, 0.1f), metalMaterial_);
            // подсветка под балконом
            batchBox(Vector3(x, 4.3f, catZ + 2.9f), Vector3(catStep - 2.0f, 0.05f, 0.12f),
                     (i % 2) ? neonCyan.Get() : neonPink.Get());
        }

        // --- Трубы по стенам: три уровня, два цвета + жёлтые вентили 2.5 ---
        SharedPtr<Material> neonGold = MakeHDRGlow(Color(2.1f, 1.65f, 0.25f, 1.0f));
        const float wallX[] = { -half + 2.0f, half - 2.0f };
        for (float wx : wallX) {
            for (int lvl = 0; lvl < 3; ++lvl) {
                float py = 2.0f + (float)lvl * 1.2f;
                Node* pipe = scene_->CreateChild("Pipe");
                pipe->SetPosition(Vector3(wx, py, 0));
                pipe->SetScale(Vector3(0.35f, half - 4.0f, 0.35f));
                // цилиндр по умолчанию вертикальный: кладём на бок
                pipe->SetRotation(Quaternion(90.0f, Vector3(1, 0, 0)));
                StaticModel* pm = pipe->CreateComponent<StaticModel>();
                pm->SetModel(cylModel_ ? cylModel_ : boxModel_);
                pm->SetMaterial((lvl % 2) ? metalMaterial_ : (hdPanel_ ? hdPanel_ : metalMaterial_));
                pm->SetCastShadows(false);
            }
            for (int vz = -24; vz <= 24; vz += 24) {
                box(nullptr, Vector3(wx + (wx > 0 ? -0.35f : 0.35f), 3.2f, (float)vz),
                    Vector3(0.35f, 0.65f, 0.65f), hdHazard_ ? hdHazard_ : neonGold.Get());
            }
        }

        // --- Две неоновые арки-ворота на северном/южном подходах (z = ±40) ---
        for (int s = -1; s <= 1; s += 2) {
            float gz = (float)s * 40.0f;
            Material* archCol = (s < 0) ? neonCyan.Get() : neonPink.Get();
            batchBox(Vector3(-5.2f, 3.0f, gz), Vector3(0.95f, 6.0f, 0.95f), hdPanel_ ? hdPanel_ : metalMaterial_);
            batchBox(Vector3( 5.2f, 3.0f, gz), Vector3(0.95f, 6.0f, 0.95f), hdPanel_ ? hdPanel_ : metalMaterial_);
            AddBoxCollider(Vector3(-5.2f, 3.0f, gz), Vector3(0.5f, 3.0f, 0.5f));
            AddBoxCollider(Vector3( 5.2f, 3.0f, gz), Vector3(0.5f, 3.0f, 0.5f));
            batchBox(Vector3(0.0f, 6.2f, gz), Vector3(11.6f, 0.72f, 1.05f), hdPanel_ ? hdPanel_ : metalMaterial_);
            batchBox(Vector3(0.0f, 5.75f, gz), Vector3(10.6f, 0.16f, 1.18f), archCol);
            // Антенные маяки сверху
            batchBox(Vector3(-5.2f, 6.9f, gz), Vector3(0.24f, 1.1f, 0.24f), neonGold.Get());
            batchBox(Vector3( 5.2f, 6.9f, gz), Vector3(0.24f, 1.1f, 0.24f), neonGold.Get());
        }

        // --- Голограмма над центром: ядро + 3 вращающихся кольца ---
        Node* holo = scene_->CreateChild("Holo");
        holo->SetPosition(Vector3(0, 7.5f, 0));
        {
            Node* core = holo->CreateChild("Core");
            core->SetScale(Vector3::ONE * 1.6f);
            StaticModel* cm = core->CreateComponent<StaticModel>();
            cm->SetModel(sphereModel_ ? sphereModel_ : boxModel_);
            cm->SetMaterial(neonCyan.Get());
            cm->SetCastShadows(false);
            AnimatedDeco d; d.node_ = SharedPtr<Node>(core); d.pos_ = Vector3(0, 7.5f, 0);
            d.spin_ = 35.0f; d.bobAmp_ = 0.25f; d.bobSpeed_ = 1.2f; d.phase_ = 0.0f;
            animatedDeco_.Push(d);
        }
        for (int ring = 0; ring < 3; ++ring) {
            Node* rn = holo->CreateChild("Ring");
            float radius = 2.6f + (float)ring * 1.1f;
            rn->SetRotation(Quaternion((float)ring * 35.0f, Vector3(1, 0, 0)));
            {
                // Сплошное кольцо одним мешем вместо восьми боксов.
                Hd::Mesh hoop;
                Hd::AddRing(hoop, 0.0f, 0.0f, 0.0f, radius, 0.10f, 0.10f, 48, 0.5f);
                CustomGeometry* rg = rn->CreateComponent<CustomGeometry>();
                rg->BeginGeometry(0, TRIANGLE_LIST);
                for (const Hd::Vertex& v : hoop.verts) {
                    rg->DefineVertex(Vector3(v.x, v.y, v.z));
                    rg->DefineNormal(Vector3(v.nx, v.ny, v.nz));
                    rg->DefineTexCoord(Vector2(v.u, v.v));
                    rg->DefineTangent(Vector4(v.tx, v.ty, v.tz, v.tw));
                    rg->DefineColor(Color::WHITE);
                }
                rg->Commit();
                rg->SetMaterial((ring % 2) ? neonPink.Get() : neonCyan.Get());
                rg->SetCastShadows(false);
            }
            AnimatedDeco d; d.node_ = SharedPtr<Node>(rn); d.pos_ = Vector3(0, 7.5f, 0);
            d.spin_ = (ring % 2) ? -22.0f : 28.0f; d.bobAmp_ = 0.0f; d.bobSpeed_ = 1.0f; d.phase_ = (float)ring;
            animatedDeco_.Push(d);
        }

        // --- Опоры под мишени тира (иначе они висят в воздухе после сноса старых колонн) ---
        const float tOff = GameConstants::ARENA_SIZE * GameConstants::TILE_SIZE / 2.0f * 0.6f;
        const Vector3 towers[4] = { Vector3(tOff, 0, tOff), Vector3(-tOff, 0, tOff),
                                    Vector3(tOff, 0, -tOff), Vector3(-tOff, 0, -tOff) };
        for (int i = 0; i < 4; ++i) {
            batchBox(towers[i] + Vector3(0, 1.5f, 0), Vector3(1.4f, 3.0f, 1.4f),
                     hdPanel_ ? hdPanel_ : metalMaterial_);
            batchBox(towers[i] + Vector3(0, 3.05f, 0), Vector3(1.8f, 0.12f, 1.8f), metalMaterial_);
            AddBoxCollider(towers[i] + Vector3(0, 1.5f, 0), Vector3(0.7f, 1.5f, 0.7f));
        }
        // Постамент под центральную мишень
        box(nullptr, Vector3(0, 1.5f, -15.0f), Vector3(0.9f, 3.0f, 0.9f), metalMaterial_);
        AddBoxCollider(Vector3(0, 1.5f, -15.0f), Vector3(0.45f, 1.5f, 0.45f));

        // Выгрузка арены: вместо ~110 статических нод — несколько мешей.
        flushBatches("ArenaStaticBatch");

        // --- Площадки спавна: светящиеся диски по диагоналям ---
        for (int i = 0; i < 4; ++i) {
            float ang = 45.0f + (float)i * 90.0f;
            float rad = ang * 0.0174533f;
            Vector3 p(cosf(rad) * (half * 0.72f), 0.06f, sinf(rad) * (half * 0.72f));
            Node* pad = scene_->CreateChild("SpawnPad");
            pad->SetPosition(p);
            pad->SetScale(Vector3(4.0f, 0.06f, 4.0f));
            StaticModel* pm = pad->CreateComponent<StaticModel>();
            pm->SetModel(cylModel_ ? cylModel_ : boxModel_);
            pm->SetMaterial((i % 2) ? neonPink.Get() : neonCyan.Get());
            pm->SetCastShadows(false);
            AnimatedDeco d; d.node_ = SharedPtr<Node>(pad); d.pos_ = p;
            d.spin_ = 12.0f; d.bobAmp_ = 0.0f; d.bobSpeed_ = 1.0f; d.phase_ = (float)i;
            animatedDeco_.Push(d);
        }

        // --- 3D Деревянная «БАНЬКА СМОТРЯЩЕГО» на арене ([P] — вход в симулятор парной!) ---
        {
            SharedPtr<Material> warmGlow = MakeHDRGlow(Color(2.4f, 1.35f, 0.35f, 1.0f));
            SharedPtr<Material> frostWin = MakeHDRGlow(Color(0.85f, 1.45f, 1.95f, 1.0f));
            Material* logMat     = hdBanyaLog_    ? hdBanyaLog_    : (hdCrate_ ? hdCrate_ : fallbackMat_);
            Material* plankMat   = hdBanyaPlank_  ? hdBanyaPlank_  : logMat;
            Material* stoneBMat  = hdBanyaStone_  ? hdBanyaStone_  : (hdStone_ ? hdStone_ : fallbackMat_);
            Material* copperMat  = hdBanyaCopper_ ? hdBanyaCopper_ : (hdMetal_ ? hdMetal_ : metalMaterial_);
            Material* birchMat   = hdBanyaBirch_  ? hdBanyaBirch_  : plankMat;
            Material* roosterMat = hdBanyaRooster_ ? hdBanyaRooster_ : (hdFeather_ ? hdFeather_ : logMat);
            SharedPtr<Material> towelMat  = MakePBR(Color(246, 240, 224), 0.85f, 0.0f);
            SharedPtr<Material> combMat   = MakePBR(Color(225, 48, 36), 0.38f, 0.0f);
            SharedPtr<Material> beakMat   = MakePBR(Color(250, 178, 38), 0.30f, 0.0f);
            SharedPtr<Material> darkIron  = MakePBR(Color(42, 44, 48), 0.45f, 0.88f);
            Vector3 bp(-28.0f, 0.0f, -34.0f);
            Node* banya = scene_->CreateChild("BanyaCabin");
            banya->SetPosition(bp);

            auto cabinPart = [&](const Vector3& pos, const Vector3& scale, Model* m, Material* mat,
                                 const Quaternion& rot = Quaternion::IDENTITY, bool castShadow = true) -> Node* {
                Node* pn = banya->CreateChild("BanyaPart");
                pn->SetPosition(pos);
                pn->SetRotation(rot);
                pn->SetScale(scale);
                StaticModel* sm = pn->CreateComponent<StaticModel>();
                sm->SetModel(m ? m : boxModel_);
                sm->SetMaterial(mat ? mat : fallbackMat_);
                sm->SetCastShadows(castShadow);
                return pn;
            };

            // Каменный цоколь из габбро-диабаза (BanyaStone 4K PBR)
            cabinPart(Vector3(0.0f, 0.16f, 0.0f), Vector3(7.1f, 0.32f, 6.1f), boxModel_, stoneBMat);
            // Внутренний тёмный каркас стен (закрывает просветы между брёвнами)
            cabinPart(Vector3(0.0f, 1.85f, 0.0f), Vector3(6.45f, 3.10f, 5.45f), boxModel_, plankMat);
            // 7 настоящих венцов оцилиндрованных брёвен (BanyaLog 4K PBR) с перерубами по углам
            for (int r = 0; r < 7; ++r) {
                float ry = 0.52f + (float)r * 0.43f;
                // Фронт и тыл (горизонтальный цилиндр вдоль X)
                cabinPart(Vector3(0.0f, ry,  2.76f), Vector3(0.46f, 7.25f, 0.46f), cylModel_, logMat, Quaternion(0.0f, 0.0f, 90.0f));
                cabinPart(Vector3(0.0f, ry, -2.76f), Vector3(0.46f, 7.25f, 0.46f), cylModel_, logMat, Quaternion(0.0f, 0.0f, 90.0f));
                // Бока (горизонтальный цилиндр вдоль Z, со сдвигом на полвенца)
                cabinPart(Vector3( 3.26f, ry + 0.21f, 0.0f), Vector3(0.46f, 6.25f, 0.46f), cylModel_, logMat, Quaternion(90.0f, 0.0f, 0.0f));
                cabinPart(Vector3(-3.26f, ry + 0.21f, 0.0f), Vector3(0.46f, 6.25f, 0.46f), cylModel_, logMat, Quaternion(90.0f, 0.0f, 0.0f));
            }
            // Двускатная тесовая крыша (BanyaPlank 4K PBR) + конёк + фронтоны
            cabinPart(Vector3(-1.95f, 4.18f, 0.0f), Vector3(4.55f, 0.22f, 6.55f), boxModel_, plankMat, Quaternion(0.0f, 0.0f,  26.0f));
            cabinPart(Vector3( 1.95f, 4.18f, 0.0f), Vector3(4.55f, 0.22f, 6.55f), boxModel_, plankMat, Quaternion(0.0f, 0.0f, -26.0f));
            cabinPart(Vector3( 0.0f,  5.08f, 0.0f), Vector3(0.36f, 6.70f, 0.36f), cylModel_, logMat,   Quaternion(90.0f, 0.0f, 0.0f));
            cabinPart(Vector3( 0.0f,  4.05f, 2.75f), Vector3(3.4f, 1.3f, 0.32f), boxModel_, plankMat);
            cabinPart(Vector3( 0.0f,  4.05f,-2.75f), Vector3(3.4f, 1.3f, 0.32f), boxModel_, plankMat);

            // Крыльцо из распаренных досок + резные столбы + навес
            cabinPart(Vector3(0.0f, 0.14f, 3.72f), Vector3(3.8f, 0.28f, 1.85f), boxModel_, plankMat);
            cabinPart(Vector3(-1.55f, 1.55f, 4.35f), Vector3(0.22f, 2.65f, 0.22f), cylModel_, logMat);
            cabinPart(Vector3( 1.55f, 1.55f, 4.35f), Vector3(0.22f, 2.65f, 0.22f), cylModel_, logMat);
            cabinPart(Vector3( 0.0f,  2.88f, 3.82f), Vector3(3.9f, 0.18f, 1.75f), boxModel_, plankMat, Quaternion(12.0f, 0.0f, 0.0f));

            // Дубовая дверь с медной ручкой и тёплым предбанниковым свечением
            cabinPart(Vector3(-0.35f, 1.28f, 2.95f), Vector3(1.38f, 2.18f, 0.14f), boxModel_, plankMat);
            cabinPart(Vector3(-0.35f, 1.28f, 2.89f), Vector3(1.52f, 2.32f, 0.08f), boxModel_, warmGlow.Get(), Quaternion::IDENTITY, false);
            cabinPart(Vector3( 0.18f, 1.25f, 3.06f), Vector3(0.14f, 0.26f, 0.10f), sphereModel_, copperMat);
            // Морозное окно с деревянным переплётом
            cabinPart(Vector3( 2.05f, 2.05f, 2.95f), Vector3(1.16f, 0.96f, 0.10f), boxModel_, frostWin.Get(), Quaternion::IDENTITY, false);
            cabinPart(Vector3( 2.05f, 2.05f, 3.01f), Vector3(1.26f, 0.08f, 0.08f), boxModel_, logMat);
            cabinPart(Vector3( 2.05f, 2.05f, 3.01f), Vector3(0.08f, 1.04f, 0.08f), boxModel_, logMat);

            // Дубовая шайка с медными обручами + берёзовый веник у входа
            cabinPart(Vector3(-1.32f, 0.56f, 3.75f), Vector3(0.68f, 0.54f, 0.68f), cylModel_, plankMat);
            cabinPart(Vector3(-1.32f, 0.72f, 3.75f), Vector3(0.71f, 0.06f, 0.71f), cylModel_, copperMat);
            cabinPart(Vector3(-1.32f, 0.42f, 3.75f), Vector3(0.71f, 0.06f, 0.71f), cylModel_, copperMat);
            cabinPart(Vector3(-0.82f, 1.32f, 3.08f), Vector3(0.36f, 0.56f, 0.18f), coneModel_, birchMat, Quaternion(170.0f, 0.0f, 15.0f));

            // Деревянная лавочка и детализированный 3D-Кочет Смотрящего на крыльце (BanyaRooster 4K PBR)
            cabinPart(Vector3(2.25f, 0.42f, 3.55f), Vector3(1.85f, 0.20f, 0.85f), boxModel_, plankMat);
            cabinPart(Vector3(2.25f, 1.04f, 3.55f), Vector3(0.86f, 0.82f, 0.96f), sphereModel_, roosterMat);
            cabinPart(Vector3(2.25f, 0.84f, 3.55f), Vector3(0.90f, 0.36f, 0.92f), cylModel_,    towelMat.Get());
            cabinPart(Vector3(2.74f, 1.02f, 3.55f), Vector3(0.24f, 0.54f, 0.46f), sphereModel_, roosterMat, Quaternion(0, 0, -18));
            cabinPart(Vector3(1.76f, 1.02f, 3.55f), Vector3(0.24f, 0.54f, 0.46f), sphereModel_, roosterMat, Quaternion(0, 0,  18));
            cabinPart(Vector3(2.25f, 1.24f, 3.05f), Vector3(0.36f, 0.52f, 0.48f), coneModel_,   roosterMat, Quaternion(-55, 0, 0));
            cabinPart(Vector3(2.25f, 1.58f, 3.84f), Vector3(0.48f, 0.46f, 0.48f), sphereModel_, roosterMat);
            cabinPart(Vector3(2.25f, 1.92f, 3.86f), Vector3(0.12f, 0.22f, 0.30f), boxModel_,    combMat.Get());
            cabinPart(Vector3(2.25f, 1.54f, 4.16f), Vector3(0.11f, 0.09f, 0.22f), coneModel_,   beakMat.Get(), Quaternion(90, 0, 0));
            cabinPart(Vector3(2.12f, 1.66f, 4.02f), Vector3(0.06f, 0.06f, 0.06f), sphereModel_, darkIron.Get());
            cabinPart(Vector3(2.38f, 1.66f, 4.02f), Vector3(0.06f, 0.06f, 0.06f), sphereModel_, darkIron.Get());

            // Печная каменная труба с медным зонтиком и живым дымом
            cabinPart(Vector3(-2.1f, 5.15f, -1.2f), Vector3(0.62f, 2.35f, 0.62f), cylModel_, stoneBMat);
            cabinPart(Vector3(-2.1f, 6.45f, -1.2f), Vector3(0.95f, 0.26f, 0.95f), coneModel_, copperMat);
            if (smokeEffect_) {
                Node* chimSmoke = banya->CreateChild("BanyaChimneySmoke");
                chimSmoke->SetPosition(Vector3(-2.1f, 6.55f, -1.2f));
                ParticleEmitter* cpe = chimSmoke->CreateComponent<ParticleEmitter>();
                cpe->SetEffect(smokeEffect_);
            }
            // Тёплый оранжевый свет из предбанника
            Node* lNode = banya->CreateChild("BanyaWarmLight");
            lNode->SetPosition(Vector3(0.0f, 2.2f, 4.1f));
            Light* bLight = lNode->CreateComponent<Light>();
            bLight->SetLightType(LIGHT_POINT);
            bLight->SetColor(Color(1.0f, 0.64f, 0.24f));
            bLight->SetRange(15.0f);
            bLight->SetBrightness((gfxQualityIdx_ >= 2) ? 5.0f : 1.3f);
            // Коллайдер сруба для физики и грэппл-крюка
            AddBoxCollider(bp + Vector3(0.0f, 1.9f, 0.0f), Vector3(3.4f, 1.9f, 2.9f));
            banyaDoorPos_ = bp + Vector3(0.0f, 0.0f, 3.8f);
        }
    }

    // Вращение/покачивание декора + пульсация неонового света
    void UpdateAnimatedDecor(float dt) {
        for (unsigned i = 0; i < (unsigned)animatedDeco_.Size(); ++i) {
            AnimatedDeco& d = animatedDeco_[i];
            Node* n = d.node_.Get();
            if (!n) continue;
            n->SetRotation(n->GetRotation() * Quaternion(d.spin_ * dt, Vector3(0, 1, 0)));
            if (d.bobAmp_ > 0.0f)
                n->SetPosition(Vector3(d.pos_.x_, d.pos_.y_ + sinf(timeAcc_ * d.bobSpeed_ + d.phase_) * d.bobAmp_, d.pos_.z_));
        }
        // Пульсация двух неоновых источников — арена «дышит» (с учётом масштаба PBR)
        float pbrMult = (gfxQualityIdx_ >= 2) ? 6.8f : 1.0f;
        float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf(timeAcc_ * 1.6f));
        if (neonLightA_) neonLightA_->SetBrightness(1.35f * pbrMult * pulse);
        if (neonLightB_) neonLightB_->SetBrightness(1.25f * pbrMult * (1.0f - 0.55f * pulse));
    }

    void CreateRamp(const Vector3& position, const Vector3& direction) {
        Node* rampNode = scene_->CreateChild("Ramp");
        rampNode->SetPosition(position);
        rampNode->SetScale(Vector3(4.0f, 1.0f, 8.0f));
        rampNode->SetRotation(Quaternion(direction.z_ * 30.0f, 0.0f, 0.0f));
        
        StaticModel* model = rampNode->CreateComponent<StaticModel>();
        model->SetModel(boxModel_);
        model->SetMaterial(metalMaterial_);
        
        AddBoxCollider(position + Vector3(0, 1.2f, direction.z_*1.2f), Vector3(2.0f, 1.8f, 4.0f)); // Lite-аппроксимация пандуса
    }
    
    void CreateTargets() {
        // Создаем мишени в различных местах арены
        
        float arenaSize = GameConstants::ARENA_SIZE * GameConstants::TILE_SIZE / 2.0f;
        
        // Мишени на стенах
        Vector3 wallPositions[] = {
            Vector3(0, 2.0f, -arenaSize + 1.0f),      // Север
            Vector3(0, 2.0f, arenaSize - 1.0f),       // Юг
            Vector3(-arenaSize + 1.0f, 2.0f, 0),      // Запад
            Vector3(arenaSize - 1.0f, 2.0f, 0),       // Восток
        };
        
        for (int i = 0; i < 4; ++i) {
            CreateTarget(wallPositions[i], Vector3(0, 0, i % 2 == 0 ? 1 : -1));
        }
        
        // Мишени на колоннах
        float offset = arenaSize * 0.6f;
        Vector3 columnPositions[] = {
            Vector3(offset, 3.0f, offset),
            Vector3(-offset, 3.0f, offset),
            Vector3(offset, 3.0f, -offset),
            Vector3(-offset, 3.0f, -offset)
        };
        
        for (int i = 0; i < 4; ++i) {
            CreateTarget(columnPositions[i], Vector3(0, -1, 0));
        }
        
        // Движущиеся мишени
        Vector3 movingPositions[] = {
            Vector3(5.0f, 1.5f, 5.0f),
            Vector3(-5.0f, 1.5f, -5.0f),
            Vector3(10.0f, 1.5f, -10.0f),
            Vector3(-10.0f, 1.5f, 10.0f)
        };
        
        for (int i = 0; i < 4; ++i) {
            CreateMovingTarget(movingPositions[i]);
        }
        
        // Главная тестовая мишень в центре
        Node* bossTargetNode = scene_->CreateChild("BossTarget");
        bossTargetNode->SetPosition(Vector3(0, 3.0f, -15.0f));
        bossTargetNode->SetScale(Vector3(2.0f, 2.0f, 0.2f));
        
        StaticModel* bossModel = bossTargetNode->CreateComponent<StaticModel>();
        bossModel->SetModel(boxModel_);
        bossModel->SetMaterial(targetMaterial_);
        
        // Физика для босс-мишени: Lite-коллайдер (Collision::TARGET, ptr = узел)
        TargetData bossData;
        bossData.node_ = bossTargetNode;
        bossData.colliderIdx_ = AddBoxCollider(bossTargetNode->GetPosition(), Vector3(2.0f, 2.0f, 0.2f), Collision::TARGET, bossTargetNode);
        bossData.health_ = GameConstants::TARGET_HEALTH * 3.0f;
        bossData.isActive_ = true;
        bossData.scoreValue_ = 500;
        targets_.Push(bossData);
        
        URHO3D_LOGINFO("Created " + String(targets_.Size()) + " targets");
    }
    
    Node* CreateTarget(const Vector3& position, const Vector3& normal) {
        Node* targetNode = scene_->CreateChild("Target");
        targetNode->SetPosition(position);
        targetNode->SetScale(Vector3(1.0f, 1.0f, 0.1f));
        
        // Поворачиваем мишень в направлении нормали
        if (normal.x_ != 0 || normal.z_ != 0) {
            targetNode->LookAt(position + normal);
        }
        
        StaticModel* model = targetNode->CreateComponent<StaticModel>();
        model->SetModel(boxModel_);
        model->SetMaterial(targetMaterial_);
        
        // Физика: Lite-коллайдер мишени
        TargetData data;
        data.node_ = targetNode;
        data.colliderIdx_ = AddBoxCollider(position, Vector3(0.6f, 0.6f, 0.2f), Collision::TARGET, targetNode);
        data.health_ = GameConstants::TARGET_HEALTH;
        data.isActive_ = true;
        data.scoreValue_ = 100;
        targets_.Push(data);
        return targetNode;
    }
    
    void CreateMovingTarget(const Vector3& startPosition) {
        Node* targetNode = scene_->CreateChild("MovingTarget");
        targetNode->SetPosition(startPosition);
        targetNode->SetScale(Vector3(0.8f, 0.8f, 0.8f));
        
        StaticModel* model = targetNode->CreateComponent<StaticModel>();
        model->SetModel(sphereModel_ ? sphereModel_ : boxModel_);
        model->SetMaterial(targetMaterial_);
        
        // Физика для движущейся мишени: Lite-сфера + интеграция в UpdateMovingTargetsLite
        MovingTargetLite mt;
        mt.node_ = targetNode;
        mt.vel_ = Vector3((float)(RandMod(5) - 2), 0, (float)(RandMod(5) - 2));
        mt.colliderIdx_ = AddSphereCollider(startPosition, 0.5f, Collision::MOVING_TARGET, targetNode);
        movingTargetsLite_.Push(mt);

        TargetData data;
        data.node_ = targetNode;
        data.colliderIdx_ = mt.colliderIdx_;
        data.health_ = GameConstants::TARGET_HEALTH * 1.5f;
        data.isActive_ = true;
        data.scoreValue_ = 150;
        targets_.Push(data);
    }
    
    void SyncPbrLightScale() {
        // Шейдер PBRLitSolid.glsl делит прямой свет на M_PI*M_PI (~9.87),
        // тогда как классический Blinn-Phong на низком/среднем пресете не делит.
        // Плюс 4 атмосферных пресета [F8]: Закат / Кибер-Полночь / Кровавое Затмение / Арктика!
        static const Color kSunCol[4]  = { Color(1.00f,0.86f,0.68f), Color(0.32f,0.58f,1.00f), Color(1.00f,0.28f,0.20f), Color(0.82f,0.94f,1.00f) };
        static const Color kMoonCol[4] = { Color(0.42f,0.56f,0.92f), Color(0.88f,0.22f,0.95f), Color(0.55f,0.12f,0.32f), Color(0.45f,0.78f,1.00f) };
        static const Color kAmbCol[4]  = { Color(0.24f,0.28f,0.38f), Color(0.11f,0.16f,0.30f), Color(0.26f,0.10f,0.14f), Color(0.28f,0.34f,0.44f) };
        static const Color kFogCol[4]  = { Color(0.14f,0.12f,0.22f), Color(0.04f,0.06f,0.15f), Color(0.20f,0.05f,0.08f), Color(0.20f,0.28f,0.38f) };
        static const float kSunMul[4]  = { 1.12f, 0.62f, 0.96f, 1.25f };

        int atm = Clamp(atmosphereIdx_, 0, 3);
        float pbr = (gfxQualityIdx_ >= 2) ? 7.6f : 1.0f;
        if (sunLight_) {
            sunLight_->SetColor(kSunCol[atm]);
            sunLight_->SetBrightness(kSunMul[atm] * pbr);
            sunLight_->SetCastShadows(gfxShadowIdx_ > 0);
        }
        if (moonLight_) {
            moonLight_->SetColor(kMoonCol[atm]);
            moonLight_->SetBrightness(0.40f * pbr);
        }
        if (spotLight_) spotLight_->SetBrightness(1.45f * pbr);
        for (unsigned i = 0; i < (unsigned)floodLights_.Size(); ++i)
            if (floodLights_[i]) floodLights_[i]->SetBrightness(0.95f * pbr);
        if (sceneZone_) {
            float iblAlpha = (gfxQualityIdx_ >= 2) ? 0.68f : 1.0f;
            Color ac = kAmbCol[atm];
            ac.a_ = iblAlpha;
            sceneZone_->SetAmbientColor(ac);
            sceneZone_->SetFogColor(kFogCol[atm]);
        }
    }

    void CycleAtmosphere() {
        static const char* kAtmNames[4] = {
            "ЗОЛОТОЙ ЗАКАТ 4K (Golden Hour)",
            "КИБЕРПАНК ПОЛНОЧЬ (Neon Midnight)",
            "КРОВАВОЕ ЗАТМЕНИЕ (Crimson Eclipse)",
            "АРКТИЧЕСКИЙ РАССВЕТ (Cryo Dawn)"
        };
        atmosphereIdx_ = (atmosphereIdx_ + 1) % 4;
        SyncPbrLightScale();
        PlayUISound();
        ShowMessage(String("Атмосфера 4K [F8]: ") + kAtmNames[atmosphereIdx_]);
        MarkSettingsDirty();
    }

    // Единая настройка теней солнца. Вызывается из CreateLighting() и при смене
    // пресета графики — раньше bias жил только в одном месте, а карта теней
    // меняла разрешение в другом, из-за чего рябь возвращалась на 4K-пресете.
    void ConfigureSunShadows() {
        if (!sunLight_) return;

        sunLight_->SetCastShadows(gfxShadowIdx_ > 0);
        sunLight_->SetShadowCascade(CascadeParameters(GameConstants::SHADOW_SPLITS[0],
                                                      GameConstants::SHADOW_SPLITS[1],
                                                      GameConstants::SHADOW_SPLITS[2],
                                                      GameConstants::SHADOW_SPLITS[3],
                                                      GameConstants::SHADOW_FADE_START));
        // FIX: чёрные полосы — это shadow acne. Bias поднимали дважды (2.5.3, 2.5.4),
        // но лечили симптом: константное смещение лишь сдвигает артефакт. Правильный
        // фикс — normal offset (третий аргумент BiasParameters, в Urho3D 1.9.0 он есть):
        // сэмпл глубины сдвигается по нормали поверхности, поэтому наклонные грани
        // перестают затенять сами себя. Дополнительно сузили дальний каскад до 165 м.
        sunLight_->SetShadowBias(BiasParameters(GameConstants::SHADOW_BIAS_CONSTANT,
                                                GameConstants::SHADOW_BIAS_SLOPE,
                                                GameConstants::SHADOW_NORMAL_OFFSET));
        sunLight_->SetShadowIntensity(0.18f);
        // Focus: включаем фокусировку на видимой части сцены + квантование размера
        // тени. Без него карта «дышит» при беге и полосы шевелятся на стенках.
        sunLight_->SetShadowFocus(FocusParameters(true, true, true, 0.5f, 3.0f));
    }

    void CreateLighting() {
        const float arenaSize = GameConstants::ARENA_SIZE * GameConstants::TILE_SIZE / 2.0f;
        floodLights_.Clear();

        // --- Ключевой 4K солнечный свет: «золотой час» (4 каскада теней 4K/8K PCF!) ---
        Node* sunNode = scene_->CreateChild("Sun");
        sunNode->SetPosition(Vector3(0, 30, 20));
        sunNode->SetDirection(Vector3(-0.58f, -0.50f, -0.52f).Normalized());
        sunLight_ = sunNode->CreateComponent<Light>();
        sunLight_->SetLightType(LIGHT_DIRECTIONAL);
        sunLight_->SetColor(Color(1.0f, 0.88f, 0.68f, 1.0f));
        sunLight_->SetSpecularIntensity(1.25f);
        ConfigureSunShadows();

        // --- Заполняющий небесно-сумеречный контровой свет ---
        Node* moonNode = scene_->CreateChild("MoonFill");
        moonNode->SetDirection(Vector3(0.6f, -0.35f, 0.55f).Normalized());
        moonLight_ = moonNode->CreateComponent<Light>();
        moonLight_->SetLightType(LIGHT_DIRECTIONAL);
        moonLight_->SetColor(Color(0.46f, 0.62f, 1.00f, 1.0f));
        moonLight_->SetSpecularIntensity(0.55f);
        moonLight_->SetCastShadows(false);

        // --- Кибер-прожектор над центральной голограммой ---
        Node* spotNode = scene_->CreateChild("PlatformSpot");
        spotNode->SetPosition(Vector3(0, 22, 0));
        spotNode->SetDirection(Vector3(0.0f, -1.0f, 0.0f));
        spotLight_ = spotNode->CreateComponent<Light>();
        spotLight_->SetLightType(LIGHT_SPOT);
        spotLight_->SetColor(Color(0.62f, 0.90f, 1.0f, 1.0f));
        spotLight_->SetRange(42.0f);
        spotLight_->SetFov(56.0f);
        spotLight_->SetRadius(1.2f);
        spotLight_->SetCastShadows(false);

        // --- Четыре угловых PBR Area-источника (SphereLight блики на обсидиановом полу!) ---
        const Vector3 floodPos[] = {
            Vector3( arenaSize * 0.55f, 9.0f,  arenaSize * 0.55f),
            Vector3(-arenaSize * 0.55f, 9.0f,  arenaSize * 0.55f),
            Vector3( arenaSize * 0.55f, 9.0f, -arenaSize * 0.55f),
            Vector3(-arenaSize * 0.55f, 9.0f, -arenaSize * 0.55f)
        };
        // Сколько угловых заливок оставить — решает класс железа (см. src/Feel.h).
        // В forward-рендере каждый источник это отдельный проход по экрану:
        // 4 заливки + 2 неона + спот = 7 проходов, и именно они «жрут» кадры на
        // встройке, а не геометрия. На iGPU оставляем 2 заливки — картинка
        // почти не меняется, потому что основной свет даёт солнце.
        const int floodCount = Feel::FloodLightsFor(gpuTier_);
        for (int i = 0; i < 4; ++i) {
            if (i >= floodCount) continue;
            Node* ln = scene_->CreateChild("Flood");
            ln->SetPosition(floodPos[i]);
            Light* l = ln->CreateComponent<Light>();
            l->SetLightType(LIGHT_POINT);
            l->SetColor(Color(1.0f, 0.86f, 0.68f, 1.0f));
            l->SetRange(30.0f);
            l->SetRadius(1.1f); // PBR SphereLight!
            l->SetCastShadows(false);
            floodLights_.Push(l);
        }

        // --- Две неоновые PBR TubeLight лампы по бокам площади ---
        const bool keepNeon = Feel::KeepNeonLights(gpuTier_);
        Node* neonA = scene_->CreateChild("NeonA");
        neonA->SetPosition(Vector3(-12.0f, 3.0f, 0.0f));
        neonLightA_ = neonA->CreateComponent<Light>();
        neonLightA_->SetLightType(LIGHT_POINT);
        neonLightA_->SetColor(Color(0.22f, 0.88f, 1.0f, 1.0f));
        neonLightA_->SetRange(24.0f);
        neonLightA_->SetRadius(0.45f);
        neonLightA_->SetLength(3.5f);
        neonLightA_->SetCastShadows(false);
        if (!keepNeon) neonLightA_->SetEnabled(false);   // бюджет встройки

        Node* neonB = scene_->CreateChild("NeonB");
        neonB->SetPosition(Vector3(12.0f, 3.0f, 0.0f));
        neonLightB_ = neonB->CreateComponent<Light>();
        neonLightB_->SetLightType(LIGHT_POINT);
        neonLightB_->SetColor(Color(1.0f, 0.32f, 0.68f, 1.0f));
        neonLightB_->SetRange(24.0f);
        neonLightB_->SetRadius(0.45f);
        neonLightB_->SetLength(3.5f);
        neonLightB_->SetCastShadows(false);
        if (!keepNeon) neonLightB_->SetEnabled(false);   // бюджет встройки

        SyncPbrLightScale();
    }

    // =========================================================================
    // Конфигурация 4K HDR Post-Process RenderPath:
    // ForwardHWDepth -> SSAO4K -> BloomHDR -> Cinema4K (ACES + CAS 4K) -> FXAA3
    // =========================================================================
    void ConfigureRenderPipeline(Viewport* vp) {
        if (!vp) return;
        auto* cache = GetSubsystem<ResourceCache>();

        if (XMLFile* hwDepth = cache->GetResource<XMLFile>("RenderPaths/ForwardHWDepth.xml")) {
            SharedPtr<RenderPath> rp(new RenderPath());
            if (rp->Load(hwDepth)) {
                vp->SetRenderPath(rp);
            }
        }
        renderPath_ = vp->GetRenderPath();
        if (!renderPath_) return;

        if (XMLFile* ssaoXml = cache->GetResource<XMLFile>("PostProcess/SSAO4K.xml"))
            renderPath_->Append(ssaoXml);
        if (XMLFile* bloomXml = cache->GetResource<XMLFile>("PostProcess/BloomHDR.xml"))
            renderPath_->Append(bloomXml);
        if (XMLFile* cinemaXml = cache->GetResource<XMLFile>("PostProcess/Cinema4K.xml"))
            renderPath_->Append(cinemaXml);
        else if (XMLFile* tmXml = cache->GetResource<XMLFile>("PostProcess/Tonemap.xml"))
            renderPath_->Append(tmXml);
        if (XMLFile* fxaaXml = cache->GetResource<XMLFile>("PostProcess/FXAA3.xml"))
            renderPath_->Append(fxaaXml);

        SyncPostProcessParams();
    }

    void SyncPostProcessParams() {
        if (!renderPath_) return;
        bool inOverlay = inMenu_ || banyaOpen_ || casinoOpen_ || arcadeOpen_;
        bool useSsao   = gfxSsao_ && (gfxQualityIdx_ >= 1) && !inOverlay;
        bool useBloom  = (gfxGlowIdx_ > 0);
        bool useCinema = gfxQualityIdx_ > 0; // Low/recovery must not force a fullscreen postprocess pass.
        bool useFxaa   = gfxFxaa_;

        renderPath_->SetEnabled("SSAO4K", useSsao);
        renderPath_->SetEnabled("BloomHDR", useBloom);
        renderPath_->SetEnabled("Cinema4K", useCinema);
        renderPath_->SetEnabled("Tonemap", !RenderPathHasTag(renderPath_, "Cinema4K") && gfxHdr_);
        renderPath_->SetEnabled("FXAA3", useFxaa);

        renderPath_->SetShaderParameter("SSAORadius", Variant(0.85f));
        renderPath_->SetShaderParameter("SSAOStrength", Variant(gfxQualityIdx_ >= 3 ? 0.78f : 0.60f));

        float bloomMix = (gfxGlowIdx_ >= 2) ? 0.34f : 0.16f;
        renderPath_->SetShaderParameter("BloomHDRThreshold", Variant(0.92f));
        renderPath_->SetShaderParameter("BloomHDRMix", Variant(Vector2(1.0f, bloomMix)));

        renderPath_->SetShaderParameter("CinemaExposure", Variant(1.06f));
        renderPath_->SetShaderParameter("CinemaSaturation", Variant(1.10f));
        renderPath_->SetShaderParameter("ChromaStrength", Variant(gfxQualityIdx_ >= 2 ? 0.0011f : 0.0f));
        renderPath_->SetShaderParameter("SharpenStrength", Variant(gfxSharpen_ ? 0.48f : 0.0f));
        renderPath_->SetShaderParameter("VignetteStrength", Variant(0.20f));

        if (banyaRenderPath_) {
            banyaRenderPath_->SetEnabled("BloomHDR", useBloom);
            banyaRenderPath_->SetEnabled("Cinema4K", useCinema);
            banyaRenderPath_->SetEnabled("FXAA3", useFxaa);
            banyaRenderPath_->SetShaderParameter("BloomHDRMix", Variant(Vector2(1.0f, bloomMix)));
            banyaRenderPath_->SetShaderParameter("SharpenStrength", Variant(gfxSharpen_ ? 0.45f : 0.0f));
        }
        if (casinoRenderPath_) {
            casinoRenderPath_->SetEnabled("BloomHDR", false);
            casinoRenderPath_->SetEnabled("Cinema4K", useCinema);
            casinoRenderPath_->SetEnabled("FXAA3", useFxaa);
            casinoRenderPath_->SetShaderParameter("BloomHDRMix", Variant(Vector2(1.0f, bloomMix)));
            casinoRenderPath_->SetShaderParameter("SharpenStrength", Variant(gfxSharpen_ ? 0.45f : 0.0f));
        }
    }

    // =========================================================================
    // Создание игрока и оружия
    // =========================================================================
    
    void CreatePlayer() {
        cameraNode_ = scene_->CreateChild("Camera");
        soundSource_ = cameraNode_->CreateComponent<SoundSource>();
        explosionSource3D_ = scene_->CreateChild("ExplosionSfx")->CreateComponent<SoundSource3D>();
        cameraNode_->SetPosition(Vector3(0.0f, GameConstants::PLAYER_HEIGHT, 0.0f));
        
        Camera* camera = cameraNode_->CreateComponent<Camera>();
        currentFov_ = fovBase_;
        camera->SetFov(fovBase_);
        camera->SetNearClip(0.08f);
        camera->SetFarClip(1000.0f);

        // 3D точка тактического лазерного целеуказателя (клавиша L)
        laserDotNode_ = scene_->CreateChild("LaserDot", LOCAL);
        laserDotNode_->SetScale(Vector3::ONE * 0.06f);
        StaticModel* lsm = laserDotNode_->CreateComponent<StaticModel>();
        lsm->SetModel(sphereModel_ ? sphereModel_ : boxModel_);
        laserDotMat_ = MakeHDRGlow(Color(3.4f, 0.25f, 0.35f, 1.0f));
        lsm->SetMaterial(laserDotMat_.Get());
        lsm->SetCastShadows(false);
        laserDotNode_->SetEnabled(false);

        auto* renderer = GetSubsystem<Renderer>();
        SharedPtr<Viewport> vp(new Viewport(context_, scene_, camera));
        mainViewport_ = vp;
        renderer->SetViewport(0, vp);
        ConfigureRenderPipeline(vp);
        SyncActiveViewport();
        CreateWeapon();
    }
    
    void CreateWeapon() {
        // Создаем узел оружия (привязан к камере)
        weaponNode_ = cameraNode_->CreateChild("Weapon");
        weaponNode_->SetPosition(Vector3(0.3f, -0.25f, 0.5f));
        weaponNode_->SetRotation(Quaternion(0, 0, 0));
        
        // Модель оружия
        weaponModelNode_ = weaponNode_->CreateChild("WeaponModel");
        BuildWeaponModel(currentWeapon_);

        // Куриные «руки»: оружие держат крылья (игра-то про кур)
        if (!featherMat_) featherMat_ = MakeTinted(nullptr, nullptr, Color(252, 250, 245));
        Material* wingMat = featherMat_ ? featherMat_.Get() : fallbackMat_;
        Model* sph = sphereModel_ ? sphereModel_ : boxModel_;
        wingHandL_ = AddPart(weaponNode_, Vector3(-0.10f, -0.13f, 0.02f), Vector3(0.16f, 0.34f, 0.42f), wingMat, sph);
        wingHandR_ = AddPart(weaponNode_, Vector3( 0.10f, -0.13f, 0.02f), Vector3(0.16f, 0.34f, 0.42f), wingMat, sph);
        // Перья на крыле: три «пальца», которыми курица обхватывает рукоять
        for (int i = 0; i < 3; ++i) {
            float z = 0.06f + (float)i * 0.09f;
            AddPart(wingHandL_, Vector3(0.35f, 0.10f, z), Vector3(0.30f, 0.16f, 0.16f), wingMat, sph);
            AddPart(wingHandR_, Vector3(-0.35f, 0.10f, z), Vector3(0.30f, 0.16f, 0.16f), wingMat, sph);
        }

        // ── Экипировка бойца ────────────────────────────────────────────────
        // Вьюмодель — то, что игрок видит каждую секунду, поэтому «просто крылья»
        // читались как заглушка. Тактический жилет, наплечники, ремень и кобура
        // дают силуэт бойца и заодно показывают PBR-металл вблизи.
        if (!weaponDarkMat_) weaponDarkMat_ = MakeTinted(nullptr, nullptr, Color(35, 35, 40));
        Material* gear = weaponDarkMat_ ? weaponDarkMat_.Get() : fallbackMat_;
        Material* gearTrim = weaponAccentMat_ ? weaponAccentMat_.Get() : gear;
        Model* gcyl = cylModel_ ? cylModel_ : boxModel_;

        // Тактический жилет на предплечьях (два слоя: основа + подсумки)
        AddPart(weaponNode_, Vector3(-0.10f, -0.05f, -0.16f), Vector3(0.20f, 0.26f, 0.30f), gear, sph);
        AddPart(weaponNode_, Vector3( 0.10f, -0.05f, -0.16f), Vector3(0.20f, 0.26f, 0.30f), gear, sph);
        for (int pch = 0; pch < 2; ++pch) {
            AddPart(weaponNode_, Vector3(-0.10f + (float)pch * 0.20f, -0.035f, -0.02f),
                    Vector3(0.13f, 0.10f, 0.07f), gearTrim);                       // подсумки
            AddPart(weaponNode_, Vector3(-0.10f + (float)pch * 0.20f, 0.075f, -0.14f),
                    Vector3(0.15f, 0.06f, 0.16f), gearTrim);                       // наплечники
        }
        // Ремень с пряжкой + кобура на бедре (силуэт «вооружён»)
        AddPart(weaponNode_, Vector3(0.0f, -0.24f, -0.05f), Vector3(0.34f, 0.055f, 0.16f), gear);
        AddPart(weaponNode_, Vector3(0.0f, -0.24f, 0.02f), Vector3(0.07f, 0.070f, 0.03f), gearTrim);
        Node* holster = AddPart(weaponNode_, Vector3(0.20f, -0.20f, 0.02f), Vector3(0.10f, 0.16f, 0.09f), gear);
        holster->SetRotation(Quaternion(-8.0f, Vector3(1, 0, 0)));
        AddPart(weaponNode_, Vector3(0.20f, -0.29f, 0.02f), Vector3(0.11f, 0.02f, 0.10f), gearTrim);
        // Патронная лента на предплечье (6 латунных гильз) — мелкая, но читаемая
        for (int cs = 0; cs < 6; ++cs)
            AddPart(weaponNode_, Vector3(-0.155f + (float)cs * 0.021f, -0.115f, -0.10f),
                    Vector3(0.014f, 0.048f, 0.014f), gearTrim, gcyl);
        
        // Дуло оружия (спереди по +Z)
        Node* muzzleNode = weaponNode_->CreateChild("Muzzle");
        muzzleNode->SetPosition(Vector3(0, 0.05f, 0.55f));
        
        // Свет от выстрела
        Node* muzzleLightNode = weaponNode_->CreateChild("MuzzleLight");
        muzzleLightNode->SetPosition(Vector3(0, 0.05f, 0.55f));
        
        Light* muzzleLight = muzzleLightNode->CreateComponent<Light>();
        muzzleLight->SetLightType(LIGHT_POINT);
        muzzleLight->SetColor(Color(1.0f, 0.8f, 0.3f, 1.0f));
        muzzleLight->SetRange(5.0f);
        muzzleLightNode->SetEnabled(false);
        
        muzzleLight_ = muzzleLight;
        muzzleLightNode_ = muzzleLightNode;
    }

    // =========================================================================
    // Процедурные модели оружия и экипировка
    // =========================================================================

    Node* AddPart(Node* parent, const Vector3& pos, const Vector3& scale, Material* mat,
                  Model* model = nullptr, bool castShadows = false) {
        Node* n = parent->CreateChild("Part");
        n->SetPosition(pos);
        n->SetScale(scale);
        StaticModel* sm = n->CreateComponent<StaticModel>();
        sm->SetModel(model ? model : boxModel_);
        sm->SetMaterial(mat ? mat : fallbackMat_);
        sm->SetCastShadows(castShadows);
        return n;
    }

    // =========================================================================
    // Куры: единственный «персонаж» игры. Собирается из примитивов движка,
    // поэтому не требует внешних ассетов. Возвращает узел головы (анимация).
    // =========================================================================
    static constexpr float CH_HEAD_Y = 1.62f;   // базовая высота головы (локально)
    static constexpr float CH_HEAD_Z = 0.58f;

    Node* BuildChicken(Node* root, EnemyType type) {
        Model* sph = sphereModel_ ? sphereModel_ : boxModel_;
        Model* cone = coneModel_ ? coneModel_ : boxModel_;
        Model* cyl = cylModel_ ? cylModel_ : boxModel_;

        Material* feathers = chickWhite_.Get();
        Material* comb = combMat_.Get();
        Material* beak = beakMat_.Get();
        Material* leg = legMat_.Get();
        float combScale = 1.0f;
        switch (type) {
            case E_CHARGER:  feathers = chickBrown_.Get();    combScale = 1.45f; break;
            case E_SHOOTER:  feathers = chickBlack_.Get();    combScale = 0.8f;  break;
            case E_BOSS:     feathers = chickBoss_.Get();     combScale = 2.0f;  break;
            case E_KAMIKAZE: feathers = chickKamikaze_.Get(); combScale = 1.25f; break;
            case E_DRONE:    feathers = chickDrone_.Get();    combScale = 0.9f;  break;
            default: break;
        }
        if (!feathers) feathers = fallbackMat_;

        // --- туловище: яйцевидное, чуть наклонено вперёд
        Node* body = root->CreateChild("Body");
        body->SetPosition(Vector3(0, 0.86f, 0.02f));
        body->SetScale(Vector3(1.15f, 1.0f, 1.42f));
        body->SetRotation(Quaternion(-8.0f, Vector3(1, 0, 0)));
        StaticModel* bsm = body->CreateComponent<StaticModel>();
        bsm->SetModel(sph); bsm->SetMaterial(feathers); bsm->SetCastShadows(true);

        // --- ноги: голень + три пальца, анимируются в UpdateEnemies
        for (int i = 0; i < 2; ++i) {
            float sx = (i == 0) ? -0.24f : 0.24f;
            Node* hip = root->CreateChild(i == 0 ? "HipL" : "HipR");
            hip->SetPosition(Vector3(sx, 0.44f, 0.02f));
            AddPart(hip, Vector3(0, -0.20f, 0), Vector3(0.11f, 0.42f, 0.11f), leg, cyl, true);
            for (int t = 0; t < 3; ++t) {
                float toeAng = (float)(t - 1) * 26.0f;
                Node* toe = AddPart(hip, Vector3(0, -0.40f, 0.08f), Vector3(0.05f, 0.035f, 0.24f), leg);
                toe->SetRotation(Quaternion(toeAng, Vector3(0, 1, 0)));
            }
        }

        // --- крылья: сплюснутые сферы по бокам
        for (int i = 0; i < 2; ++i) {
            float sx = (i == 0) ? -0.60f : 0.60f;
            Node* wing = AddPart(root, Vector3(sx, 0.92f, 0.02f), Vector3(0.30f, 0.78f, 1.05f), feathers, sph, true);
            wing->SetName(i == 0 ? "WingL" : "WingR");
            wing->SetRotation(Quaternion((i == 0 ? 18.0f : -18.0f), Vector3(0, 0, 1)));
        }

        // --- хвост: веер из трёх конусов
        Node* tail = root->CreateChild("Tail");
        tail->SetPosition(Vector3(0, 1.05f, -0.68f));
        for (int t = 0; t < 3; ++t) {
            Node* featherNode = AddPart(tail, Vector3((float)(t - 1) * 0.11f, 0, 0),
                                        Vector3(0.13f, 0.5f, 0.13f), feathers, cone);
            // конус «смотрит» вверх: поворачиваем назад и разводим веером
            featherNode->SetRotation(Quaternion(-118.0f + (float)(t - 1) * 14.0f, Vector3(1, 0, 0)) *
                                     Quaternion((float)(t - 1) * 16.0f, Vector3(0, 0, 1)));
        }
        if (type == E_BOSS) { // у индюка хвост пышнее
            for (int t = 0; t < 4; ++t) {
                Node* extra = AddPart(tail, Vector3((float)(t - 2) * 0.16f + 0.08f, 0.05f, 0.02f),
                                      Vector3(0.14f, 0.62f, 0.14f), feathers, cone);
                extra->SetRotation(Quaternion(-112.0f + (float)(t - 2) * 10.0f, Vector3(1, 0, 0)) *
                                   Quaternion((float)(t - 2) * 20.0f, Vector3(0, 0, 1)));
            }
        }

        // --- шея
        Node* neck = AddPart(root, Vector3(0, 1.28f, 0.34f), Vector3(0.24f, 0.40f, 0.24f), feathers, cyl, true);
        neck->SetRotation(Quaternion(-22.0f, Vector3(1, 0, 0)));

        // --- Кибер-бронедетали в зависимости от класса врага (4K PBR металл + HDR ядро)
        if (type == E_BOSS) {
            Material* armorMat = hdPanel_ ? hdPanel_ : metalMaterial_;
            AddPart(root, Vector3(0, 0.92f, 0.58f), Vector3(0.62f, 0.44f, 0.24f), armorMat, sph, true);
            AddPart(root, Vector3(0, 0.92f, 0.70f), Vector3(0.26f, 0.26f, 0.12f),
                    eyeMatBoss_ ? eyeMatBoss_.Get() : comb, sph, false); // светящийся реактор на груди босса
        } else if (type == E_SHOOTER) {
            Material* tacMat = hdMetal_ ? hdMetal_ : metalMaterial_;
            AddPart(root, Vector3(0, 0.95f, 0.52f), Vector3(0.50f, 0.36f, 0.18f), tacMat); // бронежилет спецназа
        } else if (type == E_CHARGER) {
            Material* spikeMat = hdMetal_ ? hdMetal_ : metalMaterial_;
            AddPart(root, Vector3(-0.56f, 1.08f, 0.22f), Vector3(0.22f, 0.22f, 0.32f), spikeMat, cone);
            AddPart(root, Vector3( 0.56f, 1.08f, 0.22f), Vector3(0.22f, 0.22f, 0.32f), spikeMat, cone);
        } else if (type == E_KAMIKAZE) {
            // Цыплёнок-камикадзе несёт мини-бочку C4 HazardMetal на спине + мигающий детонатор!
            Material* c4Mat = hdHazard_ ? hdHazard_ : comb;
            Node* c4 = AddPart(root, Vector3(0, 1.32f, -0.10f), Vector3(0.42f, 0.58f, 0.42f), c4Mat, cyl, true);
            c4->SetRotation(Quaternion(90.0f, Vector3(0, 0, 1)));
            AddPart(root, Vector3(0, 1.60f, -0.10f), Vector3(0.20f, 0.14f, 0.20f),
                    eyeMatKamikaze_ ? eyeMatKamikaze_.Get() : comb, sph, false);
        } else if (type == E_DRONE) {
            // Реактивная куро-валькирия: два турбореактивных двигателя под крыльями с плазменным соплом!
            Material* jetMat = hdPanel_ ? hdPanel_ : metalMaterial_;
            Material* nozMat = eyeMatDrone_ ? eyeMatDrone_.Get() : comb;
            for (int j = 0; j < 2; ++j) {
                float jx = (j == 0) ? -0.66f : 0.66f;
                AddPart(root, Vector3(jx, 0.72f, -0.05f), Vector3(0.22f, 0.42f, 0.22f), jetMat, cyl, true);
                AddPart(root, Vector3(jx, 0.46f, -0.05f), Vector3(0.18f, 0.16f, 0.18f), nozMat, cone, false);
            }
        }

        // --- голова + гребень + бородка + клюв
        Node* head = root->CreateChild("Head");
        head->SetPosition(Vector3(0, CH_HEAD_Y, CH_HEAD_Z));
        Node* skull = AddPart(head, Vector3(0, 0, 0), Vector3(0.56f, 0.55f, 0.60f), feathers, sph, true);

        for (int cIdx = 0; cIdx < 3; ++cIdx) {  // гребень «короной»
            Node* crest = AddPart(head, Vector3(0, 0.28f * combScale - 0.03f, -0.10f + (float)cIdx * 0.13f),
                                  Vector3(0.11f * combScale, 0.20f * combScale, 0.11f * combScale), comb, cone);
            crest->SetRotation(Quaternion((float)(cIdx - 1) * 12.0f, Vector3(1, 0, 0)));
        }
        AddPart(head, Vector3(0, -0.16f, 0.22f), Vector3(0.13f, 0.17f, 0.11f), comb, sph); // бородка

        Node* beakUpper = AddPart(head, Vector3(0, 0.02f, 0.34f), Vector3(0.17f, 0.26f, 0.17f), beak, cone);
        beakUpper->SetRotation(Quaternion(90.0f, Vector3(1, 0, 0)));  // конус вперёд (+Z)

        // --- глаза: те же glow-материалы, что были у роботов
        Material* em = (type == E_CHARGER)  ? eyeMatCharger_.Get()
                     : (type == E_SHOOTER)  ? eyeMatShooter_.Get()
                     : (type == E_BOSS)     ? eyeMatBoss_.Get()
                     : (type == E_KAMIKAZE) ? eyeMatKamikaze_.Get()
                     : (type == E_DRONE)    ? eyeMatDrone_.Get()
                                            : eyeMatMelee_.Get();
        if (!em) em = comb;
        for (int i = 0; i < 2; ++i) {
            float sx = (i == 0) ? -0.17f : 0.17f;
            Node* eye = head->CreateChild(i == 0 ? "EyeL" : "EyeR");
            eye->SetPosition(Vector3(sx, 0.08f, 0.24f));
            eye->SetScale(Vector3(0.14f, 0.14f, 0.10f));
            StaticModel* esm = eye->CreateComponent<StaticModel>();
            esm->SetModel(sph); esm->SetMaterial(em); esm->SetCastShadows(false);
            // зрачок: тёмная точка, из-за неё взгляд становится «злым»
            AddPart(eye, Vector3(0, 0, 0.36f), Vector3(0.42f, 0.42f, 0.30f),
                    weaponDarkMat_ ? weaponDarkMat_.Get() : comb, sph);
        }
        (void)skull;
        return head;
    }

    void BuildWeaponModel(int type) {
        if (!weaponModelNode_) return;
        weaponModelNode_->RemoveAllChildren();
        weaponModelNode_->SetPosition(Vector3::ZERO);
        weaponModelNode_->SetRotation(Quaternion::IDENTITY);
        weaponModelNode_->SetScale(Vector3::ONE);

        Material* gunMat = weaponTintMats_.Size() ? weaponTintMats_[type] : metalMaterial_;
        // Тёмный/акцентный материал кэшируются: раньше на КАЖДОЕ переключение оружия
        // создавалось два новых Material, и они навсегда оставались в tintedMatStore_.
        if (!weaponDarkMat_) weaponDarkMat_ = MakeTinted(nullptr, nullptr, Color(35, 35, 40));
        if (!weaponAccentMat_) weaponAccentMat_ = SKIN_DEFS[currentSkin_].emissive
            ? MakeTinted(nullptr, nullptr, Color(60, 255, 170))
            : MakeTinted(nullptr, nullptr, Color(25, 25, 28));
        Material* dark = weaponDarkMat_;
        Material* accent = weaponAccentMat_;
        Model* cyl = GetSubsystem<ResourceCache>()->GetResource<Model>("Models/Cylinder.mdl");
        if (!cyl) cyl = boxModel_;
        Model* sph = sphereModel_ ? sphereModel_ : boxModel_;
        Model* cone = GetSubsystem<ResourceCache>()->GetResource<Model>("Models/Cone.mdl");
        if (!cone) cone = cyl;

        // Animation state belongs to the newly rebuilt model, not the old weapon.
        weaponSpinNode_ = nullptr;
        weaponPulseNode_ = nullptr;
        weaponSlideNode_ = nullptr;
        weaponPulseBaseScale_ = Vector3::ONE;
        weaponSlideBasePosition_ = Vector3::ZERO;
        weaponSlideBaseRotation_ = Quaternion::IDENTITY;

        switch (type) {
        case W_PISTOL: {
            // Рельефный пистолет: рамка, затвор, ствол, прицельные, магазин в рукояти.
            // Раньше это были 3 коробки — силуэт читался как заглушка.
            AddPart(weaponModelNode_, Vector3(0, 0.012f, 0.10f), Vector3(0.043f, 0.052f, 0.20f), gunMat);   // затвор
            AddPart(weaponModelNode_, Vector3(0, -0.038f, 0.085f), Vector3(0.040f, 0.042f, 0.185f), dark); // рамка
            AddPart(weaponModelNode_, Vector3(0, 0.012f, 0.225f), Vector3(0.030f, 0.030f, 0.075f), dark, cyl);  // ствол
            AddPart(weaponModelNode_, Vector3(0, 0.012f, 0.268f), Vector3(0.036f, 0.036f, 0.014f), accent, cyl); // дульный срез
            // Пистолетная рукоять под наклоном + пятка магазина
            Node* grip = AddPart(weaponModelNode_, Vector3(0, -0.105f, 0.012f), Vector3(0.038f, 0.125f, 0.058f), dark);
            grip->SetRotation(Quaternion(-12.0f, Vector3(1, 0, 0)));
            AddPart(weaponModelNode_, Vector3(0, -0.155f, -0.004f), Vector3(0.042f, 0.014f, 0.062f), accent);
            // Прицельные: мушка + целик
            AddPart(weaponModelNode_, Vector3(0, 0.048f, 0.198f), Vector3(0.007f, 0.014f, 0.010f), accent);
            AddPart(weaponModelNode_, Vector3(-0.018f, 0.048f, 0.006f), Vector3(0.010f, 0.014f, 0.008f), dark);
            AddPart(weaponModelNode_, Vector3( 0.018f, 0.048f, 0.006f), Vector3(0.010f, 0.014f, 0.008f), dark);
            // Спусковая скоба и кнопка затворной задержки
            AddPart(weaponModelNode_, Vector3(0, -0.062f, 0.082f), Vector3(0.026f, 0.006f, 0.042f), dark);
            AddPart(weaponModelNode_, Vector3(0.024f, -0.010f, 0.055f), Vector3(0.008f, 0.014f, 0.030f), accent);
            // Насечки на затворе (5 тонких рёбер — сразу читается как «ствол»)
            for (int r = 0; r < 5; ++r)
                AddPart(weaponModelNode_, Vector3(0, 0.038f, 0.020f + (float)r * 0.022f),
                        Vector3(0.030f, 0.004f, 0.005f), accent);
            break;
        }
        case W_SMG: {
            // Компактный ПП: ресивер, перфорированное цевьё, складной приклад, магазин.
            AddPart(weaponModelNode_, Vector3(0, 0.004f, 0.13f), Vector3(0.048f, 0.056f, 0.26f), gunMat);   // ресивер
            AddPart(weaponModelNode_, Vector3(0, -0.010f, 0.315f), Vector3(0.040f, 0.044f, 0.145f), dark); // цевьё
            for (int h = 0; h < 6; ++h)                                                                    // вентиляция
                AddPart(weaponModelNode_, Vector3(0, 0.014f, 0.258f + (float)h * 0.024f),
                        Vector3(0.044f, 0.007f, 0.009f), accent);
            AddPart(weaponModelNode_, Vector3(0, 0.004f, 0.415f), Vector3(0.019f, 0.019f, 0.095f), dark, cyl); // ствол
            AddPart(weaponModelNode_, Vector3(0, 0.004f, 0.462f), Vector3(0.027f, 0.027f, 0.016f), accent, cyl); // пламегас
            AddPart(weaponModelNode_, Vector3(0, 0.036f, 0.145f), Vector3(0.020f, 0.011f, 0.20f), dark);   // планка Пикатинни
            for (int t = 0; t < 7; ++t)
                AddPart(weaponModelNode_, Vector3(0, 0.045f, 0.060f + (float)t * 0.028f),
                        Vector3(0.023f, 0.005f, 0.008f), dark);
            AddPart(weaponModelNode_, Vector3(0, 0.062f, 0.115f), Vector3(0.024f, 0.026f, 0.060f), dark); // коллиматор
            AddPart(weaponModelNode_, Vector3(0, 0.066f, 0.122f), Vector3(0.018f, 0.018f, 0.006f), accent); // линза
            Node* smgGrip = AddPart(weaponModelNode_, Vector3(0, -0.098f, 0.030f), Vector3(0.036f, 0.115f, 0.052f), dark);
            smgGrip->SetRotation(Quaternion(-10.0f, Vector3(1, 0, 0)));
            AddPart(weaponModelNode_, Vector3(0, -0.108f, 0.155f), Vector3(0.030f, 0.115f, 0.046f), dark);  // магазин
            AddPart(weaponModelNode_, Vector3(0, -0.052f, 0.300f), Vector3(0.028f, 0.058f, 0.040f), dark);  // передняя рукоять
            AddPart(weaponModelNode_, Vector3(0, 0.000f, -0.075f), Vector3(0.026f, 0.034f, 0.085f), dark); // труба приклада
            AddPart(weaponModelNode_, Vector3(0, -0.012f, -0.125f), Vector3(0.042f, 0.070f, 0.022f), dark); // затыльник
            break;
        }
        case W_RIFLE: {
            // Штурмовая винтовка: ресивер, длинное цевьё с вентиляцией, газовая трубка,
            // приклад с щекой, пистолетная рукоять, магазин, оптика на планке.
            AddPart(weaponModelNode_, Vector3(0, 0.004f, 0.17f), Vector3(0.050f, 0.058f, 0.30f), gunMat);  // ресивер
            AddPart(weaponModelNode_, Vector3(0, -0.004f, 0.44f), Vector3(0.043f, 0.050f, 0.26f), dark);  // цевьё
            for (int h = 0; h < 7; ++h)
                AddPart(weaponModelNode_, Vector3(0, 0.020f, 0.335f + (float)h * 0.031f),
                        Vector3(0.046f, 0.008f, 0.010f), accent);
            AddPart(weaponModelNode_, Vector3(0, 0.030f, 0.44f), Vector3(0.014f, 0.014f, 0.27f), dark, cyl); // газовая трубка
            AddPart(weaponModelNode_, Vector3(0, 0.002f, 0.625f), Vector3(0.017f, 0.017f, 0.140f), gunMat, cyl); // ствол
            AddPart(weaponModelNode_, Vector3(0, 0.002f, 0.700f), Vector3(0.024f, 0.024f, 0.026f), accent, cyl); // дульный тормоз
            AddPart(weaponModelNode_, Vector3(0, 0.040f, 0.20f), Vector3(0.022f, 0.012f, 0.42f), dark);   // планка
            for (int t = 0; t < 10; ++t)
                AddPart(weaponModelNode_, Vector3(0, 0.050f, 0.075f + (float)t * 0.033f),
                        Vector3(0.025f, 0.005f, 0.009f), dark);
            AddPart(weaponModelNode_, Vector3(0, 0.070f, 0.155f), Vector3(0.026f, 0.030f, 0.115f), dark); // оптика
            AddPart(weaponModelNode_, Vector3(0, 0.070f, 0.098f), Vector3(0.030f, 0.034f, 0.014f), accent);
            AddPart(weaponModelNode_, Vector3(0, 0.070f, 0.212f), Vector3(0.030f, 0.034f, 0.014f), accent);
            Node* rifleGrip = AddPart(weaponModelNode_, Vector3(0, -0.105f, 0.060f), Vector3(0.038f, 0.120f, 0.052f), dark);
            rifleGrip->SetRotation(Quaternion(-11.0f, Vector3(1, 0, 0)));
            AddPart(weaponModelNode_, Vector3(0, -0.085f, 0.150f), Vector3(0.032f, 0.135f, 0.058f), dark);  // магазин
            AddPart(weaponModelNode_, Vector3(0, -0.052f, 0.395f), Vector3(0.030f, 0.062f, 0.042f), dark);  // передняя рукоять
            AddPart(weaponModelNode_, Vector3(0, 0.000f, -0.075f), Vector3(0.030f, 0.040f, 0.105f), dark);  // труба приклада
            AddPart(weaponModelNode_, Vector3(0, -0.008f, -0.140f), Vector3(0.044f, 0.080f, 0.026f), dark); // затыльник
            AddPart(weaponModelNode_, Vector3(0, 0.036f, -0.115f), Vector3(0.034f, 0.022f, 0.070f), dark);  // щека приклада
            break;
        }
        case W_SHOTGUN: {
            // Помпа: два ствола (гладкий + магазин), цевьё-помпа, ресивер, приклад.
            AddPart(weaponModelNode_, Vector3(0, 0.016f, 0.34f), Vector3(0.030f, 0.030f, 0.58f), gunMat, cyl); // ствол
            AddPart(weaponModelNode_, Vector3(0, -0.024f, 0.32f), Vector3(0.028f, 0.028f, 0.52f), dark, cyl);  // трубка магазина
            AddPart(weaponModelNode_, Vector3(0, 0.016f, 0.625f), Vector3(0.034f, 0.034f, 0.020f), accent, cyl); // дульный срез
            for (int h = 0; h < 5; ++h)                                                                           // рёбра помпы
                AddPart(weaponModelNode_, Vector3(0, -0.032f, 0.215f + (float)h * 0.048f),
                        Vector3(0.034f, 0.009f, 0.011f), accent);
            AddPart(weaponModelNode_, Vector3(0, -0.030f, 0.320f), Vector3(0.036f, 0.040f, 0.170f), dark);  // цевьё-помпа
            AddPart(weaponModelNode_, Vector3(0, -0.010f, 0.105f), Vector3(0.058f, 0.056f, 0.230f), gunMat); // ресивер
            AddPart(weaponModelNode_, Vector3(0, 0.026f, 0.105f), Vector3(0.014f, 0.012f, 0.150f), dark);   // верхний гребень
            AddPart(weaponModelNode_, Vector3(0, 0.045f, 0.180f), Vector3(0.009f, 0.012f, 0.010f), accent);  // мушка
            AddPart(weaponModelNode_, Vector3(0, -0.100f, 0.030f), Vector3(0.042f, 0.120f, 0.056f), dark); // пистолетная рукоять
            AddPart(weaponModelNode_, Vector3(0, -0.030f, -0.115f), Vector3(0.050f, 0.078f, 0.180f), dark); // приклад
            AddPart(weaponModelNode_, Vector3(0, -0.045f, -0.205f), Vector3(0.054f, 0.092f, 0.024f), accent); // затыльник
            AddPart(weaponModelNode_, Vector3(0, -0.070f, 0.135f), Vector3(0.030f, 0.048f, 0.062f), dark);  // спусковая рама
            break;
        }
        case W_SNIPER: {
            // Болтовка: длинный ствол, тяжёлая ложа, большая оптика с блендой, сошки.
            AddPart(weaponModelNode_, Vector3(0, 0.002f, 0.19f), Vector3(0.046f, 0.054f, 0.34f), gunMat);  // ресивер
            AddPart(weaponModelNode_, Vector3(0, 0.002f, 0.62f), Vector3(0.019f, 0.019f, 0.52f), gunMat, cyl); // ствол
            for (int f = 0; f < 4; ++f)                                                                        // долы ствола
                AddPart(weaponModelNode_, Vector3(0, 0.002f, 0.44f + (float)f * 0.085f),
                        Vector3(0.026f, 0.026f, 0.012f), dark, cyl);
            AddPart(weaponModelNode_, Vector3(0, 0.002f, 0.885f), Vector3(0.028f, 0.028f, 0.030f), accent, cyl); // дульный тормоз
            AddPart(weaponModelNode_, Vector3(0, 0.002f, 0.380f), Vector3(0.040f, 0.046f, 0.150f), dark);   // ложе впереди
            AddPart(weaponModelNode_, Vector3(0, 0.070f, 0.180f), Vector3(0.030f, 0.032f, 0.330f), dark, cyl); // оптика
            AddPart(weaponModelNode_, Vector3(0, 0.070f, 0.020f), Vector3(0.038f, 0.038f, 0.030f), accent, cyl); // окуляр
            AddPart(weaponModelNode_, Vector3(0, 0.070f, 0.350f), Vector3(0.042f, 0.042f, 0.045f), accent, cyl); // объектив
            for (int a = 0; a < 2; ++a)                                                                         // кольца крепления
                AddPart(weaponModelNode_, Vector3(0, 0.042f, 0.100f + (float)a * 0.160f),
                        Vector3(0.034f, 0.030f, 0.018f), dark);
            AddPart(weaponModelNode_, Vector3(0.030f, 0.036f, 0.120f), Vector3(0.014f, 0.020f, 0.030f), accent); // барабанчик поправок
            AddPart(weaponModelNode_, Vector3(0, 0.056f, 0.400f), Vector3(0.011f, 0.016f, 0.012f), accent);    // мушка
            Node* snipGrip = AddPart(weaponModelNode_, Vector3(0, -0.100f, 0.055f), Vector3(0.038f, 0.120f, 0.054f), dark);
            snipGrip->SetRotation(Quaternion(-10.0f, Vector3(1, 0, 0)));
            AddPart(weaponModelNode_, Vector3(0, -0.030f, -0.135f), Vector3(0.048f, 0.082f, 0.210f), dark);  // приклад
            AddPart(weaponModelNode_, Vector3(0, -0.048f, -0.238f), Vector3(0.052f, 0.098f, 0.026f), accent); // затыльник
            AddPart(weaponModelNode_, Vector3(0, -0.078f, 0.150f), Vector3(0.034f, 0.042f, 0.070f), dark);   // магазин
            // Сошки: две ноги вперёд-вниз
            for (int lg = -1; lg <= 1; lg += 2) {
                Node* leg = AddPart(weaponModelNode_, Vector3((float)lg * 0.030f, -0.095f, 0.430f),
                                    Vector3(0.009f, 0.105f, 0.009f), dark, cyl);
                leg->SetRotation(Quaternion((float)lg * 22.0f, Vector3(0, 0, 1)));
            }
            break;
        }
        case W_MINIGUN: {
            // Корпус и барабан из 6 стволов
            AddPart(weaponModelNode_, Vector3(0, -0.012f, 0.13f), Vector3(0.092f, 0.102f, 0.32f), gunMat);  // корпус
            AddPart(weaponModelNode_, Vector3(0, 0.062f, 0.14f), Vector3(0.052f, 0.052f, 0.24f), dark);     // верхний кожух
            AddPart(weaponModelNode_, Vector3(0, -0.098f, 0.010f), Vector3(0.050f, 0.120f, 0.072f), dark);  // рукоять
            AddPart(weaponModelNode_, Vector3(0, -0.092f, 0.200f), Vector3(0.062f, 0.100f, 0.105f), dark);  // магазин-короб
            // Вращающийся блок стволов: 6 стволов + передний/задний обод + кожух
            weaponSpinNode_ = weaponModelNode_->CreateChild("MinigunBarrelBlock");
            weaponSpinNode_->SetPosition(Vector3(0, -0.012f, 0.42f));
            for (int i = 0; i < 6; ++i) {
                const float ang = (float)i * 60.0f;
                const Quaternion rot(ang, Vector3(0, 0, 1));
                const Vector3 off = rot * Vector3(0, 0.044f, 0);
                Node* barrel = AddPart(weaponSpinNode_, Vector3(off.x_, off.y_, 0.010f),
                                       Vector3(0.017f, 0.017f, 0.34f), accent, cyl);
                (void)barrel;
            }
            for (int r = 0; r < 2; ++r)                                                                     // ободы
                AddPart(weaponSpinNode_, Vector3(0, 0, -0.100f + (float)r * 0.210f),
                        Vector3(0.108f, 0.108f, 0.014f), gunMat, cyl);
            AddPart(weaponModelNode_, Vector3(0, -0.012f, 0.42f), Vector3(0.105f, 0.105f, 0.020f), dark, cyl); // защитный кожух
            AddPart(weaponModelNode_, Vector3(0, 0.086f, 0.05f), Vector3(0.030f, 0.016f, 0.060f), accent);  // рукоять переноски
            break;
        }
        case W_LAUNCHER: {
            // Труба гранатомёта + прицел + рукояти
            AddPart(weaponModelNode_, Vector3(0, 0.020f, 0.30f), Vector3(0.074f, 0.074f, 0.60f), gunMat, cyl); // труба
            AddPart(weaponModelNode_, Vector3(0, 0.020f, 0.62f), Vector3(0.094f, 0.094f, 0.070f), accent, cyl); // раструб
            AddPart(weaponModelNode_, Vector3(0, 0.020f, 0.585f), Vector3(0.088f, 0.088f, 0.012f), dark, cyl);  // кольцо раструба
            for (int h = 0; h < 4; ++h)                                                                       // окна вентиляции
                AddPart(weaponModelNode_, Vector3(0, 0.020f, 0.170f + (float)h * 0.085f),
                        Vector3(0.078f, 0.026f, 0.014f), dark);
            AddPart(weaponModelNode_, Vector3(0, 0.112f, 0.220f), Vector3(0.030f, 0.050f, 0.160f), dark);     // кронштейн
            AddPart(weaponModelNode_, Vector3(0, 0.152f, 0.220f), Vector3(0.046f, 0.032f, 0.130f), accent);   // оптика
            AddPart(weaponModelNode_, Vector3(0, 0.152f, 0.285f), Vector3(0.038f, 0.038f, 0.016f), dark, cyl); // объектив
            AddPart(weaponModelNode_, Vector3(0, 0.152f, 0.152f), Vector3(0.034f, 0.034f, 0.014f), dark, cyl); // окуляр
            AddPart(weaponModelNode_, Vector3(0, -0.092f, 0.060f), Vector3(0.042f, 0.122f, 0.052f), dark);    // пистолетная рукоять
            AddPart(weaponModelNode_, Vector3(0, -0.058f, 0.340f), Vector3(0.040f, 0.062f, 0.105f), dark);    // передняя рукоять
            AddPart(weaponModelNode_, Vector3(0, -0.010f, -0.070f), Vector3(0.072f, 0.092f, 0.150f), dark);   // затыльник
            AddPart(weaponModelNode_, Vector3(0, 0.096f, 0.060f), Vector3(0.030f, 0.014f, 0.055f), accent);   // рукоять переноски
            for (int lg = -1; lg <= 1; lg += 2) {                                                             // сошки
                Node* leg = AddPart(weaponModelNode_, Vector3((float)lg * 0.032f, -0.088f, 0.500f),
                                    Vector3(0.010f, 0.110f, 0.010f), dark, cyl);
                leg->SetRotation(Quaternion((float)lg * 20.0f, Vector3(0, 0, 1)));
            }
            break;
        }
        case W_RAILGUN: {
            // Квантовый рельсотрон: две параллельные магнитные рельсы + 3 светящихся конденсаторных кольца + голоприцел
            if (!railBeamMat_) railBeamMat_ = MakeHDRGlow(Color(0.25f, 1.95f, 3.2f, 1.0f));
            AddPart(weaponModelNode_, Vector3( 0.00f, -0.015f, 0.12f), Vector3(0.065f, 0.065f, 0.32f), gunMat);
            AddPart(weaponModelNode_, Vector3(-0.026f, 0.012f, 0.44f), Vector3(0.016f, 0.030f, 0.62f), gunMat);
            AddPart(weaponModelNode_, Vector3( 0.026f, 0.012f, 0.44f), Vector3(0.016f, 0.030f, 0.62f), gunMat);
            AddPart(weaponModelNode_, Vector3( 0.00f,  0.012f, 0.42f), Vector3(0.018f, 0.018f, 0.56f), railBeamMat_.Get(), cyl);
            for (int r = 0; r < 3; ++r)
                AddPart(weaponModelNode_, Vector3(0, 0.012f, 0.30f + r * 0.15f), Vector3(0.075f, 0.055f, 0.018f), accent);
            AddPart(weaponModelNode_, Vector3(0,  0.072f, 0.18f), Vector3(0.032f, 0.032f, 0.16f), dark);
            AddPart(weaponModelNode_, Vector3(0,  0.092f, 0.18f), Vector3(0.026f, 0.018f, 0.08f), railBeamMat_.Get());
            AddPart(weaponModelNode_, Vector3(0, -0.095f, 0.05f), Vector3(0.04f,  0.12f,  0.05f), dark);
            AddPart(weaponModelNode_, Vector3(0, -0.02f, -0.09f), Vector3(0.055f, 0.075f, 0.16f), dark);
            break;
        }
        case W_PLASMA: {
            // Плазменный яйцемёт: сферическая камера удержания биоплазмы + 3 излучающих зубца
            if (!plasmaOrbMat_) plasmaOrbMat_ = MakeHDRGlow(Color(0.20f, 2.8f, 1.45f, 1.0f));
            Model* sph = sphereModel_ ? sphereModel_ : boxModel_;
            AddPart(weaponModelNode_, Vector3(0, -0.01f, 0.18f), Vector3(0.075f, 0.07f, 0.38f), gunMat);
            weaponPulseNode_ = AddPart(weaponModelNode_, Vector3(0,  0.03f, 0.28f), Vector3(0.085f, 0.085f, 0.12f), plasmaOrbMat_.Get(), sph);
            for (int k = 0; k < 3; ++k) {
                float a = k * 2.09439f;
                AddPart(weaponModelNode_, Vector3(cosf(a) * 0.038f, sinf(a) * 0.038f + 0.01f, 0.46f),
                        Vector3(0.016f, 0.016f, 0.24f), accent, cyl);
            }
            AddPart(weaponModelNode_, Vector3(0, -0.095f, 0.06f), Vector3(0.04f, 0.12f, 0.05f), dark);
            AddPart(weaponModelNode_, Vector3(0, -0.065f, 0.28f), Vector3(0.038f, 0.07f, 0.07f), dark);
            break;
        }
        case W_ARC: {
            // ARC CANNON: тяжёлый корпус, две дуговые шины и золотое конденсаторное ядро.
            if (!arcCoreMat_) arcCoreMat_ = MakeHDRGlow(Color(2.8f, 1.55f, 0.16f, 1.0f));
            AddPart(weaponModelNode_, Vector3(0, -0.015f, 0.14f), Vector3(0.10f, 0.11f, 0.28f), gunMat);
            AddPart(weaponModelNode_, Vector3(-0.075f, 0.025f, 0.38f), Vector3(0.025f, 0.035f, 0.44f), gunMat, cyl);
            AddPart(weaponModelNode_, Vector3( 0.075f, 0.025f, 0.38f), Vector3(0.025f, 0.035f, 0.44f), gunMat, cyl);
            weaponPulseNode_ = AddPart(weaponModelNode_, Vector3(0, 0.01f, 0.27f), Vector3(0.12f, 0.12f, 0.12f), arcCoreMat_.Get(), sph);
            for (int i = 0; i < 3; ++i)
                AddPart(weaponModelNode_, Vector3(0, 0.01f, 0.30f + (float)i * 0.13f), Vector3(0.14f, 0.018f, 0.018f), accent);
            weaponSlideNode_ = weaponModelNode_->CreateChild("ArcCapacitorSlide");
            weaponSlideNode_->SetPosition(Vector3(0, 0.04f, 0.18f));
            AddPart(weaponSlideNode_, Vector3::ZERO, Vector3(0.075f, 0.035f, 0.12f), dark);
            AddPart(weaponModelNode_, Vector3(0, -0.11f, 0.02f), Vector3(0.055f, 0.13f, 0.08f), dark);
            AddPart(weaponModelNode_, Vector3(0, -0.04f, -0.08f), Vector3(0.07f, 0.08f, 0.16f), dark);
            break;
        }
        case W_CRYO: {
            // CRYO LANCE: длинный крио-ствол, вращающиеся охлаждающие кольца и ледяное ядро.
            if (!cryoCoreMat_) cryoCoreMat_ = MakeHDRGlow(Color(0.24f, 1.65f, 3.0f, 1.0f));
            Material* cryoMat = cryoCoreMat_.Get();
            AddPart(weaponModelNode_, Vector3(0, -0.01f, 0.16f), Vector3(0.075f, 0.075f, 0.34f), gunMat);
            weaponSpinNode_ = weaponModelNode_->CreateChild("CryoCoils");
            weaponSpinNode_->SetPosition(Vector3(0, 0.02f, 0.42f));
            for (int i = 0; i < 4; ++i) {
                float a = (float)i * 1.5707963f;
                Node* coil = AddPart(weaponSpinNode_, Vector3(cosf(a) * 0.055f, sinf(a) * 0.055f, 0),
                                     Vector3(0.018f, 0.018f, 0.18f), cryoMat, cyl);
                coil->SetRotation(Quaternion((float)i * 45.0f, Vector3(0, 0, 1)));
            }
            weaponPulseNode_ = AddPart(weaponModelNode_, Vector3(0, 0.025f, 0.34f), Vector3(0.09f, 0.09f, 0.11f), cryoMat, sph);
            weaponSlideNode_ = weaponModelNode_->CreateChild("CryoBreechSlide");
            weaponSlideNode_->SetPosition(Vector3(0, 0.01f, 0.19f));
            AddPart(weaponSlideNode_, Vector3::ZERO, Vector3(0.06f, 0.045f, 0.13f), dark);
            AddPart(weaponModelNode_, Vector3(0, 0.03f, 0.58f), Vector3(0.025f, 0.025f, 0.28f), cryoMat, cyl);
            AddPart(weaponModelNode_, Vector3(0, -0.10f, 0.04f), Vector3(0.045f, 0.12f, 0.06f), dark);
            AddPart(weaponModelNode_, Vector3(0, -0.06f, 0.23f), Vector3(0.045f, 0.09f, 0.08f), dark);
            break;
        }
        case W_SAW: {
            // ION SAW: вращающийся энергетический диск с четырьмя зубьями.
            Model* torus = GetSubsystem<ResourceCache>()->GetResource<Model>("Models/Torus.mdl");
            if (!sawGlowMat_) sawGlowMat_ = MakeHDRGlow(Color(3.0f, 0.42f, 0.08f, 1.0f));
            weaponSpinNode_ = weaponModelNode_->CreateChild("IonSawRotor");
            weaponSpinNode_->SetPosition(Vector3(0, 0.025f, 0.35f));
            Node* blade = AddPart(weaponSpinNode_, Vector3::ZERO, Vector3(0.18f, 0.035f, 0.18f), sawGlowMat_.Get(), torus ? torus : cyl);
            weaponPulseNode_ = blade;
            for (int i = 0; i < 4; ++i) {
                float a = (float)i * 1.5707963f;
                Node* tooth = AddPart(weaponSpinNode_, Vector3(cosf(a) * 0.16f, 0.0f, sinf(a) * 0.16f),
                                      Vector3(0.045f, 0.045f, 0.11f), sawGlowMat_.Get(), cone);
                tooth->SetRotation(Quaternion(-90.0f, Vector3(1, 0, 0)) * Quaternion((float)i * 90.0f, Vector3(0, 1, 0)));
            }
            weaponSlideNode_ = weaponModelNode_->CreateChild("IonSawBreechSlide");
            weaponSlideNode_->SetPosition(Vector3(0, 0.0f, 0.18f));
            AddPart(weaponSlideNode_, Vector3::ZERO, Vector3(0.065f, 0.04f, 0.12f), dark);
            AddPart(weaponModelNode_, Vector3(0, -0.02f, 0.14f), Vector3(0.09f, 0.09f, 0.30f), gunMat);
            AddPart(weaponModelNode_, Vector3(0, -0.10f, 0.02f), Vector3(0.05f, 0.13f, 0.08f), dark);
            AddPart(weaponModelNode_, Vector3(0, -0.08f, 0.24f), Vector3(0.05f, 0.09f, 0.08f), dark);
            break;
        }
        }
        if (weaponPulseNode_) weaponPulseBaseScale_ = weaponPulseNode_->GetScale();
        if (weaponSlideNode_) {
            weaponSlideBasePosition_ = weaponSlideNode_->GetPosition();
            weaponSlideBaseRotation_ = weaponSlideNode_->GetRotation();
        }
    }

    void EquipWeapon(int type, bool full) {
        if (type < 0 || type >= WEAPON_COUNT) return;

        // Сохраняем остаток патронов текущего оружия. Без этого каждое переключение
        // 1..7 выдавало полный магазин — бесконечный боезапас.
        if (weapon_.weaponType_ >= 0 && weapon_.weaponType_ < WEAPON_COUNT && ammoInit_[weapon_.weaponType_]) {
            magAmmo_[weapon_.weaponType_] = weapon_.currentAmmo_;
            reserveAmmo_[weapon_.weaponType_] = weapon_.reserveAmmo_;
        }

        currentWeapon_ = type;
        const WeaponDef& def = WEAPON_DEFS[type];
        weapon_.weaponType_ = type;
        weapon_.isReloading_ = false;
        weapon_.reloadTimer_ = 0;
        weapon_.fireTimer_ = 0;

        // Первый доступ к слоту (или принудительный рефилл, full=true) — полный боезапас,
        // иначе восстанавливаем сохранённый остаток.
        if (!ammoInit_[type] || full) {
            magAmmo_[type] = def.magSize;
            reserveAmmo_[type] = def.reserveMax;
            ammoInit_[type] = true;
        }
        weapon_.currentAmmo_ = magAmmo_[type];
        weapon_.reserveAmmo_ = reserveAmmo_[type];
        BuildWeaponModel(type);
        UpdateAmmoDisplay();
        UpdateCrosshairColor();
        if (weaponNameText_) weaponNameText_->SetText(String(def.name) + " | " + String(SKIN_DEFS[currentSkin_].name));
    }

    // =========================================================================
    // Создание 4K UHD UI (авто-масштаб uiScale_ + радар + телеметрия + урон)
    // =========================================================================
    
    void CreateUI() {
        RefreshUIScale();
        auto* ui = GetSubsystem<UI>();
        int sw = GetSubsystem<Graphics>()->GetWidth();
        int sh = GetSubsystem<Graphics>()->GetHeight();
        
        CreateCrosshair();
        CreateHUD();
        CreateRadar();
        CreateTelemetryHUD();
        CreateAchievementToastHUD();
        
        damageOverlay_ = ui->GetRoot()->CreateChild<BorderImage>();
        damageOverlay_->SetSize(sw, sh);
        damageOverlay_->SetColor(Color(1.0f, 0.0f, 0.0f, 0.0f));
        damageOverlay_->SetBlendMode(BLEND_ADD);
        

        CreateHitMarker();
        CreateDamageDirectionArcs();

        {
            const int th = S(90.0f);
            BorderImage* t = ui->GetRoot()->CreateChild<BorderImage>();
            t->SetSize(sw, th); t->SetPosition(0, 0);      t->SetBlendMode(BLEND_ADD); t->SetColor(Color(1,0,0,0));
            BorderImage* b = ui->GetRoot()->CreateChild<BorderImage>();
            b->SetSize(sw, th); b->SetPosition(0, sh-th);  b->SetBlendMode(BLEND_ADD); b->SetColor(Color(1,0,0,0));
            BorderImage* l = ui->GetRoot()->CreateChild<BorderImage>();
            l->SetSize(th, sh); l->SetPosition(0, 0);      l->SetBlendMode(BLEND_ADD); l->SetColor(Color(1,0,0,0));
            BorderImage* r = ui->GetRoot()->CreateChild<BorderImage>();
            r->SetSize(th, sh); r->SetPosition(sw-th, 0);  r->SetBlendMode(BLEND_ADD); r->SetColor(Color(1,0,0,0));
            lowHealthVignette_ = t;
            vignetteEdges_.Push(SharedPtr<BorderImage>(t));
            vignetteEdges_.Push(SharedPtr<BorderImage>(b));
            vignetteEdges_.Push(SharedPtr<BorderImage>(l));
            vignetteEdges_.Push(SharedPtr<BorderImage>(r));
        }

        CreateGameOverPanel();

        auto* gfx = GetSubsystem<Graphics>();
        if (gfx) { uiWidth_ = gfx->GetWidth(); uiHeight_ = gfx->GetHeight(); }
        lastCrosshairGap_ = -1.0f;
    }

    void CreateHitMarker() {
        auto* ui = GetSubsystem<UI>();
        auto* root = ui->GetRoot();
        int cx = GetSubsystem<Graphics>()->GetWidth() / 2;
        int cy = GetSubsystem<Graphics>()->GetHeight() / 2;
        int w = S(11.0f), h = S(3.0f), d1 = S(19.0f), d2 = S(8.0f), d3 = S(16.0f);
        struct Seg { int x, y, w, h; };
        const Seg segs[4] = {
            { cx - d1, cy - d1, w, h },
            { cx + d2, cy - d1, w, h },
            { cx - d1, cy + d3, w, h },
            { cx + d2, cy + d3, w, h },
        };
        for (int i = 0; i < 4; ++i) {
            BorderImage* bar = root->CreateChild<BorderImage>();
            bar->SetSize(segs[i].w, segs[i].h);
            bar->SetPosition(segs[i].x, segs[i].y);
            bar->SetColor(Color(1.0f, 1.0f, 1.0f, 0.0f));
            bar->SetBlendMode(BLEND_ADD);
            hitMarkerBars_.Push(SharedPtr<UIElement>(bar));
        }
    }

    // Четыре широкие полосы-«дуги» вокруг прицела. Вспыхивает та, со стороны
    // которой прилетело — стандарт жанра, без него игрок не понимает, куда бежать.
    void CreateDamageDirectionArcs() {
        auto* ui = GetSubsystem<UI>();
        auto* root = ui->GetRoot();
        const int sw = GetSubsystem<Graphics>()->GetWidth();
        const int sh = GetSubsystem<Graphics>()->GetHeight();
        const int cx = sw / 2, cy = sh / 2;
        const int thick = S(26.0f), len = S(260.0f), gap = S(96.0f);
        struct Geo { int x, y, w, h; };
        const Geo geo[4] = {
            { cx - len / 2, cy - gap - thick, len, thick },   // 0 сверху (удар спереди)
            { cx + gap,     cy - len / 2,     thick, len },   // 1 справа
            { cx - len / 2, cy + gap,         len, thick },   // 2 снизу (удар в спину)
            { cx - gap - thick, cy - len / 2, thick, len },   // 3 слева
        };
        for (int i = 0; i < 4; ++i) {
            BorderImage* arc = root->CreateChild<BorderImage>();
            arc->SetSize(geo[i].w, geo[i].h);
            arc->SetPosition(geo[i].x, geo[i].y);
            arc->SetColor(Color(1.0f, 0.16f, 0.12f, 0.0f));
            arc->SetBlendMode(BLEND_ADD);
            dmgDirArc_[i] = SharedPtr<BorderImage>(arc);
        }
    }

    // Вспыхнуть сектором по направлению источника урона.
    // sourcePos — откуда прилетело; секторы считаем в плоскости XZ относительно
    // взгляда игрока, поэтому разворот мышью сразу «двигает» подсветку.
    void FlashDamageDirection(const Vector3& sourcePos) {
        if (!cameraNode_) return;
        const Vector3 toSrc = sourcePos - cameraNode_->GetPosition();
        const float srcAngle = atan2f(toSrc.x_, toSrc.z_);      // 0 = вперёд (+Z)
        const float rel = srcAngle - yaw_;                       // относительно взгляда
        // Приводим к [-pi, pi]
        float a = fmodf(rel + 3.14159265f * 3.0f, 6.2831853f) - 3.14159265f;
        const float deg = a * 57.29578f;
        int sector;
        if (deg >= -45.0f && deg < 45.0f)        sector = 0;   // спереди
        else if (deg >= 45.0f && deg < 135.0f)   sector = 1;   // справа
        else if (deg >= 135.0f || deg < -135.0f) sector = 2;   // сзади
        else                                      sector = 3;   // слева
        dmgDirSector_ = sector;
        dmgDirTimer_ = 1.0f;
    }

    void UpdateDamageDirectionArcs(float dt) {
        if (dmgDirTimer_ > 0.0f) dmgDirTimer_ = Max(0.0f, dmgDirTimer_ - dt);
        const float a = Feel::DamageFlashAlpha(1.0f - dmgDirTimer_);
        for (int i = 0; i < 4; ++i) {
            if (!dmgDirArc_[i]) continue;
            const bool active = (dmgDirTimer_ > 0.0f && i == dmgDirSector_);
            dmgDirArc_[i]->SetColor(active ? Color(1.0f, 0.20f, 0.14f, a * 0.85f)
                                           : Color(0.0f, 0.0f, 0.0f, 0.0f));
        }
    }

    bool hitWasHeadshot_ = false;
    void ShowHitMarker(bool kill, bool headshot = false) {
        hitMarkerTimer_ = (kill || headshot) ? 0.30f : 0.16f;
        if (kill) hitKillTimer_ = 0.30f;
        hitWasHeadshot_ = headshot;
    }

    void UpdateDamageDirectionDraw(float dt) { UpdateDamageDirectionArcs(dt); }

    void UpdateHitMarker(float dt) {
        Color c(0.0f, 0.0f, 0.0f, 0.0f);
        if (hitMarkerTimer_ > 0.0f) {
            hitMarkerTimer_ -= dt;
            float a = Clamp(hitMarkerTimer_ / 0.16f, 0.0f, 1.0f);
            bool kill = hitKillTimer_ > 0.0f;
            if (kill) hitKillTimer_ -= dt;
            if (hitWasHeadshot_) c = Color(1.0f, 0.86f, 0.18f, a); // золотой маркер критического хэдшота!
            else c = kill ? Color(1.0f, 0.25f, 0.2f, a) : Color(1.0f, 1.0f, 1.0f, a * 0.92f);
            if (hitMarkerTimer_ <= 0.0f) hitWasHeadshot_ = false;
        }
        for (unsigned i = 0; i < (unsigned)hitMarkerBars_.Size(); ++i)
            hitMarkerBars_[i]->SetColor(c);
    }

    void UpdateLowHealthVignette(float dt) {
        (void)dt;
        float ratio = player_.maxHealth_ > 0.0f ? player_.health_ / player_.maxHealth_ : 1.0f;
        float a = 0.0f;
        if (!gameOver_ && gameMode_ == MODE_ARENA && ratio < 0.3f && ratio > 0.0f) {
            float pulseFreq = 3.0f + (0.3f - ratio) * 20.0f;
            a = (0.25f + 0.2f * sinf(timeAcc_ * pulseFreq)) * (1.0f - ratio / 0.3f);
        }
        for (unsigned i = 0; i < (unsigned)vignetteEdges_.Size(); ++i)
            vignetteEdges_[i]->SetColor(Color(1.0f, 0.05f, 0.05f, a));
    }

    void CreateGameOverPanel() {
        auto* ui = GetSubsystem<UI>();
        auto* root = ui->GetRoot();
        int sw = GetSubsystem<Graphics>()->GetWidth();
        int sh = GetSubsystem<Graphics>()->GetHeight();

        gameOverPanel_ = root->CreateChild<UIElement>("GameOverPanel");
        gameOverPanel_->SetSize(sw, sh);

        BorderImage* bg = gameOverPanel_->CreateChild<BorderImage>();
        bg->SetSize(sw, sh);
        bg->SetColor(Color(0.03f, 0.005f, 0.01f, 0.86f));

        Text* title = gameOverPanel_->CreateChild<Text>();
        title->SetFont(font_, SF(72));
        title->SetText("МИССИЯ ПРОВАЛЕНА");
        title->SetTextAlignment(HA_CENTER);
        title->SetPosition(sw / 2 - S(460), sh / 2 - S(165));
        title->SetWidth(S(920));
        title->SetColor(Color(1.0f, 0.18f, 0.14f, 1.0f));
        StyleCrispText(title, true);
        gameOverTitle_ = SharedPtr<Text>(title);

        BorderImage* goBar = gameOverPanel_->CreateChild<BorderImage>();
        goBar->SetPosition(sw / 2 - S(240), sh / 2 - S(72));
        goBar->SetSize(S(480), S(3));
        goBar->SetColor(Color(1.0f, 0.25f, 0.18f, 0.88f));

        gameOverStatsText_ = gameOverPanel_->CreateChild<Text>();
        gameOverStatsText_->SetFont(font_, SF(23));
        gameOverStatsText_->SetTextAlignment(HA_CENTER);
        gameOverStatsText_->SetPosition(sw / 2 - S(450), sh / 2 - S(46));
        gameOverStatsText_->SetWidth(S(900));
        gameOverStatsText_->SetColor(Color(0.95f, 0.92f, 0.88f, 1.0f));
        StyleCrispText(gameOverStatsText_);

        Text* hint = gameOverPanel_->CreateChild<Text>();
        hint->SetFont(font_, SF(20));
        hint->SetText("ENTER / ПРОБЕЛ — СНОВА В БОЙ   |   ESC — ГЛАВНОЕ МЕНЮ");
        hint->SetTextAlignment(HA_CENTER);
        hint->SetPosition(sw / 2 - S(450), sh / 2 + S(135));
        hint->SetWidth(S(900));
        hint->SetColor(Color(1.0f, 0.85f, 0.3f, 1.0f));
        StyleCrispText(hint);
        gameOverHint_ = SharedPtr<Text>(hint);

        gameOverPanel_->SetVisible(false);
    }

    void AnimateGameOver(float dt) {
        if (!gameOverPanel_ || !gameOverPanel_->IsVisible()) return;
        gameOverPulse_ += dt;
        if (gameOverTitle_) {
            float beat = powf(0.5f + 0.5f * sinf(gameOverPulse_ * 3.2f), 2.0f);
            gameOverTitle_->SetColor(Color(0.78f + 0.22f * beat, 0.12f + 0.08f * beat, 0.10f, 1.0f));
            if (!goBasePosSet_) { goBasePos_ = gameOverTitle_->GetPosition(); goBasePosSet_ = true; }
            gameOverTitle_->SetPosition(goBasePos_.x_ + int(sinf(gameOverPulse_ * 9.0f) * beat * S(3.0f)),
                                        goBasePos_.y_ + int(beat * S(4.0f)));
        }
        if (gameOverHint_) {
            gameOverHint_->SetColor(Color(1.0f, 0.85f, 0.3f, 0.55f + 0.45f * sinf(gameOverPulse_ * 2.4f)));
        }
    }
    
    void CreateCrosshair() {
        auto* ui = GetSubsystem<UI>();
        auto* root = ui->GetRoot();
        
        int cx = GetSubsystem<Graphics>()->GetWidth() / 2;
        int cy = GetSubsystem<Graphics>()->GetHeight() / 2;
        int dot = Max(2, S(4.0f));
        int th  = Max(2, S(2.0f));
        int len = S(10.0f);
        
        crosshairCenter_ = root->CreateChild<BorderImage>();
        crosshairCenter_->SetSize(dot, dot);
        crosshairCenter_->SetPosition(cx - dot / 2, cy - dot / 2);
        crosshairCenter_->SetColor(Color(0.25f, 1.0f, 0.72f, 0.95f));
        
        crosshairTop_ = root->CreateChild<BorderImage>();
        crosshairTop_->SetSize(th, len);
        crosshairTop_->SetPosition(cx - th / 2, cy - S(15.0f));
        crosshairTop_->SetColor(Color(0.25f, 1.0f, 0.72f, 0.85f));
        
        crosshairBottom_ = root->CreateChild<BorderImage>();
        crosshairBottom_->SetSize(th, len);
        crosshairBottom_->SetPosition(cx - th / 2, cy + S(5.0f));
        crosshairBottom_->SetColor(Color(0.25f, 1.0f, 0.72f, 0.85f));
        
        crosshairLeft_ = root->CreateChild<BorderImage>();
        crosshairLeft_->SetSize(len, th);
        crosshairLeft_->SetPosition(cx - S(15.0f), cy - th / 2);
        crosshairLeft_->SetColor(Color(0.25f, 1.0f, 0.72f, 0.85f));
        
        crosshairRight_ = root->CreateChild<BorderImage>();
        crosshairRight_->SetSize(len, th);
        crosshairRight_->SetPosition(cx + S(5.0f), cy - th / 2);
        crosshairRight_->SetColor(Color(0.25f, 1.0f, 0.72f, 0.85f));
        UpdateCrosshairColor();
    }

    void UpdateCrosshairColor() {
        Color wc = NormByteColor(WEAPON_DEFS[Clamp(currentWeapon_, 0, WEAPON_COUNT - 1)].tint);
        // Делаем оттенок перекрестия ярким и читаемым на любой стене
        Color hi(Clamp(wc.r_ * 0.65f + 0.38f, 0.25f, 1.0f),
                 Clamp(wc.g_ * 0.65f + 0.38f, 0.25f, 1.0f),
                 Clamp(wc.b_ * 0.65f + 0.38f, 0.25f, 1.0f), 0.92f);
        if (crosshairCenter_) crosshairCenter_->SetColor(Color(hi.r_, hi.g_, hi.b_, 0.98f));
        if (crosshairTop_)    crosshairTop_->SetColor(hi);
        if (crosshairBottom_) crosshairBottom_->SetColor(hi);
        if (crosshairLeft_)   crosshairLeft_->SetColor(hi);
        if (crosshairRight_)  crosshairRight_->SetColor(hi);
    }

    void CreateRadar() {
        auto* root = GetSubsystem<UI>()->GetRoot();
        radarBlips_.Clear();
        int rSize = S(154.0f);
        int rx = S(22.0f), ry = S(18.0f);

        radarBg_ = root->CreateChild<BorderImage>("RadarBg");
        radarBg_->SetPosition(rx, ry);
        radarBg_->SetSize(rSize, rSize);
        radarBg_->SetColor(Color(0.015f, 0.035f, 0.065f, 0.78f));

        int b = Max(1, S(2.0f));
        BorderImage* topE = radarBg_->CreateChild<BorderImage>(); topE->SetPosition(0, 0); topE->SetSize(rSize, b); topE->SetColor(Color(0.22f, 0.85f, 1.0f, 0.65f));
        BorderImage* botE = radarBg_->CreateChild<BorderImage>(); botE->SetPosition(0, rSize - b); botE->SetSize(rSize, b); botE->SetColor(Color(0.22f, 0.85f, 1.0f, 0.65f));
        BorderImage* lftE = radarBg_->CreateChild<BorderImage>(); lftE->SetPosition(0, 0); lftE->SetSize(b, rSize); lftE->SetColor(Color(0.22f, 0.85f, 1.0f, 0.65f));
        BorderImage* rgtE = radarBg_->CreateChild<BorderImage>(); rgtE->SetPosition(rSize - b, 0); rgtE->SetSize(b, rSize); rgtE->SetColor(Color(0.22f, 0.85f, 1.0f, 0.65f));

        BorderImage* chH = radarBg_->CreateChild<BorderImage>(); chH->SetPosition(S(8), rSize / 2); chH->SetSize(rSize - S(16), 1); chH->SetColor(Color(0.2f, 0.7f, 0.9f, 0.22f));
        BorderImage* chV = radarBg_->CreateChild<BorderImage>(); chV->SetPosition(rSize / 2, S(8)); chV->SetSize(1, rSize - S(16)); chV->SetColor(Color(0.2f, 0.7f, 0.9f, 0.22f));

        radarSweep_ = radarBg_->CreateChild<BorderImage>();
        radarSweep_->SetSize(Max(2, S(2.0f)), rSize / 2 - S(8));
        radarSweep_->SetColor(Color(0.25f, 1.0f, 0.80f, 0.35f));

        BorderImage* selfDot = radarBg_->CreateChild<BorderImage>();
        int sd = S(6.0f);
        selfDot->SetPosition(rSize / 2 - sd / 2, rSize / 2 - sd / 2);
        selfDot->SetSize(sd, sd);
        selfDot->SetColor(Color(0.35f, 1.0f, 0.95f, 1.0f));

        Text* rTitle = radarBg_->CreateChild<Text>();
        rTitle->SetFont(font_, SF(11));
        rTitle->SetText("РАДАР 110М");
        rTitle->SetPosition(S(6), rSize - S(16));
        rTitle->SetColor(Color(0.45f, 0.88f, 1.0f, 0.85f));

        for (int i = 0; i < 36; ++i) {
            BorderImage* blip = radarBg_->CreateChild<BorderImage>();
            blip->SetSize(S(5.0f), S(5.0f));
            blip->SetVisible(false);
            radarBlips_.Push(SharedPtr<BorderImage>(blip));
        }
    }

    void UpdateRadar() {
        if (!radarBg_ || !radarBg_->IsVisible() || !cameraNode_) return;
        int rSize = radarBg_->GetWidth();
        float halfR = rSize * 0.5f - S(8.0f);
        const float maxWorldR = 110.0f;
        Vector3 camPos = cameraNode_->GetPosition();
        float yawRad = -yaw_ * 0.01745329f;
        float cs = cosf(yawRad), sn = sinf(yawRad);

        if (radarSweep_) {
            float swAng = timeAcc_ * 2.6f;
            int sx = (int)(rSize * 0.5f + cosf(swAng) * halfR * 0.5f);
            int sy = (int)(rSize * 0.5f + sinf(swAng) * halfR * 0.5f);
            radarSweep_->SetPosition(sx, sy);
            radarSweep_->SetSize(S(5.0f), S(5.0f));
        }

        unsigned used = 0;
        auto placeBlip = [&](const Vector3& wp, const Color& col, int sz) {
            if (used >= (unsigned)radarBlips_.Size()) return;
            Vector3 d = wp - camPos;
            float rx =  d.x_ * cs - d.z_ * sn;
            float rz =  d.x_ * sn + d.z_ * cs;
            float dist = sqrtf(rx * rx + rz * rz);
            if (dist > maxWorldR) { rx = rx / dist * maxWorldR; rz = rz / dist * maxWorldR; }
            int px = (int)(rSize * 0.5f + (rx / maxWorldR) * halfR) - sz / 2;
            int py = (int)(rSize * 0.5f - (rz / maxWorldR) * halfR) - sz / 2;
            BorderImage* b = radarBlips_[used++];
            b->SetPosition(px, py);
            b->SetSize(sz, sz);
            b->SetColor(col);
            b->SetVisible(true);
        };

        for (unsigned i = 0; i < (unsigned)enemies_.Size(); ++i) {
            if (!enemies_[i].alive_ || !enemies_[i].node_) continue;
            EnemyType et = enemies_[i].type_;
            Color ec = (et == E_BOSS)     ? Color(1.0f, 0.85f, 0.15f, 1.0f)
                     : (et == E_KAMIKAZE) ? Color(1.0f, 0.50f, 0.10f, 1.0f)
                     : (et == E_DRONE)    ? Color(0.35f, 0.90f, 1.0f, 1.0f)
                                          : Color(1.0f, 0.22f, 0.22f, 0.95f);
            placeBlip(enemies_[i].node_->GetPosition(), ec, (et == E_BOSS) ? S(9.0f) : S(5.5f));
        }
        for (unsigned i = 0; i < (unsigned)turrets_.Size(); ++i) {
            if (turrets_[i].ttl_ > 0.0f)
                placeBlip(turrets_[i].pos_, Color(0.15f, 1.0f, 0.72f, 1.0f), S(6.5f));
        }
        for (unsigned i = 0; i < (unsigned)pickups_.Size(); ++i) {
            if (pickups_[i].respawn_ > 0.0f) continue;
            Color pc = (pickups_[i].type_ == 0) ? Color(0.25f, 1.0f, 0.45f, 0.85f)
                     : (pickups_[i].type_ == 2) ? Color(0.25f, 0.85f, 1.0f, 0.85f)
                     : (pickups_[i].type_ == 3) ? Color(1.0f, 0.35f, 0.95f, 0.95f)
                                                : Color(1.0f, 0.85f, 0.25f, 0.80f);
            placeBlip(pickups_[i].home_, pc, S(4.5f));
        }
        for (unsigned i = used; i < (unsigned)radarBlips_.Size(); ++i)
            radarBlips_[i]->SetVisible(false);
    }

    int CountUnlockedAchievements() const {
        return Cyber::CountUnlockedAchievements(achievementsMask_);
    }

    void CreateAchievementToastHUD() {
        auto* root = GetSubsystem<UI>()->GetRoot();
        int sw = GetSubsystem<Graphics>()->GetWidth();
        int w = S(460), h = S(62);
        achievToastBg_ = root->CreateChild<BorderImage>("AchievToastBg");
        achievToastBg_->SetPosition(sw / 2 - w / 2, S(20));
        achievToastBg_->SetSize(w, h);
        achievToastBg_->SetColor(Color(0.08f, 0.06f, 0.01f, 0.92f));
        achievToastBg_->SetPriority(850);
        achievToastBg_->SetVisible(false);

        BorderImage* topLine = achievToastBg_->CreateChild<BorderImage>();
        topLine->SetPosition(0, 0);
        topLine->SetSize(w, Max(2, S(2.5f)));
        topLine->SetColor(Color(1.0f, 0.86f, 0.22f, 1.0f));

        achievToastText_ = achievToastBg_->CreateChild<Text>();
        achievToastText_->SetFont(font_, SF(15));
        achievToastText_->SetTextAlignment(HA_CENTER);
        achievToastText_->SetPosition(S(10), S(9));
        achievToastText_->SetWidth(w - S(20));
        achievToastText_->SetColor(Color(1.0f, 0.90f, 0.32f, 1.0f));
        StyleCrispText(achievToastText_, true);
    }

    void UnlockAchievement(int bitIdx, const String& title) {
        if (bitIdx < 0 || bitIdx >= Cyber::TOTAL_ACHIEVEMENTS) return;
        if (achievementsMask_ & (1 << bitIdx)) return;
        achievementsMask_ |= (1 << bitIdx);
        player_.score_ += 250;
        credits_ += 50;
        MarkSettingsDirty();
        UpdateScoreDisplay();
        PushKillFeed("◆ ДОСТИЖЕНИЕ: " + title);
        if (soundSource_ && achievementSound_) {
            soundSource_->SetGain(SfxGain(0.92f));
            soundSource_->Play(achievementSound_);
        }
        if (achievToastBg_ && achievToastText_) {
            achievToastText_->SetText("◆ ДОСТИЖЕНИЕ ОТКРЫТО (" + String(CountUnlockedAchievements()) + "/" +
                                      String(Cyber::TOTAL_ACHIEVEMENTS) + ")\n" + title + "  [+250 ОЧК / +50 КР]");
            achievToastBg_->SetVisible(true);
            achievToastTimer_ = 4.2f;
        }
    }

    void UpdateAchievementToast(float dt) {
        if (achievToastTimer_ <= 0.0f) return;
        achievToastTimer_ -= dt;
        if (achievToastBg_) {
            if (achievToastTimer_ <= 0.0f) {
                achievToastBg_->SetVisible(false);
            } else {
                float a = Clamp(achievToastTimer_ / 0.6f, 0.0f, 1.0f);
                achievToastBg_->SetOpacity(a);
            }
        }
    }

    void CreateTelemetryHUD() {
        auto* root = GetSubsystem<UI>()->GetRoot();
        int sw = GetSubsystem<Graphics>()->GetWidth();
        telemetryBg_ = root->CreateChild<BorderImage>("TelemetryBg");
        telemetryBg_->SetPosition(sw - S(350), S(92));
        telemetryBg_->SetSize(S(330), S(142));
        telemetryBg_->SetColor(Color(0.01f, 0.025f, 0.045f, 0.80f));
        telemetryBg_->SetVisible(showTelemetry_);

        telemetryText_ = telemetryBg_->CreateChild<Text>();
        telemetryText_->SetFont(font_, SF(13));
        telemetryText_->SetPosition(S(10), S(8));
        telemetryText_->SetColor(Color(0.55f, 0.95f, 1.0f, 0.95f));
        StyleCrispText(telemetryText_);
    }

    // Urho3D Text::SetText() ВСЕГДА перестраивает геометрию текста (DecodeToUnicode +
    // UpdateText), даже если строка не изменилась. HUD вызывал его каждый кадр для
    // телеметрии, патронов, HP, счёта и баффов — это десятки перестроек вершин в
    // секунду и заметные просадки FPS в бою. Теперь сравниваем строку/цвет и
    // выходим, если менять нечего.
    static bool SetTextIfChanged(Text* t, const String& text) {
        if (!t) return false;
        if (t->GetText() == text) return false;
        t->SetText(text);
        return true;
    }

    static void SetColorIfChanged(UIElement* e, const Color& c) {
        if (e && e->GetColorAttr() != c) e->SetColor(c);
    }

    // Авто-адаптация качества: замеряем средний кадр за 2 секунды и, если игра
    // стабильно не держит ~45 FPS, аккуратно снимаем нагрузку (SSAO -> 2K-тени ->
    // MSAA -> пресет). Раньше при 4K-пресете на слабой видеокарте игрок получал
    // «лагает» и должен был сам лезть в F9. Один шаг за раз, не чаще раза в 2 с,
    // и никогда не трогаем настройки вверх — чтобы не было «качелей».
    void UpdateAdaptiveQuality(float dt) {
        if (!adaptiveQuality_ || loadingScreenActive_ || inMenu_ || paused_) { perfAccum_ = 0.0f; perfFrames_ = 0; return; }
        perfAccum_ += dt;
        perfFrames_++;
        if (perfAccum_ < 2.0f) return;
        float avgMs = (perfAccum_ / (float)Max(1u, perfFrames_)) * 1000.0f;
        perfAccum_ = 0.0f; perfFrames_ = 0;

        constexpr int MAX_STEPS = 4;
        if (avgMs < 22.0f || adaptiveTier_ >= MAX_STEPS) return;   // >45 FPS — не вмешиваемся

        adaptiveTier_++;
        String step;
        if (gfxSsao_) { gfxSsao_ = false; step = "SSAO4K выключен"; }
        else if (gfxShadowIdx_ >= 2) { gfxShadowIdx_ = 1; step = "тени 2K"; }
        else if (gfxMsaaIdx_ >= 2) { gfxMsaaIdx_ = 1; step = "MSAA 2x"; }
        else if (gfxQualityIdx_ >= 2) { gfxQualityIdx_ = 1; ApplyQualityPresetDefaults(); step = "пресет ВЫСОКИЙ"; }
        else if (gfxShadowIdx_ > 0) { gfxShadowIdx_ = 0; step = "тени выключены"; }
        else if (gfxGlowIdx_ > 0) { gfxGlowIdx_ = 0; step = "bloom выключен"; }
        else { adaptiveTier_ = MAX_STEPS; return; }

        ApplyGraphicsSettings();
        if (sunLight_) ConfigureSunShadows();
        SyncPostProcessParams();
        ShowMessage("Адаптивное качество (" + String((int)(1000.0f / Max(1.0f, avgMs))) + " FPS): " + step + "  [F7]");
    }

    void UpdateTelemetry(float dt) {
        if (!telemetryBg_ || !telemetryText_) return;
        bool vis = showTelemetry_ && !loadingScreenActive_;
        telemetryBg_->SetVisible(vis);
        if (!vis) return;
        auto* gfx = GetSubsystem<Graphics>();
        auto* ren = GetSubsystem<Renderer>();

        // FPS считаем по ОКНУ (0.25 с), а не по одному кадру: мгновенный 1/dt
        // скачет ±30% и обновлял текст почти каждый кадр.
        telemetryAccum_ += dt;
        telemetryFrames_++;
        telemetryMinMs_ = (telemetryMinMs_ <= 0.0f) ? dt * 1000.0f : Min(telemetryMinMs_, dt * 1000.0f);
        if (telemetryAccum_ < 0.25f) return;
        float avgMs = (telemetryAccum_ / (float)Max(1u, telemetryFrames_)) * 1000.0f;
        int fps = avgMs > 1e-4f ? (int)(1000.0f / avgMs + 0.5f) : 0;
        float worstMs = telemetryMinMs_;
        telemetryAccum_ = 0.0f; telemetryFrames_ = 0; telemetryMinMs_ = 0.0f;

        static const char* qNames[4] = { "LOW", "MED", "HIGH PBR", "4K ULTRA PBR" };
        String info =
            "TELEMETRY [F3]\n"
            "FPS: " + String(fps) + "  (" + String(avgMs, 1) + " ms, худший " + String(worstMs, 1) + ")\n"
            "RES: " + String(gfx->GetWidth()) + "x" + String(gfx->GetHeight()) +
            "  MSAA: " + String(gfx->GetMultiSample()) + "x\n"
            "PRESET: " + String(qNames[Clamp(gfxQualityIdx_, 0, 3)]) +
            (gpuTier_ != Perf::TIER_UNKNOWN ? String("  [") + Perf::TierName(gpuTier_) + "]" : String()) + "\n"
            "POST: " + String(gfxSsao_ ? "SSAO4K " : "") + String(gfxGlowIdx_ > 0 ? "BLOOM " : "") +
            String("ACES ") + String(gfxSharpen_ ? "CAS4K " : "") + String(gfxFxaa_ ? "FXAA" : "") + "\n"
            "SHADOW: " + String(gfxShadowIdx_ > 0 ? "on" : "off") + " normal-offset\n"
            "TRIS: " + String(ren ? ren->GetNumPrimitives() : 0) +
            "  BATCHES: " + String(ren ? ren->GetNumBatches() : 0);
        // ── Позиция и «в геометрии ли я» ─────────────────────────────────
        // Без этих двух чисел спор «я провалился в стену» неразрешим: игрок
        // не может сказать, ГДЕ именно это было, а я не могу воспроизвести.
        // Формат печатается всегда (копируется из окна телеметрии).
        if (cameraNode_) {
            const Vector3 cp = cameraNode_->GetPosition();
            const Vector3 feet(cp.x_, cp.y_ - eyeHeight_, cp.z_);
            const float ph = isCrouching_ ? GameConstants::PLAYER_HEIGHT_CROUCH
                                          : GameConstants::PLAYER_HEIGHT;
            const bool inGeom = BlockedLite(Vector3(feet.x_, feet.y_ + 0.40f, feet.z_), 0.35f,
                                            Collision::STATIC_MASK | Collision::BARREL_MASK)
                             || BlockedLite(Vector3(feet.x_, feet.y_ + ph - 0.45f, feet.z_), 0.35f,
                                            Collision::STATIC_MASK | Collision::BARREL_MASK);
            info += String("\nPOS: ") + String(cp.x_, 1) + " " + String(cp.y_, 1) + " " + String(cp.z_, 1) +
                    "  коллайдеров: " + String((int)colliders_.Size()) +
                    (inGeom ? "  [!! В ГЕОМЕТРИИ — BACKSPACE]" : "");
        }

        // Диагностика казино: ступень качества и что даст слияние статики.
        // Полезно и игроку («почему снялось кино»), и мне: видно, что лаги
        // не от геометрии, а от пост-обработки.
        if (casinoOpen_ || casinoBatchCalls_ > 0) {
            static const char* tierNames[4] = { "КИНО", "ВЫСОКОЕ", "СРЕДНЕЕ", "БЫСТРОЕ" };
            info += String("\nCASINO: ") + tierNames[Clamp(casinoTier_, 0, 3)] +
                    "  пост-проходов: " + String(CasinoPerf::PostPasses(casinoTier_, gfxMsaaIdx_ > 0)) +
                    "  света: " + String(CasinoPerf::LightCount(casinoTier_));
            if (casinoBatchCalls_ > 0) {
                info += "  объекты: " + String(casinoBatchCalls_) +
                        "  батчинг сэкономит: " + String(casinoBatchSaved_);
            }
        }

        // ── Строка ввода и мониторов ──────────────────────────────────────
        // Без неё спор «клава не работает» неразрешим: издалека не видно,
        // в фокусе окно или нет, и забрал ли движок мышь. Эти четыре флага
        // однозначно показывают, где обрыв: фокус у WM, фокус внутри Urho3D,
        // режим мыши и размер окна относительно монитора.
        {
            auto* input = GetSubsystem<Input>();
            WindowMonitor::Display display;
            const bool haveLayout = WindowMonitor::Query(display);
            info += "\nINPUT: " + String(input && input->HasFocus() ? "focus" : "NO-FOCUS") +
                    "  WM: " + String(WindowMonitor::HasFocus() ? "focus" : "NO-FOCUS") +
                    "  MOUSE: " + String(input && input->GetMouseMode() == MM_RELATIVE ? "REL" :
                                       (input && input->GetMouseMode() == MM_ABSOLUTE ? "ABS" : "FREE")) +
                    (input && input->IsMouseVisible() ? "+vis" : "+hid");
            if (haveLayout) {
                info += "\nMONITORS: " + String(display.count) +
                        "  on #" + String(display.current + 1) +
                        "  screen " + String(display.desktop.w) + "x" + String(display.desktop.h) +
                        "  window " + String(gfx->GetWidth()) + "x" + String(gfx->GetHeight());
                if (gfx->GetWidth() > display.desktop.w + 2)
                    info += "  ⚠ ШИРЕ ЭКРАНА";
                // Склейка драйвером (Surround/Eyefinity) выглядит как один
                // «монитор» огромной ширины — это и есть «3480 пикселей».
                if (MonitorLayout::Diagnose(display.count, display.desktop.w,
                                            display.desktop.h).stitched)
                    info += "  ⚠ ЭКРАНЫ ОБЪЕДИНЕНЫ ДРАЙВЕРОМ";
                // Клавиши: показываем сканкод последнего нажатия. Если игрок
                // нажимает P, а тут 0 — значит SDL вообще не отдаёт клавиши,
                // и проблема не в раскладке.
                if (lastScanCode_ != 0)
                    info += "\nKEY: scan " + String((int)lastScanCode_) +
                            "  code " + String(lastKeyCode_);
            }
        }
        SetTextIfChanged(telemetryText_, info);
    }

    void SpawnFloatingDamage(const Vector3& worldPos, int dmg, bool crit) {
        if (dmg <= 0 || !font_) return;
        auto* root = GetSubsystem<UI>()->GetRoot();
        if (floatingDmgs_.Size() >= 24) {
            if (floatingDmgs_[0].label_) floatingDmgs_[0].label_->Remove();
            floatingDmgs_.Erase(0);
        }
        Text* t = root->CreateChild<Text>();
        t->SetFont(font_, crit ? SF(26) : SF(19));
        t->SetText(crit ? ("◆ " + String(dmg) + " КРИТ!") : ("-" + String(dmg)));
        t->SetColor(crit ? Color(1.0f, 0.88f, 0.18f, 1.0f) : Color(1.0f, 0.96f, 0.92f, 0.95f));
        StyleCrispText(t, crit);

        FloatingDmg fd;
        fd.label_ = SharedPtr<Text>(t);
        fd.worldPos_ = worldPos;
        fd.vel_ = Vector3(((RandMod(100)) - 50) * 0.012f, 1.55f + (crit ? 0.5f : 0.0f), 0.0f);
        fd.life_ = crit ? 1.05f : 0.75f;
        fd.maxLife_ = fd.life_;
        fd.crit_ = crit;
        floatingDmgs_.Push(fd);
    }

    void UpdateFloatingDamages(float dt) {
        Camera* cam = cameraNode_ ? cameraNode_->GetComponent<Camera>() : nullptr;
        auto* gfx = GetSubsystem<Graphics>();
        for (unsigned i = floatingDmgs_.Size(); i-- > 0; ) {
            FloatingDmg& fd = floatingDmgs_[i];
            fd.life_ -= dt;
            if (fd.life_ <= 0.0f || !fd.label_ || !cam || !gfx) {
                if (fd.label_) fd.label_->Remove();
                floatingDmgs_.Erase(i);
                continue;
            }
            fd.worldPos_ += fd.vel_ * dt;
            Vector3 toPt = fd.worldPos_ - cameraNode_->GetWorldPosition();
            if (toPt.DotProduct(cameraNode_->GetWorldDirection()) <= 0.1f) {
                fd.label_->SetVisible(false);
                continue;
            }
            Vector2 sp = cam->WorldToScreenPoint(fd.worldPos_);
            int px = (int)(sp.x_ * gfx->GetWidth()) - fd.label_->GetWidth() / 2;
            int py = (int)(sp.y_ * gfx->GetHeight()) - fd.label_->GetHeight() / 2;
            fd.label_->SetPosition(px, py);
            fd.label_->SetVisible(!inMenu_ && !paused_ && !photoMode_);
            float a = Clamp(fd.life_ / (fd.maxLife_ * 0.45f), 0.0f, 1.0f);
            Color c = fd.crit_ ? Color(1.0f, 0.88f, 0.18f, a) : Color(1.0f, 0.96f, 0.92f, a);
            fd.label_->SetColor(c);
        }
    }
    
    void CreateHUD() {
        auto* ui = GetSubsystem<UI>();
        auto* root = ui->GetRoot();
        
        int sw = GetSubsystem<Graphics>()->GetWidth();
        int sh = GetSubsystem<Graphics>()->GetHeight();
        int barW = S(HUD_BAR_W);
        int barH = S(10.0f);
        
        ammoText_ = root->CreateChild<Text>();
        ammoText_->SetFont(font_, SF(24));
        ammoText_->SetTextAlignment(HA_RIGHT);
        ammoText_->SetPosition(sw - S(24), sh - S(74));
        ammoText_->SetColor(Color(1.0f, 0.90f, 0.25f, 1.0f));
        StyleCrispText(ammoText_);
        
        healthText_ = root->CreateChild<Text>();
        healthText_->SetFont(font_, SF(23));
        healthText_->SetPosition(S(24), sh - S(86));
        healthText_->SetColor(Color(0.25f, 1.0f, 0.45f, 1.0f));
        StyleCrispText(healthText_);
        
        scoreText_ = root->CreateChild<Text>();
        scoreText_->SetFont(font_, SF(23));
        scoreText_->SetTextAlignment(HA_RIGHT);
        scoreText_->SetPosition(sw - S(24), S(18));
        scoreText_->SetColor(Color(1.0f, 1.0f, 1.0f, 1.0f));
        StyleCrispText(scoreText_);
        
        accuracyText_ = root->CreateChild<Text>();
        accuracyText_->SetFont(font_, SF(16));
        accuracyText_->SetTextAlignment(HA_RIGHT);
        accuracyText_->SetPosition(sw - S(24), S(68));
        accuracyText_->SetColor(Color(0.68f, 0.88f, 1.0f, 0.95f));
        StyleCrispText(accuracyText_);
        
        messageText_ = root->CreateChild<Text>();
        messageText_->SetFont(font_, SF(20));
        messageText_->SetTextAlignment(HA_CENTER);
        messageText_->SetPosition(sw / 2 - S(480), sh / 2 + S(65));
        messageText_->SetWidth(S(960));
        messageText_->SetWordwrap(true);
        messageText_->SetColor(Color(1.0f, 1.0f, 1.0f, 0.0f));
        StyleCrispText(messageText_);
        messageText_->SetEnabled(false);

        hudPanelBg_ = root->CreateChild<BorderImage>("HudWeaponPanel");
        hudPanelBg_->SetSize(S(320), S(50));
        hudPanelBg_->SetPosition(sw / 2 - S(160), sh - S(72));
        hudPanelBg_->SetColor(Color(0.02f, 0.045f, 0.08f, 0.72f));

        weaponNameText_ = root->CreateChild<Text>();
        weaponNameText_->SetFont(font_, SF(17));
        weaponNameText_->SetTextAlignment(HA_CENTER);
        weaponNameText_->SetPosition(sw / 2 - S(155), sh - S(64));
        weaponNameText_->SetWidth(S(310));
        weaponNameText_->SetColor(Color(1.0f, 0.86f, 0.30f, 1.0f));
        StyleCrispText(weaponNameText_);
        weaponNameText_->SetText(String(WEAPON_DEFS[currentWeapon_].name) + "  •  " + String(SKIN_DEFS[currentSkin_].name));

        hudDashBarBg_ = root->CreateChild<BorderImage>("DashBarBg");
        hudDashBarBg_->SetSize(S(240), S(5));
        hudDashBarBg_->SetPosition(sw / 2 - S(120), sh - S(18));
        hudDashBarBg_->SetColor(Color(0.05f, 0.08f, 0.12f, 0.70f));

        hudDashBarFill_ = root->CreateChild<BorderImage>("DashBarFill");
        hudDashBarFill_->SetSize(S(240), S(5));
        hudDashBarFill_->SetPosition(sw / 2 - S(120), sh - S(18));
        hudDashBarFill_->SetColor(Color(0.25f, 0.92f, 1.0f, 0.95f));

        statusBuffText_ = root->CreateChild<Text>();
        statusBuffText_->SetFont(font_, SF(16));
        statusBuffText_->SetTextAlignment(HA_CENTER);
        statusBuffText_->SetPosition(sw / 2 - S(260), sh - S(100));
        statusBuffText_->SetWidth(S(520));
        statusBuffText_->SetColor(Color(1.0f, 0.45f, 0.95f, 1.0f));
        StyleCrispText(statusBuffText_, true);

        waveBanner_ = root->CreateChild<Text>();
        waveBanner_->SetFont(font_, SF(52));
        waveBanner_->SetTextAlignment(HA_CENTER);
        waveBanner_->SetPosition(sw / 2 - S(450), (int)(sh * 0.20f));
        waveBanner_->SetWidth(S(900));
        waveBanner_->SetColor(Color(1.0f, 0.85f, 0.25f, 0.0f));
        StyleCrispText(waveBanner_, true);
        waveBanner_->SetEnabled(false);

        bossBarBg_ = root->CreateChild<BorderImage>("BossBarBg");
        bossBarBg_->SetSize(S(640), S(20));
        bossBarBg_->SetPosition(sw / 2 - S(320), S(28));
        bossBarBg_->SetColor(Color(0.05f, 0.02f, 0.03f, 0.82f));

        bossBarFill_ = root->CreateChild<BorderImage>("BossBarFill");
        bossBarFill_->SetSize(S(640), S(20));
        bossBarFill_->SetPosition(sw / 2 - S(320), S(28));
        bossBarFill_->SetColor(Color(0.95f, 0.22f, 0.25f, 1.0f));

        bossBarText_ = root->CreateChild<Text>();
        bossBarText_->SetFont(font_, SF(16));
        bossBarText_->SetTextAlignment(HA_CENTER);
        bossBarText_->SetPosition(sw / 2 - S(320), S(6));
        bossBarText_->SetWidth(S(640));
        bossBarText_->SetText("КИБЕР-ИНДЮК БОСС");
        bossBarText_->SetColor(Color(1.0f, 0.92f, 0.92f, 1.0f));
        StyleCrispText(bossBarText_);

        killFeedText_ = root->CreateChild<Text>();
        killFeedText_->SetFont(font_, SF(15));
        killFeedText_->SetPosition(S(24), S(210));
        killFeedText_->SetWidth(S(540));
        killFeedText_->SetWordwrap(false);
        killFeedText_->SetColor(Color(0.95f, 0.95f, 0.82f, 0.90f));
        StyleCrispText(killFeedText_);

        hudHpBarBg_ = root->CreateChild<BorderImage>("HpBarBg");
        hudHpBarBg_->SetSize(barW, barH);
        hudHpBarBg_->SetPosition(S(24), sh - S(30));
        hudHpBarBg_->SetColor(Color(0.04f, 0.06f, 0.10f, 0.78f));

        hudHpBarFill_ = root->CreateChild<BorderImage>("HpBarFill");
        hudHpBarFill_->SetSize(barW, barH);
        hudHpBarFill_->SetPosition(S(24), sh - S(30));
        hudHpBarFill_->SetColor(Color(0.22f, 0.96f, 0.42f, 1.0f));

        hudArmorBarBg_ = root->CreateChild<BorderImage>("ArmorBarBg");
        hudArmorBarBg_->SetSize(barW, S(7.0f));
        hudArmorBarBg_->SetPosition(S(24), sh - S(44));
        hudArmorBarBg_->SetColor(Color(0.04f, 0.06f, 0.12f, 0.78f));

        hudArmorBarFill_ = root->CreateChild<BorderImage>("ArmorBarFill");
        hudArmorBarFill_->SetSize(barW / 2, S(7.0f));
        hudArmorBarFill_->SetPosition(S(24), sh - S(44));
        hudArmorBarFill_->SetColor(Color(0.24f, 0.82f, 1.0f, 1.0f));

        hudAmmoBarBg_ = root->CreateChild<BorderImage>("AmmoBarBg");
        hudAmmoBarBg_->SetSize(barW, barH);
        hudAmmoBarBg_->SetPosition(sw - S(24) - barW, sh - S(30));
        hudAmmoBarBg_->SetColor(Color(0.04f, 0.06f, 0.10f, 0.78f));

        hudAmmoBarFill_ = root->CreateChild<BorderImage>("AmmoBarFill");
        hudAmmoBarFill_->SetSize(barW, barH);
        hudAmmoBarFill_->SetPosition(sw - S(24) - barW, sh - S(30));
        hudAmmoBarFill_->SetColor(Color(1.0f, 0.85f, 0.25f, 1.0f));

        helpText_ = root->CreateChild<Text>();
        helpText_->SetFont(font_, SF(13));
        helpText_->SetText("[ALT] Рывок  •  [Z] Крюк  •  [X] Орбита  •  [G] Граната  •  [T] Турель  •  [B] Перки  •  [P] Баня  •  [F1] Справка");
        helpText_->SetPosition(S(24), S(182));
        helpText_->SetColor(Color(0.75f, 0.88f, 0.98f, 0.82f));
        StyleCrispText(helpText_);

        UpdateAmmoDisplay();
        UpdateHealthDisplay();
        UpdateScoreDisplay();
        UpdateAccuracyDisplay();
    }
    
    // =========================================================================
    // HUD-фичи: лента событий, баннер волны, полоса босса
    // =========================================================================

    // 95 -> "1:35"
    String FormatTime(float seconds) {
        int total = (int)Max(0.0f, seconds);
        int m = total / 60;
        int sec = total % 60;
        return String(m) + ":" + (sec < 10 ? "0" : "") + String(sec);
    }

    void RefreshKillFeedText() {
        if (!killFeedText_) return;
        String txt;
        for (unsigned i = 0; i < (unsigned)killFeed_.Size(); ++i)
            txt += killFeed_[i].text_ + "\n";
        killFeedText_->SetText(txt);
    }

    // Новые события идут сверху, список держим коротким (5 строк)
    void PushKillFeed(const String& text) {
        FeedEntry e; e.text_ = text; e.ttl_ = 4.5f;
        killFeed_.Push(e);
        for (unsigned i = killFeed_.Size() - 1; i > 0; --i)
            killFeed_[i] = killFeed_[i - 1];
        killFeed_[0] = e;
        if (killFeed_.Size() > 5) killFeed_.Resize(5);
        RefreshKillFeedText();
    }

    void UpdateKillFeed(float dt) {
        if (killFeed_.Empty()) return;
        bool changed = false;
        for (unsigned i = 0; i < (unsigned)killFeed_.Size(); ++i) {
            killFeed_[i].ttl_ -= dt;
            if (killFeed_[i].ttl_ <= 0.0f) changed = true;
        }
        if (changed) {
            Vector<FeedEntry> keep;
            float minTtl = 99.0f;
            for (unsigned i = 0; i < (unsigned)killFeed_.Size(); ++i) {
                if (killFeed_[i].ttl_ > 0.0f) { keep.Push(killFeed_[i]); minTtl = Min(minTtl, killFeed_[i].ttl_); }
            }
            killFeed_ = keep;
            RefreshKillFeedText();
            if (killFeedText_) {
                float a = Clamp(minTtl / 1.2f, 0.0f, 1.0f);
                killFeedText_->SetColor(Color(0.95f, 0.95f, 0.8f, 0.85f * (killFeed_.Empty() ? 0.0f : a)));
            }
        }
    }

    void ShowWaveBanner(const String& text, const Color& color) {
        waveBannerTimer_ = 2.4f;
        if (!waveBanner_) return;
        waveBanner_->SetText(text);
        waveBannerColor_ = Color(color.r_, color.g_, color.b_, 1.0f);
        waveBanner_->SetColor(waveBannerColor_);
        waveBanner_->SetEnabled(true);
    }

    void UpdateWaveBanner(float dt) {
        if (waveBannerTimer_ <= 0.0f) return;
        waveBannerTimer_ -= dt;
        if (!waveBanner_) return;
        float t = Clamp(waveBannerTimer_ / 2.4f, 0.0f, 1.0f);       // 1 -> 0
        float alpha = Min(1.0f, t * 2.5f) * Min(1.0f, (1.0f - t) * 6.0f + 0.15f);
        waveBanner_->SetColor(Color(waveBannerColor_.r_, waveBannerColor_.g_, waveBannerColor_.b_,
                                    Clamp(alpha, 0.0f, 1.0f)));
        if (waveBannerTimer_ <= 0.0f) waveBanner_->SetEnabled(false);
    }

    // Полоса здоровья босса: показывается, пока на арене жив хотя бы один индюк
    void UpdateBossBar() {
        if (!bossBarBg_ || !bossBarFill_) return;
        EnemyData* boss = nullptr;
        for (unsigned i = 0; i < (unsigned)enemies_.Size(); ++i) {
            if (enemies_[i].alive_ && enemies_[i].type_ == E_BOSS) { boss = &enemies_[i]; break; }
        }
        bool show = (boss != nullptr) && !inMenu_ && !gameOver_ && !paused_ && !banyaOpen_ && !casinoOpen_ && !arcadeOpen_ && !helpOpen_ && !perkShopOpen_ && !photoMode_;
        bossBarBg_->SetVisible(show);
        bossBarFill_->SetVisible(show);
        if (bossBarText_) bossBarText_->SetVisible(show);
        if (!show) return;
        float ratio = boss->maxHealth_ > 0.0f ? Clamp(boss->health_ / boss->maxHealth_, 0.0f, 1.0f) : 0.0f;
        bossBarFill_->SetSize((int)(S(640.0f) * ratio), S(20.0f));
        bossBarFill_->SetColor(ratio > 0.5f ? Color(0.95f, 0.30f, 0.25f, 1.0f)
                              : ratio > 0.25f ? Color(1.0f, 0.60f, 0.15f, 1.0f)
                                             : Color(1.0f, 0.20f, 0.20f, 1.0f));
        if (bossBarText_) bossBarText_->SetText("КИБЕР-ИНДЮК БОСС   " + String((int)boss->health_) + " / " + String((int)boss->maxHealth_));
    }

    void UpdateAmmoDisplay() {
        float reloadDur = Max(0.05f, WEAPON_DEFS[currentWeapon_].reloadTime);
        float reloadProg = weapon_.isReloading_
            ? Clamp(1.0f - weapon_.reloadTimer_ / reloadDur, 0.0f, 1.0f)
            : 0.0f;
        if (ammoText_) {
            String ammoStr = "ПАТРОНЫ: " + String(weapon_.currentAmmo_) + " / " + String(weapon_.reserveAmmo_);
            if (weapon_.isReloading_)
                ammoStr += "  [ПЕРЕЗАРЯДКА " + String((int)lroundf(reloadProg * 100.0f)) + "%]";
            SetTextIfChanged(ammoText_, ammoStr);
            SetColorIfChanged(ammoText_, weapon_.isReloading_ ? Color(0.32f, 0.96f, 0.90f, 1.0f)
                                : weapon_.currentAmmo_ <= 5 ? Color(1.0f, 0.22f, 0.20f, 1.0f)
                                                            : Color(1.0f, 0.90f, 0.25f, 1.0f));
        }
        if (hudAmmoBarFill_) {
            if (weapon_.isReloading_) {
                hudAmmoBarFill_->SetSize((int)(S(HUD_BAR_W) * reloadProg), S(10.0f));
                hudAmmoBarFill_->SetColor(Color(0.24f, 0.96f, 0.86f, 1.0f));
            } else {
                float ratio = WEAPON_DEFS[currentWeapon_].magSize > 0
                            ? Clamp((float)weapon_.currentAmmo_ / (float)WEAPON_DEFS[currentWeapon_].magSize, 0.0f, 1.0f)
                            : 0.0f;
                hudAmmoBarFill_->SetSize((int)(S(HUD_BAR_W) * ratio), S(10.0f));
                hudAmmoBarFill_->SetColor(ratio < 0.25f ? Color(1.0f, 0.25f, 0.2f, 1.0f)
                                                        : Color(1.0f, 0.85f, 0.25f, 1.0f));
            }
        }
    }
    
    void UpdateHealthDisplay() {
        if (healthText_) {
            String healthStr = "HP: " + String((int)player_.health_) + "  |  БРОНЯ: " + String((int)player_.armor_);
            SetTextIfChanged(healthText_, healthStr);

            float healthRatio = player_.maxHealth_ > 0.0f ? player_.health_ / player_.maxHealth_ : 0.0f;
            Color hc = (healthRatio > 0.6f) ? Color(0.25f, 1.0f, 0.45f, 1.0f)
                     : (healthRatio > 0.3f) ? Color(1.0f, 0.90f, 0.22f, 1.0f)
                                            : Color(1.0f, 0.22f, 0.20f, 1.0f);
            SetColorIfChanged(healthText_, hc);
        }
        if (hudHpBarFill_) {
            float ratio = player_.maxHealth_ > 0.0f ? Clamp(player_.health_ / player_.maxHealth_, 0.0f, 1.0f) : 0.0f;
            hudHpBarFill_->SetSize((int)(S(HUD_BAR_W) * ratio), S(10.0f));
            hudHpBarFill_->SetColor(ratio > 0.6f ? Color(0.22f, 0.96f, 0.42f, 1.0f)
                                   : ratio > 0.3f ? Color(1.0f, 0.85f, 0.2f, 1.0f)
                                                  : Color(1.0f, 0.25f, 0.2f, 1.0f));
        }
        if (hudArmorBarFill_) {
            float ar = player_.maxArmor_ > 0.0f ? Clamp(player_.armor_ / player_.maxArmor_, 0.0f, 1.0f) : 0.0f;
            hudArmorBarFill_->SetSize((int)(S(HUD_BAR_W) * ar), S(7.0f));
        }
    }

    void UpdateDashAndBuffHUD() {
        float dashMaxCd = 2.2f * powf(0.86f, (float)perkSpdLvl_);
        if (hudDashBarFill_) {
            float ready = dashCooldown_ <= 0.0f ? 1.0f : Clamp(1.0f - dashCooldown_ / Max(0.4f, dashMaxCd), 0.0f, 1.0f);
            hudDashBarFill_->SetSize((int)(S(240.0f) * ready), S(5.0f));
            hudDashBarFill_->SetColor(ready >= 0.999f ? Color(0.25f, 0.95f, 1.0f, 0.95f)
                                                      : Color(0.35f, 0.55f, 0.72f, 0.75f));
        }
        if (statusBuffText_) {
            String b;
            if (banyaBuffTier_ >= 2)      b += "◆ СМОТРЯЩИЙ (+50HP/+15%УР)  ";
            else if (banyaBuffTier_ == 1) b += "• БАННЫЙ ЗАКАЛ (+25HP)  ";
            if (overdriveTimer_ > 0.0f)
                b += "◆ ОВЕРДРАЙВ 2X (" + String(overdriveTimer_, 1) + "с)  ";
            b += (grappleCooldown_ <= 0.0f) ? "[Z] КРЮК  " : ("[Z] " + String(grappleCooldown_, 1) + "с  ");
            if (orbitalCharge_ >= 99.9f)
                b += "[!] [X] ЯЙЦЕГЕДДОН: ГОТОВ!  ";
            else
                b += "[X] ОРБИТА " + String((int)orbitalCharge_) + "%  ";
            b += (grenadeCooldown_ <= 0.0f) ? "[G] ГРАНАТА  " : ("[G] " + String(grenadeCooldown_, 1) + "с  ");
            b += (turretCooldown_ <= 0.0f)  ? "[T] ТУРЕЛЬ (100 кр.)  " : ("[T] " + String((int)turretCooldown_) + "с  ");
            b += "[B] ПЕРКИ (" + String(credits_) + " кр.)  [P] БАНЯ";
            SetTextIfChanged(statusBuffText_, b);
        }
    }
    
    void UpdateScoreDisplay() {
        if (scoreText_) {
            String s = "СЧЁТ: " + String(player_.score_) + "  |  " + String(credits_) + " кр.  |  УБИЙСТВ: " + String(player_.kills_);
            if (player_.headshots_ > 0) s += " (◆" + String(player_.headshots_) + ")";
            if (comboCount_ > 1) s += "  |  КОМБО x" + String(comboCount_);
            if (gameMode_ == MODE_ARENA && econRoundEarned_ > 0)
                s += "  |  ВОЛНА +" + String(econRoundEarned_) + " ¤";
            s += "\nРЕКОРД: " + String(highScore_) + "  |  ◆ " + String(CountUnlockedAchievements()) + "/" + String(Cyber::TOTAL_ACHIEVEMENTS);
            if (gameMode_ == MODE_ARENA) {
                int aliveEnemies = 0;
                for (unsigned i = 0; i < (unsigned)enemies_.Size(); ++i)
                    if (enemies_[i].alive_) ++aliveEnemies;
                s += "  |  ВОЛНА " + String(waveNum_) + "  •  ОСТАЛОСЬ: " + String(aliveEnemies);
                if (activeMutator_ != Cyber::MUT_STANDARD)
                    s += " [" + String(Cyber::GetMutatorInfo(activeMutator_).name) + "]";
            }
            SetTextIfChanged(scoreText_, s);
            SetColorIfChanged(scoreText_, comboCount_ > 1 ? Color(1.0f, 0.65f, 0.15f, 1.0f)
                                                          : Color(1.0f, 1.0f, 1.0f, 1.0f));
        }
    }
    
    void UpdateAccuracyDisplay() {
        if (accuracyText_) {
            SetTextIfChanged(accuracyText_, "ТОЧНОСТЬ: " + String((int)player_.GetAccuracy()) + "%");
        }
    }
    
    void ShowMessage(const String& message) {
        if (messageText_) {
            messageText_->SetText(message);
            messageText_->SetColor(Color(1.0f, 1.0f, 1.0f, 1.0f));
            messageText_->SetEnabled(true);
            messageTimer_ = 4.5f;
        }
    }

    void UpdateCrosshairSpread() {
        if (!crosshairCenter_ || !crosshairTop_ || !crosshairBottom_ || !crosshairLeft_ || !crosshairRight_) return;
        auto* gfx = GetSubsystem<Graphics>();
        if (!gfx) return;
        const int cx = gfx->GetWidth() / 2;
        const int cy = gfx->GetHeight() / 2;
        const int th = Max(2, S(2.0f));
        const int len = S(10.0f);

        float spread = WEAPON_DEFS[currentWeapon_].spread;
        spread *= (1.0f - player_.GetAccuracy() / 200.0f);
        if (isAiming_) spread *= 0.35f;
        if (isCrouching_) spread *= 0.7f;
        if (laserOn_) spread *= 0.78f;
        if (!onGround_) spread *= 1.6f;

        float gap = (10.0f + spread * 780.0f) * uiScale_;
        if (fabsf(gap - lastCrosshairGap_) < 0.5f) return;
        lastCrosshairGap_ = gap;
        int g = (int)gap;
        crosshairTop_->SetPosition(cx - th / 2, cy - g - len);
        crosshairBottom_->SetPosition(cx - th / 2, cy + g);
        crosshairLeft_->SetPosition(cx - g - len, cy - th / 2);
        crosshairRight_->SetPosition(cx + g, cy - th / 2);
    }

    // =========================================================================
    // ПАУЗА И СПРАВКА (DPI-масштаб 4K UHD)
    // =========================================================================

    void CreateHelpPanel() {
        if (!helpPanel_) {
            auto* ui = GetSubsystem<UI>();
            auto* root = ui->GetRoot();
            int sw = GetSubsystem<Graphics>()->GetWidth();
            int sh = GetSubsystem<Graphics>()->GetHeight();

            helpPanel_ = root->CreateChild<UIElement>("HelpPanel");
            helpPanel_->SetSize(sw, sh);

            BorderImage* bg = helpPanel_->CreateChild<BorderImage>();
            bg->SetSize(sw, sh);
            bg->SetColor(Color(0.01f, 0.02f, 0.04f, 0.90f));

            Text* title = helpPanel_->CreateChild<Text>();
            title->SetFont(font_, SF(40));
            title->SetText("CHIKENGUN 2.5 — ПЕРО СУДЬБЫ: СПРАВКА");
            title->SetTextAlignment(HA_CENTER);
            title->SetPosition(sw / 2 - S(540), sh / 2 - S(280));
            title->SetWidth(S(1080));
            title->SetColor(Color(1.0f, 0.85f, 0.25f, 1.0f));
            StyleCrispText(title, true);

            Text* body = helpPanel_->CreateChild<Text>();
            body->SetFont(font_, SF(18));
            body->SetPosition(sw / 2 - S(520), sh / 2 - S(215));
            body->SetWidth(S(1040));
            body->SetWordwrap(false);
            body->SetColor(Color(0.90f, 0.94f, 0.98f, 1.0f));
            StyleCrispText(body);
            body->SetText(
                "БОЕВОЕ УПРАВЛЕНИЕ 2.5 (ПЕРО СУДЬБЫ + КОЧЕТ В БАНЬКЕ)\n"
                "  WASD — движение      SHIFT — бег        SPACE — прыжок       CTRL / C — присед\n"
                "  ALT — рывок          Z — грэппл-крюк    X — орбита ЯЙЦЕГЕДДОН P — БАНЬКА СМОТРЯЩЕГО\n"
                "  V — удар крылом      G — яйце-граната   T — авто-турель      B — магазин перков\n"
                "  ЛКМ / ПКМ — огонь    R — перезарядка    1..0 — 12 стволов   [ / ] — листать\n"
                "  Q / E — PBR-скин     L — 3D лазер       I — осмотр оружия    TAB — арсенал\n"
                "  F — Тир/Арена        F2 — 4K фоторежим  F3 — телеметрия      F8 — атмосфера 4K\n"
                "  F9 — пресет графики  F7 — авто-качество (не лагает на слабом железе)\n"
                "  F10 — выбрать монитор (окно переносится на него)  F11 — окно / без рамки\n"
                "  Клавиатура молчит? Кликни в окно и нажми F3: строка INPUT покажет фокус, MONITORS — экран.\n"
                "\n"
                "ТАКТИКА, БАНЬКА СМОТРЯЩЕГО [P] И ПЕРКИ\n"
                "  • [P] «КОЧЕТ В БАНЬКЕ»: продержись 3 минуты и разгадай загадки смотрящего (14 концовок, 57 загадок)!\n"
                "    Выход с зачётом даёт кредиты (¤) и бафф «Банный закал» (+25 HP/Брони) или «Ковш Смотрящего» (+50 HP, +15% урона)!\n"
                "  • [J] «3D КАЗИНО VIP» (3D-рулетка + 3D-слоты 777, 100% рофл понарошку) и [K] «PIXEL ARCADE» (6 миниигр).\n"
                "  • [8] RAILGUN прошивает всех! [9] PLASMA рикошетит. [0] ARC CANNON цепляет стаю.\n"
                "  • CRYO LANCE вращает охлаждающие кольца, ION SAW крутит энергетический диск.\n"
                "  • Встань на ДЖАМП-ПЛАТФОРМУ или зацепись крюком [Z] для аэро-фрагов с высоты!\n"
                "  • Копи кредиты (¤) за убийства и парение в баньке — качай перки в лаборатории [B]!");

            Text* hint = helpPanel_->CreateChild<Text>();
            hint->SetFont(font_, SF(18));
            hint->SetText("F1 или ESC — закрыть справку");
            hint->SetTextAlignment(HA_CENTER);
            hint->SetPosition(sw / 2 - S(340), sh / 2 + S(255));
            hint->SetWidth(S(680));
            hint->SetColor(Color(1.0f, 0.85f, 0.3f, 1.0f));
            StyleCrispText(hint);
        }
        helpPanel_->SetVisible(true);
        helpOpen_ = true;
    }

    void ToggleHelp() {
        if (helpOpen_) {
            if (helpPanel_) helpPanel_->SetVisible(false);
            helpOpen_ = false;
        } else {
            CreateHelpPanel();
        }
        SyncMouseLock();
    }

    int GetPerkCost(int lvl) const {
        return 75 + lvl * 65;
    }

    void UpdatePerkShopDisplay() {
        if (!perkShopBody_) return;
        auto fmtRow = [&](int keyNum, const char* name, int lvl, const char* desc) -> String {
            String costStr = (lvl >= 5) ? "[МАКС. УР. 5/5]" : ("Цена: " + String(GetPerkCost(lvl)) + "¤  (Ур. " + String(lvl) + "/5)");
            return "  [" + String(keyNum) + "]  " + String(name) + "   —   " + costStr + "\n        " + String(desc) + "\n\n";
        };
        String txt = "ДОСТУПНО КИБЕР-КРЕДИТОВ:  " + String(credits_) + " кр.\n\n";
        txt += fmtRow(1, "ТИТАНОВОЕ ОПЕРЕНИЕ", perkHpLvl_,  "+25 к макс. HP и мгновенное лечение +40 HP");
        txt += fmtRow(2, "УСКОРЕННЫЙ ЗАТВОР",  perkRofLvl_, "+12% скорострельности и скорости перезарядки");
        txt += fmtRow(3, "КАЛИБР ВОЛЬФРАМ",    perkDmgLvl_, "+14% урона всему оружию, гранатам и авто-турелям");
        txt += fmtRow(4, "ТУРБО-ПРИВОДЫ",      perkSpdLvl_, "+8% скорости бега и -14% кулдауна рывка/гранаты");
        perkShopBody_->SetText(txt);
    }

    void CreatePerkShop() {
        auto* root = GetSubsystem<UI>()->GetRoot();
        int sw = GetSubsystem<Graphics>()->GetWidth();
        int sh = GetSubsystem<Graphics>()->GetHeight();

        perkShopPanel_ = root->CreateChild<UIElement>("PerkShopPanel");
        perkShopPanel_->SetSize(sw, sh);
        perkShopPanel_->SetPriority(820);

        BorderImage* bg = perkShopPanel_->CreateChild<BorderImage>();
        bg->SetSize(sw, sh);
        bg->SetColor(Color(0.008f, 0.020f, 0.042f, 0.88f));

        BorderImage* card = perkShopPanel_->CreateChild<BorderImage>();
        int cw = S(880), ch = S(470);
        card->SetPosition(sw / 2 - cw / 2, sh / 2 - ch / 2);
        card->SetSize(cw, ch);
        card->SetColor(Color(0.015f, 0.032f, 0.065f, 0.94f));

        BorderImage* topLine = perkShopPanel_->CreateChild<BorderImage>();
        topLine->SetPosition(sw / 2 - cw / 2, sh / 2 - ch / 2);
        topLine->SetSize(cw, Max(2, S(3.0f)));
        topLine->SetColor(Color(0.20f, 0.95f, 0.82f, 1.0f));

        Text* title = perkShopPanel_->CreateChild<Text>();
        title->SetFont(font_, SF(34));
        title->SetText("ЛАБОРАТОРИЯ КИБЕР-ПЕРКОВ [B]");
        title->SetTextAlignment(HA_CENTER);
        title->SetPosition(sw / 2 - S(420), sh / 2 - ch / 2 + S(22));
        title->SetWidth(S(840));
        title->SetColor(Color(1.0f, 0.86f, 0.25f, 1.0f));
        StyleCrispText(title, true);

        perkShopBody_ = perkShopPanel_->CreateChild<Text>();
        perkShopBody_->SetFont(font_, SF(18));
        perkShopBody_->SetPosition(sw / 2 - cw / 2 + S(44), sh / 2 - ch / 2 + S(88));
        perkShopBody_->SetWidth(cw - S(88));
        perkShopBody_->SetColor(Color(0.88f, 0.95f, 1.0f, 1.0f));
        StyleCrispText(perkShopBody_);

        Text* hint = perkShopPanel_->CreateChild<Text>();
        hint->SetFont(font_, SF(17));
        hint->SetText("Нажмите 1..4 для покупки улучшения   |   B или ESC — вернуться в бой");
        hint->SetTextAlignment(HA_CENTER);
        hint->SetPosition(sw / 2 - S(420), sh / 2 + ch / 2 - S(46));
        hint->SetWidth(S(840));
        hint->SetColor(Color(0.42f, 0.95f, 0.85f, 1.0f));
        StyleCrispText(hint);

        UpdatePerkShopDisplay();
        perkShopPanel_->SetVisible(false);
    }

    void TogglePerkShop() {
        if (inMenu_ || gameOver_ || loadingScreenActive_) return;
        perkShopOpen_ = !perkShopOpen_;
        if (perkShopOpen_) {
            if (!perkShopPanel_) CreatePerkShop();
            UpdatePerkShopDisplay();
            perkShopPanel_->SetVisible(true);
            SetGameHudVisible(false);
            PlayUISound();
        } else {
            if (perkShopPanel_) perkShopPanel_->SetVisible(false);
            SetGameHudVisible(!photoMode_);
            PlayUISound();
        }
        SyncMouseLock();
    }

    void BuyPerk(int idx) {
        int* lvlPtr = (idx == 0) ? &perkHpLvl_
                    : (idx == 1) ? &perkRofLvl_
                    : (idx == 2) ? &perkDmgLvl_
                                 : &perkSpdLvl_;
        if (*lvlPtr >= 5) {
            PlayEmptyClickSound();
            return;
        }
        int cost = GetPerkCost(*lvlPtr);
        if (credits_ < cost) {
            PlayEmptyClickSound();
            return;
        }
        credits_ -= cost;
        (*lvlPtr)++;
        if (idx == 0) {
            player_.maxHealth_ += 25.0f;
            player_.health_ = Min(player_.maxHealth_, player_.health_ + 40.0f);
            UpdateHealthDisplay();
        }
        if (soundSource_ && perkBuySound_) {
            soundSource_->SetGain(SfxGain(0.88f));
            soundSource_->Play(perkBuySound_);
        }
        UpdatePerkShopDisplay();
        UpdateScoreDisplay();
        UpdateDashAndBuffHUD();
        if (perkHpLvl_ + perkRofLvl_ + perkDmgLvl_ + perkSpdLvl_ >= 5)
            UnlockAchievement(7, "КИБЕР-МУТАНТ (5 улучшений перков)");
    }

    void CreatePausePanel() {
        auto* ui = GetSubsystem<UI>();
        auto* root = ui->GetRoot();
        int sw = GetSubsystem<Graphics>()->GetWidth();
        int sh = GetSubsystem<Graphics>()->GetHeight();

        pausePanel_ = root->CreateChild<UIElement>("PausePanel");
        pausePanel_->SetSize(sw, sh);

        BorderImage* bg = pausePanel_->CreateChild<BorderImage>();
        bg->SetSize(sw, sh);
        bg->SetColor(Color(0.01f, 0.02f, 0.04f, 0.78f));

        Text* title = pausePanel_->CreateChild<Text>();
        title->SetFont(font_, SF(64));
        title->SetText("ТАКТИЧЕСКАЯ ПАУЗА");
        title->SetTextAlignment(HA_CENTER);
        title->SetPosition(sw / 2 - S(460), sh / 2 - S(160));
        title->SetWidth(S(920));
        title->SetColor(Color(0.55f, 0.95f, 1.0f, 1.0f));
        StyleCrispText(title, true);

        BorderImage* bar = pausePanel_->CreateChild<BorderImage>();
        bar->SetPosition(sw / 2 - S(220), sh / 2 - S(65));
        bar->SetSize(S(440), S(3));
        bar->SetColor(Color(0.3f, 0.85f, 1.0f, 0.85f));

        Text* stats = pausePanel_->CreateChild<Text>();
        stats->SetFont(font_, SF(22));
        stats->SetTextAlignment(HA_CENTER);
        stats->SetPosition(sw / 2 - S(460), sh / 2 - S(30));
        stats->SetWidth(S(920));
        stats->SetColor(Color(0.92f, 0.95f, 0.98f, 1.0f));
        StyleCrispText(stats);
        stats->SetText("ВРЕМЯ: " + FormatTime(arenaTime_) + "\n" +
                       "СЧЁТ: " + String(player_.score_) + "   |   УБИЙСТВ: " + String(player_.kills_) +
                       " (◆" + String(player_.headshots_) + ")   |   ТОЧНОСТЬ: " + String((int)player_.GetAccuracy()) + "%\n" +
                       "РЕЖИМ: " + String(gameMode_ == MODE_ARENA ? "АРЕНА" : "ТИР") +
                       (gameMode_ == MODE_ARENA ? ("   |   ВОЛНА: " + String(waveNum_)) : String()));

        Text* hint = pausePanel_->CreateChild<Text>();
        hint->SetFont(font_, SF(20));
        hint->SetText("ESC / ENTER — продолжить   |   P — БАНЬКА   |   M — в меню   |   Q — выход");
        hint->SetTextAlignment(HA_CENTER);
        hint->SetPosition(sw / 2 - S(480), sh / 2 + S(105));
        hint->SetWidth(S(960));
        hint->SetColor(Color(1.0f, 0.85f, 0.3f, 1.0f));
        StyleCrispText(hint);

        pausePanel_->SetVisible(false);
    }

    void TogglePause() {
        if (gameOver_ || inMenu_ || loadingScreenActive_) return;
        paused_ = !paused_;
        if (paused_) {
            if (pausePanel_) { pausePanel_->Remove(); pausePanel_ = nullptr; }
            CreatePausePanel();
            if (pausePanel_) pausePanel_->SetVisible(true);
            SetGameHudVisible(false);
        } else {
            if (pausePanel_) pausePanel_->SetVisible(false);
            SetGameHudVisible(!photoMode_);
        }
        SyncMouseLock();
    }

    // =========================================================================
    // ПЕРЕСБОРКА UI ПРИ РЕСАЙЗЕ ОКНА ИЛИ СМЕНЕ 4K РАЗРЕШЕНИЯ
    // =========================================================================

    void RebuildUI() {
        if (rebuildingUI_ || loadingScreenActive_) return;
        rebuildingUI_ = true;

        RefreshUIScale();
        auto* ui = GetSubsystem<UI>();
        if (!ui) { rebuildingUI_ = false; return; }
        UIElement* root = ui->GetRoot();
        if (root) root->RemoveAllChildren();

        crosshairCenter_ = nullptr; crosshairTop_ = nullptr; crosshairBottom_ = nullptr;
        crosshairLeft_ = nullptr; crosshairRight_ = nullptr;
        ammoText_ = nullptr; healthText_ = nullptr; scoreText_ = nullptr;
        accuracyText_ = nullptr; messageText_ = nullptr;
        damageOverlay_ = nullptr;
        hitMarkerBars_.Clear();
        vignetteEdges_.Clear(); lowHealthVignette_ = nullptr;
        gameOverPanel_ = nullptr; gameOverStatsText_ = nullptr;
        gameOverTitle_ = nullptr; gameOverHint_ = nullptr;
        goBasePosSet_ = false;
        hudPanelBg_ = nullptr; helpText_ = nullptr; weaponNameText_ = nullptr;
        hudHpBarBg_ = nullptr; hudHpBarFill_ = nullptr;
        hudArmorBarBg_ = nullptr; hudArmorBarFill_ = nullptr;
        hudDashBarBg_ = nullptr; hudDashBarFill_ = nullptr;
        statusBuffText_ = nullptr;
        hudAmmoBarBg_ = nullptr; hudAmmoBarFill_ = nullptr;
        radarBg_ = nullptr; radarSweep_ = nullptr; radarBlips_.Clear();
        telemetryBg_ = nullptr; telemetryText_ = nullptr;
        floatingDmgs_.Clear();
        waveBanner_ = nullptr; bossBarBg_ = nullptr; bossBarFill_ = nullptr; bossBarText_ = nullptr;
        killFeedText_ = nullptr;
        helpPanel_ = nullptr; helpOpen_ = false;
        mainMenuPanel_ = nullptr; mainMenuItems_.Clear();
        menuTitle_ = nullptr; menuSub_ = nullptr; menuHint_ = nullptr;
        menuPlate_ = nullptr; menuAccentBar_ = nullptr;
        menuParticles_.Clear(); menuParticlePhase_.Clear(); menuParticleX_.Clear(); menuParticleSpeed_.Clear();
        menuRows_.Clear(); menuBasesSet_ = false;
        settingsPanel_ = nullptr; settingsItems_.Clear();
        armoryPanel_ = nullptr; armoryWeaponRows_.Clear(); armorySkinRows_.Clear();
        pausePanel_ = nullptr;
        deployPanel_ = nullptr; deployTitleText_ = nullptr; deployTipText_ = nullptr;
        deployBarFill_ = nullptr; deployTimer_ = 0.0f;
        achievToastBg_ = nullptr; achievToastText_ = nullptr;
        perkShopPanel_ = nullptr; perkShopBody_ = nullptr;
        ResetCasinoUIPointers();
        ResetBanyaUIPointers();
        ResetMiniAppUIPointers();

        CreateUI();
        CreateMainMenu();

        SetGameHudVisible(!inMenu_ && !gameOver_ && !paused_ && !perkShopOpen_ && !banyaOpen_ && !casinoOpen_ && !arcadeOpen_ && !photoMode_);
        if (mainMenuPanel_) mainMenuPanel_->SetVisible(inMenu_ && !banyaOpen_ && !casinoOpen_ && !arcadeOpen_);
        if (inSettings_) { CreateSettingsPanel(); if (settingsPanel_) settingsPanel_->SetVisible(true); }
        if (armoryOpen_) { CreateArmoryMenu(); if (armoryPanel_) armoryPanel_->SetVisible(true); }
        if (perkShopOpen_) { CreatePerkShop(); if (perkShopPanel_) perkShopPanel_->SetVisible(true); }
        if (banyaOpen_) { CreateBanyaPanel(); if (banyaPanel_) banyaPanel_->SetVisible(true); SyncBanyaVisuals(0.0f); }
        if (casinoOpen_) { CreateCasinoPanel(); if (casinoPanel_) casinoPanel_->SetVisible(true); UpdateCasinoVisuals(); }
        if (arcadeOpen_) { CreateArcadePanel(); if (arcadePanel_) arcadePanel_->SetVisible(true); SyncArcadeUI(); }
        if (gameOverPanel_) {
            if (gameOverStatsText_ && !lastGameOverStats_.Empty())
                gameOverStatsText_->SetText(lastGameOverStats_);
            gameOverPanel_->SetVisible(gameOver_);
        }
        if (paused_) { CreatePausePanel(); if (pausePanel_) pausePanel_->SetVisible(true); }
        UpdateMainMenuSelection();

        rebuildingUI_ = false;
    }

    // =========================================================================
    // Настройка ввода, удержание мыши на мультимониторах и переключение сцен
    // =========================================================================

    bool ShouldLockMouse() const {
        return !loadingScreenActive_ && !inMenu_ && !inSettings_ && !gameOver_ &&
               !paused_ && !banyaOpen_ && !casinoOpen_ && !arcadeOpen_ &&
               !helpOpen_ && !armoryOpen_ && !perkShopOpen_ && !windowFocusLost_;
    }

    // Возврат фокуса окну. Пока окно было не в фокусе, ОС не отдаёт нажатия
    // клавиш — это и есть «клава не работает»: игрок кликает обратно, но
    // предыдущий цикл мог оставить клавиши залипшими (W держится, игрок едет).
    // Поэтому при получении фокуса сбрасываем состояние ввода принудительно.
    void RepairInputFocus() {
        auto* input = GetSubsystem<Input>();
        auto* gfx = GetSubsystem<Graphics>();
        if (!input) return;

        // SDL-фокус здесь НЕ трогаем вообще. SDL_SetWindowInputFocus/RaiseWindow
        // внутри обработчика E_INPUTFOCUS даёт петлю событий focus -> raise ->
        // focus, и ввод наоборот замирает. Возврат фокуса делается по клику
        // игрока в окне и по сторожу в HandleUpdate — вне обработчика.

        if (gfx) {
            // Центр экрана: без этого после MM_RELATIVE курсор остаётся за краем,
            // и клики по меню уходят «мимо».
            input->SetMousePosition(IntVector2(gfx->GetWidth() / 2, gfx->GetHeight() / 2));
        }
        // Снимаем «залипшие» клавиши движения/стрельбы.
        isSprinting_ = false;
        isAiming_ = false;
        playerVelocity_ = Vector3::ZERO;
        SyncMouseLock();
    }

    // Меню: курсор обязан быть видимым. Дублирующий вызов из HandleKeyDown на
    // случай, если фокус пришёл без события (например, после alt-tab).
    void RestoreMenuCursorOnce() {
        auto* input = GetSubsystem<Input>();
        if (!input) return;
        if (!input->IsMouseVisible()) input->SetMouseVisible(true);
        if (input->GetMouseMode() != MM_ABSOLUTE) input->SetMouseMode(MM_ABSOLUTE);
    }

    void SyncMouseLock() {
        auto* input = GetSubsystem<Input>();
        if (!input) return;
        // Порядок важен: сначала режим, потом видимость. Раньше они переключались
        // в двух ветках подряд, и на некоторых драйверах SetMouseVisible(true)
        // сбрасывал MM_RELATIVE обратно — курсор пропадал в бою.
        // Забирать мышь можно только у окна, которому ОС уже отдала ввод.
        // Если схватить курсор до получения фокуса, WM на Linux и частично
        // на Windows оставляет захват «висящим»: и клавиши не приходят, и
        // курсор не двигается — игра кажется мёртвой.
        const bool canGrab = WindowMonitor::CanGrabMouse();
        if (ShouldLockMouse() && canGrab) {
            if (input->GetMouseMode() != MM_RELATIVE)
                input->SetMouseMode(MM_RELATIVE);
            if (input->IsMouseVisible())
                input->SetMouseVisible(false);
            isMouseVisible_ = false;
        } else {
            if (input->GetMouseMode() != MM_ABSOLUTE)
                input->SetMouseMode(MM_ABSOLUTE);
            if (!input->IsMouseVisible())
                input->SetMouseVisible(true);
            isMouseVisible_ = true;
            isAiming_ = false;
            isSprinting_ = false;
        }
    }

    void SyncActiveViewport() {
        auto* renderer = GetSubsystem<Renderer>();
        if (!renderer) return;

        if (banyaOpen_) {
            if (scene_) scene_->SetUpdateEnabled(false);
            if (casinoScene_) casinoScene_->SetUpdateEnabled(false);
            if (banyaScene_) banyaScene_->SetUpdateEnabled(true);
            if (banyaViewport_) renderer->SetViewport(0, banyaViewport_);
        } else if (casinoOpen_) {
            if (scene_) scene_->SetUpdateEnabled(false);
            if (banyaScene_) banyaScene_->SetUpdateEnabled(false);
            if (casinoScene_) casinoScene_->SetUpdateEnabled(true);
            if (casinoViewport_) renderer->SetViewport(0, casinoViewport_);
        } else {
            if (banyaScene_) banyaScene_->SetUpdateEnabled(false);
            if (casinoScene_) casinoScene_->SetUpdateEnabled(false);
            bool pauseWorld = arcadeOpen_;
            if (scene_) scene_->SetUpdateEnabled(!pauseWorld);
            if (mainViewport_) renderer->SetViewport(0, mainViewport_);
        }
        SyncPostProcessParams();
    }

    void HandleInputFocus(StringHash eventType, VariantMap& eventData) {
        using namespace InputFocus;
        (void)eventType;
        bool focus = eventData[P_FOCUS].GetBool();
        bool minimized = eventData[P_MINIMIZED].GetBool();
        windowFocusLost_ = (!focus || minimized);
        if (windowFocusLost_) {
            isSprinting_ = false;
            isAiming_ = false;
            playerVelocity_ = Vector3::ZERO;
        } else if (focusedOnce_) {
            // Фокус вернулся (alt-tab, клик по окну) — чиним ввод.
            RepairInputFocus();
        }
        focusedOnce_ = focusedOnce_ || !windowFocusLost_;
        SyncMouseLock();
    }

    void HandleScreenMode(StringHash eventType, VariantMap& eventData) {
        using namespace ScreenMode;
        (void)eventType; (void)eventData;
        auto* gfx = GetSubsystem<Graphics>();
        if (!gfx) return;
        int w = gfx->GetWidth();
        int h = gfx->GetHeight();
        if (w > 0 && h > 0 && (w != uiWidth_ || h != uiHeight_)) {
            uiWidth_ = w;            // Панель магазина пересобираем под новый размер.            RebuildSkinShopOnResize();
            uiHeight_ = h;
            uiRebuildDelay_ = 0.08f;
            pendingUiRebuild_ = true;
        }
        // Игрок мог сам перетащить окно на другой монитор. Подхватываем это,
        // иначе в настройках остаётся старый монитор, и все последующие
        // смены разрешения уезжают не туда.
        WindowMonitor::Display display;
        if (WindowMonitor::Query(display) && display.count > 1) {
            if (display.current >= 0 && display.current != gfxMonitorIdx_) {
                gfxMonitorIdx_ = display.current;
                MarkSettingsDirty();
            }
        }
    }

    // Панель магазина создана под старый размер экрана — при ресайзе её
    // нужно перестроить, иначе кнопки окажутся не там, где нарисованы.
    void RebuildSkinShopOnResize() {
        if (!skinShop_) return;
        const bool wasOpen = skinShop_->IsOpen();
        const int tab = skinShop_->Tab();
        skinShop_.reset();
        if (!wasOpen) return;
        auto* ui = GetSubsystem<UI>();
        if (!ui) return;
        RefreshUIScale();
        skinShop_.reset(new SkinShopUI::Panel(context_, ui->GetRoot(), font_, uiScale_));
        skinShop_->Bind(&skinInv_, casinoBalance_);
        skinShop_->SetTab(tab);
        skinShop_->Show(true);
    }

    void SetupInput() {
        auto* graphics = GetSubsystem<Graphics>();
        auto* input = GetSubsystem<Input>();
        if (input && graphics)
            input->SetMousePosition(IntVector2(graphics->GetWidth() / 2, graphics->GetHeight() / 2));
        SyncMouseLock();
    }
    
    void SubscribeToEvents() {
        SubscribeToEvent(E_UPDATE, URHO3D_HANDLER(MyApp, HandleUpdate));
        SubscribeToEvent(E_POSTUPDATE, URHO3D_HANDLER(MyApp, HandlePostUpdate));
        SubscribeToEvent(E_MOUSEMOVE, URHO3D_HANDLER(MyApp, HandleMouseMove));
        SubscribeToEvent(E_KEYDOWN, URHO3D_HANDLER(MyApp, HandleKeyDown));
        SubscribeToEvent(E_KEYUP, URHO3D_HANDLER(MyApp, HandleKeyUp));
        SubscribeToEvent(E_MOUSEBUTTONDOWN, URHO3D_HANDLER(MyApp, HandleMouseButtonDown));
        SubscribeToEvent(E_MOUSEBUTTONUP, URHO3D_HANDLER(MyApp, HandleMouseButtonUp));
        SubscribeToEvent(E_INPUTFOCUS, URHO3D_HANDLER(MyApp, HandleInputFocus));
        SubscribeToEvent(E_SCREENMODE, URHO3D_HANDLER(MyApp, HandleScreenMode));
        // Крестик окна / Alt+F4: сохраняем прогресс ДО выхода, а не только в Stop().
        SubscribeToEvent(E_EXITREQUESTED, URHO3D_HANDLER(MyApp, HandleExitRequested));
    }

    // Закрытие окна. Stop() сохранит ещё раз, но он может не успеть, если процесс
    // завершится жёстко (полный экран + WM). Здесь запись гарантирована, пока
    // приложение живо, и в лог попадает понятная причина выхода.
    void HandleExitRequested(StringHash eventType, VariantMap& eventData) {
        (void)eventType; (void)eventData;
        if (!settingsFlushedOnExit_) {
            settingsFlushedOnExit_ = true;
            settingsDirty_ = false;
            SaveSettingsFile();
            Log::WriteRaw("[CHIKENGUN] выход по запросу окна — прогресс сохранён\n");
        }
    }

    // =========================================================================
    // Обработчики событий
    // =========================================================================
    
    // =========================================================================
    // Геймпад. До этого модуля игра не подписывалась ни на одно событие джойстика,
    // поэтому Steam Deck и «диванный» ПК оставались без управления.
    // Оси читаем опросом каждый кадр: Urho3D 1.9 отдаёт их через JoystickState
    // в диапазоне -1..1, а раскладку/зону считает тестируемый src/Gamepad.h.
    // =========================================================================
    void PollGamepad(float dt) {
        auto* input = GetSubsystem<Input>();
        padIntent_ = Pad::Intent();
        if (!input || input->GetNumJoysticks() <= 0) {
            padConnected_ = false;
            return;
        }
        auto* joy = input->GetJoystickByIndex(0);
        if (!joy) { padConnected_ = false; return; }
        padConnected_ = true;

        Pad::RawInput raw;
        // Порядок осей одинаков для стандартного маппинга SDL2 (GameController):
        // 0 — LX, 1 — LY, 2 — RX, 3 — RY, 4 — LT, 5 — RT.
        // У «сырого» джойстика ±1 уже нормализован движком, поэтому пересчёт в
        // SDL-диапазон не нужен: передаём через множитель 32767.
        const auto axis = [joy](int i) -> int {
            if (i >= joy->GetNumAxes()) return 0;
            return (int)(joy->GetAxisPosition(i) * 32767.0f);
        };
        raw.lx = axis(0);
        raw.ly = axis(1);
        raw.rx = axis(2);
        raw.ry = axis(3);
        raw.lt = joy->GetNumAxes() > 4 ? axis(4) : -32768;
        raw.rt = joy->GetNumAxes() > 5 ? axis(5) : -32768;

        // Кнопки дублируют аналог там, где он не гарантирован: на части геймпадов
        // без контроллерного маппинга триггеры приходят как кнопки.
        const bool btnA     = joy->GetButtonDown(0);
        const bool btnB     = joy->GetButtonDown(1);
        const bool btnX     = joy->GetButtonDown(2);
        const bool btnY     = joy->GetButtonDown(3);
        const bool btnShoot = joy->GetButtonDown(5) || joy->GetButtonDown(7) || joy->GetButtonDown(9);
        if (btnShoot && padIntent_.fire < Pad::TRIGGER_THRESHOLD) raw.rt = 32767;
        if (btnX) raw.lt = 32767;
        padIntent_ = Pad::Map(raw);

        if (!padIntent_.active && !btnA && !btnB && !btnX && !btnY) return;
        // Переключаем подсказки на геймпад только по реальному вводу, а не по
        // факту подключения: игрок может держать контроллер разряженным.
        inputDevice_ = Pad::DEVICE_GAMEPAD;

        // Прицел: скорость в град/сек, чтобы не зависеть от FPS. Только в бою.
        const bool canControl = !inMenu_ && !gameOver_ && !paused_ && !casinoOpen_ &&
                                !arcadeOpen_ && !helpOpen_ && !armoryOpen_ &&
                                !perkShopOpen_ && !photoMode_ && !isMouseVisible_;
        if (!canControl) return;
        yaw_ += padIntent_.aimX * PAD_AIM_SPEED * dt;
        pitch_ += padIntent_.aimY * PAD_AIM_SPEED * dt;
        pitch_ = Clamp(pitch_, -GameConstants::MAX_PITCH, GameConstants::MAX_PITCH);

        // Огонь: аналоговый курок или кнопка. TryFire сам уважает fireTimer_,
        // поэтому опрос каждый кадр не даёт автоматческого «спама» патронов.
        if (padIntent_.fire >= Pad::TRIGGER_THRESHOLD) TryFire();
        // Перезарядка и прыжок — по кнопкам, чтобы не занимать стики.
        if (btnB && !weapon_.isReloading_) StartReload();
        if (btnA) RequestJumpFromGamepad();
    }

    void RequestJumpFromGamepad() {
        if (gameOver_ || inMenu_ || isCrouching_) return;
        if (jumpBufferTimer_ <= 0.0f) jumpBufferTimer_ = GameConstants::JUMP_BUFFER_TIME;
    }

    void HandleUpdate(StringHash eventType, VariantMap& eventData) {
        using namespace Update;
        (void)eventType;
        
        float dt = eventData[P_TIMESTEP].GetFloat();
        if (dt > 0.1f) dt = 0.1f;
        timeAcc_ += dt;

        // Отложенная запись прогресса: пометки ставит игровой код, файл пишем
        // пачкой, а не в момент покупки/достижения.
        FlushSettingsIfNeeded(dt);

        PollGamepad(dt);

        // Пошаговая 4K-загрузка игры с живой отрисовкой прогресс-бара на GPU
        if (loadingScreenActive_) {
            bootElapsed_ += dt;
            // Сторожевой таймер. Если мир уже собран, но загрузчик почему-то
            // не закрылся (не дошла очередь шага, подвисла затухающая панель),
            // игрок не должен остаться без управления навсегда.
            if (!splashActive_ && loadStepIndex_ >= 5 && bootElapsed_ > 25.0f)
                HideLoadingScreen();
            RebuildLoadingScreenIfResized();
            if (splashActive_) UpdateSplashIntro(dt);
            else {
                UpdateBootLoading(dt);
                // Wait until the loading lettering has nearly disappeared;
                // otherwise its title collides with the emerging menu text.
                if (!loadingScreenActive_ || (loadingPanel_ && loadingPanel_->GetOpacity() < 0.08f))
                    AnimateMainMenu(dt);
            }
            return;
        }

        // ── Сторож ввода ──────────────────────────────────────────────────
        // Раз в секунду сверяем наше представление о фокусе с реальным
        // состоянием окна. Это лечит самый неприятный сценарий: окно на вид
        // активно, игра идёт, но SDL не получает клавиш, потому что WM уже
        // отдал фокус другому окну (после alt-tab, смены монитора, выхода из
        // полноэкранного режима). Именно это выглядит как «клава не работает».
        {
            auto* input = GetSubsystem<Input>();
            if (input && !loadingScreenActive_) {
                const bool realFocus = WindowMonitor::HasFocus();
                // Фокус НЕ отбираем сами: игрок мог уйти в другое окно и
                // вернуться кликом. Насильный захват превратил бы alt-tab в
                // борьбу с игрой. Возврат делается по клику в окне
                // (HandleMouseButtonDown -> WindowMonitor::EnsureFocus).
                //
                // Здесь только чиним рассинхрон: движок считает окно в фокусе,
                // а SDL — нет (или наоборот). После смены монитора и выхода из
                // полного экрана такое бывает, и тогда зажатый W увозит игрока
                // в стену, а стрельба «залипает».
                // Реагируем только когда SDL уверенно говорит «окна нет»
                // (свёрнуто/скрыто). Рассинхрон по флагу фокуса сам по себе
                // не повод что-то менять: на части WM он врёт постоянно, и
                // активное вмешательство ломает управление, которое до этого
                // работало.
                if (WindowMonitor::DefinitelyUnusable()) {
                    if (!windowFocusLost_) {
                        windowFocusLost_ = true;
                        isSprinting_ = false;
                        isAiming_ = false;
                        playerVelocity_ = Vector3::ZERO;
                        SyncMouseLock();
                    }
                } else if (windowFocusLost_ && realFocus) {
                    windowFocusLost_ = false;
                    SyncMouseLock();
                }
            }
        }

        // Предупреждение о «склеенном» рабочем столе. Игрок видит один
        // «монитор» шириной 3480 — это Surround/Eyefinity, а не баг игры.
        // Говорим один раз за сессию, чтобы не мешать, но чтобы он знал,
        // где искать настройку. Без этого советы «нажми F10» бесполезны:
        // второго дисплея для SDL просто не существует.
        if (!stitchedDesktopWarned_) {
            WindowMonitor::Display warnDisplay;
            if (WindowMonitor::Query(warnDisplay)) {
                const MonitorLayout::DesktopDiag diag = MonitorLayout::Diagnose(
                    warnDisplay.count, warnDisplay.desktop.w, warnDisplay.desktop.h);
                if (diag.stitched) {
                    stitchedDesktopWarned_ = true;
                    ShowMessage(String("Экран ") + String(warnDisplay.desktop.w) + "x" +
                                String(warnDisplay.desktop.h) + " — это два монитора, " +
                                "объединённые драйвером. Раздели их в панели " +
                                "видеодрайвера (Surround/Eyefinity/Mosaic), иначе F10 " +
                                "не сможет выбрать второй.");
                }
            }
        }

        // Сторож многомониторной раскладки. Раз в 2 секунды проверяем две вещи:
        //   1) окно не уехало целиком за пределы всех экранов (отключили
        //      второй монитор, WM восстановил позицию из прошлой сессии);
        //   2) окно не растянулось шире своего монитора (некоторые WM так
        //      делают сами при maximize на стыке двух экранов).
        // Обе ситуации выглядят для игрока одинаково: чёрный экран и «клава
        // не работает» — окно не в фокусе и событий клавиш просто нет.
        layoutWatchdog_ -= dt;
        if (layoutWatchdog_ <= 0.0f) {
            layoutWatchdog_ = 2.0f;
            auto* gfx = GetSubsystem<Graphics>();
            WindowMonitor::Display display;
            if (gfx && WindowMonitor::Query(display) && display.count > 1) {
                if (WindowMonitor::RecoverIfOffScreen()) {
                    ShowMessage("Окно возвращено на основной монитор");
                    pendingUiRebuild_ = true;
                    uiRebuildDelay_ = 0.08f;
                } else if (!gfx->GetFullscreen() && !gfx->GetBorderless() &&
                           gfx->GetWidth() > display.desktop.w + 2) {
                    // Окно шире монитора — прижимаем к нему, иначе половина
                    // картинки живёт на соседнем экране.
                    WindowMonitor::MoveToMonitor(display.current,
                        Min(gfx->GetWidth(), display.desktop.w),
                        Min(gfx->GetHeight(), display.desktop.h));
                }
            }
        }

        // Дебаунс ресайза окна/смены монитора: исключает дрожание на 2-х мониторах
        {
            auto* gfx = GetSubsystem<Graphics>();
            if (gfx && (gfx->GetWidth() != uiWidth_ || gfx->GetHeight() != uiHeight_)) {
                uiWidth_ = gfx->GetWidth();
                uiHeight_ = gfx->GetHeight();
                pendingUiRebuild_ = true;
                uiRebuildDelay_ = 0.08f;
            }
        }
        if (pendingUiRebuild_) {
            if (uiRebuildDelay_ > 0.0f) {
                uiRebuildDelay_ -= dt;
            } else {
                pendingUiRebuild_ = false;
                RebuildUI();
            }
        }

        UpdateTelemetry(dt);
        UpdateAdaptiveQuality(dt);
        UpdateDeployOverlay(dt);
        UpdateAchievementToast(dt);

        if (banyaOpen_) {
            UpdateBanyaSimulator(dt);
            return;
        }
        if (casinoOpen_) {
            UpdateCasino(dt);
            return;
        }
        if (arcadeOpen_) {
            UpdateArcadeOverlay(dt);
            return;
        }

        if (paused_ || helpOpen_ || perkShopOpen_) return;

        if (inMenu_) {
            AnimateMainMenu(dt);
            return;
        }

        float rawDt = dt;
        if (slowMoTimer_ > 0.0f) {
            slowMoTimer_ = Max(0.0f, slowMoTimer_ - rawDt);
            dt = rawDt * 0.40f;
        }

        AnimateMainMenu(dt);
        AnimateGameOver(dt);
        Vector<PendingRemove> alive;
        for (unsigned i = 0; i < (unsigned)pendingRemoves_.Size(); ++i) {
            PendingRemove pr = pendingRemoves_[i];
            pr.ttl_ -= dt;
            if (pr.ttl_ <= 0.0f) { if (pr.node_) pr.node_->Remove(); }
            else alive.Push(pr);
        }
        pendingRemoves_ = alive;

        auto* input = GetSubsystem<Input>();

        // Таймеры способностей 4K Ultra & Cyber Overload
        if (dashCooldown_ > 0.0f) dashCooldown_ = Max(0.0f, dashCooldown_ - dt);
        if (dashTimer_ > 0.0f) dashTimer_ = Max(0.0f, dashTimer_ - dt);
        if (meleeAnimTimer_ > 0.0f) meleeAnimTimer_ = Max(0.0f, meleeAnimTimer_ - dt);
        if (meleeCooldown_ > 0.0f) meleeCooldown_ = Max(0.0f, meleeCooldown_ - dt);
        if (grenadeCooldown_ > 0.0f) grenadeCooldown_ = Max(0.0f, grenadeCooldown_ - dt);
        if (turretCooldown_ > 0.0f) turretCooldown_ = Max(0.0f, turretCooldown_ - dt);
        if (grappleCooldown_ > 0.0f) grappleCooldown_ = Max(0.0f, grappleCooldown_ - dt);
        if (multiKillTimer_ > 0.0f) {
            multiKillTimer_ -= dt;
            if (multiKillTimer_ <= 0.0f) multiKillCount_ = 0;
        }
        if (inspectTimer_ > 0.0f) inspectTimer_ = Max(0.0f, inspectTimer_ - dt);
        if (overdriveTimer_ > 0.0f) {
            overdriveTimer_ = Max(0.0f, overdriveTimer_ - dt);
            if (overdriveTimer_ <= 0.0f) ShowMessage("Кибер-овердрайв завершён");
        }
        UpdateDashAndBuffHUD();
        
        if (messageTimer_ > 0) {
            messageTimer_ -= dt;
            if (messageTimer_ <= 0 && messageText_) {
                messageText_->SetColor(Color(1.0f, 1.0f, 1.0f, 0.0f));
                messageText_->SetEnabled(false);
            }
        }
        
        if (damageOverlay_) {
            if (damageFlashTimer_ > 0) {
                damageFlashTimer_ -= dt;
                float alpha = damageFlashTimer_ / 0.3f;
                damageOverlay_->SetColor(Color(1.0f, 0.0f, 0.0f, alpha * 0.5f));
            } else {
                damageOverlay_->SetColor(Color(1.0f, 0.0f, 0.0f, 0.0f));
            }
        }
        
        if (weapon_.isReloading_) {
            float rofMul = (1.0f + 0.12f * (float)perkRofLvl_) * (overdriveTimer_ > 0.0f ? 1.6f : 1.0f);
            weapon_.reloadTimer_ -= dt * rofMul;
            if (weapon_.reloadTimer_ <= 0) CompleteReload();
            else UpdateAmmoDisplay();
        }
        
        if (weapon_.fireTimer_ > 0) weapon_.fireTimer_ -= dt;

        if (!inMenu_ && !gameOver_ && !paused_ && !casinoOpen_ && !arcadeOpen_ && !helpOpen_ && !armoryOpen_ && !perkShopOpen_ && !photoMode_ &&
            !isMouseVisible_ && input->GetMouseButtonDown(MOUSEB_LEFT)) {
            int wt = currentWeapon_;
            if (wt != W_SHOTGUN && wt != W_SNIPER && wt != W_LAUNCHER && wt != W_RAILGUN && wt != W_ARC) {
                TryFire();
            }
        }

        minigunSpinupActive_ = (currentWeapon_ == W_MINIGUN && weapon_.fireTimer_ > 0.0f);
        
        weapon_.recoilX_ = Lerp(weapon_.recoilX_, 0.0f, GameConstants::RECOIL_RECOVERY * dt);
        weapon_.recoilY_ = Lerp(weapon_.recoilY_, 0.0f, GameConstants::RECOIL_RECOVERY * dt);
        
        if (!gameOver_ && !inMenu_) HandleMovement(dt);

        UpdateWeaponBob(dt);
        ApplyRecoilToWeapon();
        UpdateWeaponAnimation(dt);
        UpdateLaserSight();

        if (muzzleFlashTimer_ > 0.0f) {
            muzzleFlashTimer_ -= dt;
            if (muzzleFlashTimer_ <= 0.0f && muzzleLightNode_) muzzleLightNode_->SetEnabled(false);
        }

        UpdateCrosshairSpread();
        UpdateHitMarker(dt);
        UpdateDamageDirectionDraw(dt);
        UpdateLowHealthVignette(dt);
        UpdateTracers(dt);
        UpdatePlasmaBolts(dt);
        UpdateThrownGrenades(dt);
        UpdateTurrets(dt);
        UpdateJumpPads(dt);
        UpdateGrapple(dt);
        UpdateOrbitalStrikes(dt);
        UpdateWeatherParticles(dt);
        UpdateEnemyProjectiles(dt);
        UpdateMovingTargetsLite(dt);
        UpdateDebrisLite(dt);
        UpdateAnimatedDecor(dt);
        UpdateExplosiveBarrels(dt);
        UpdateShockwaves(dt);
        UpdateKillFeed(dt);
        UpdateWaveBanner(dt);
        UpdateBossBar();
        UpdateRadar();
        UpdateFloatingDamages(dt);
        if (!inMenu_ && !gameOver_ && gameMode_ == MODE_ARENA) arenaTime_ += dt;
        UpdatePickups(dt);

        // Подсказка у входа в 3D «Баньку Смотрящего»
        if (!inMenu_ && !gameOver_ && cameraNode_) {
            if (banyaPromptCooldown_ > 0.0f) banyaPromptCooldown_ -= dt;
            Vector3 ppos = cameraNode_->GetPosition();
            float dBanya = Vector3(ppos.x_ - banyaDoorPos_.x_, 0.0f, ppos.z_ - banyaDoorPos_.z_).Length();
            if (dBanya < 5.4f && banyaPromptCooldown_ <= 0.0f) {
                banyaPromptCooldown_ = 6.5f;
                ShowMessage("◆ БАНЬКА СМОТРЯЩЕГО — нажмите [P], чтобы попариться (бафф + ¤)!");
            }
        }

        if (comboTimer_ > 0.0f) {
            comboTimer_ -= dt;
            if (comboTimer_ <= 0.0f && comboCount_ > 0) {
                comboCount_ = 0;
                UpdateScoreDisplay();
            }
        }

        if (!inMenu_) {
            UpdateCorpses(dt);
            if (gameMode_ == MODE_ARENA) {
                UpdateEnemies(dt);
                int aliveCount = 0;
                for (unsigned i = 0; i < (unsigned)enemies_.Size(); ++i) if (enemies_[i].alive_) aliveCount++;
                if (aliveCount == 0) {
                    waveRespawnTimer_ += dt;
                    if (waveRespawnTimer_ > 3.0f) { waveRespawnTimer_ = 0.0f; SpawnWave(); }
                }
            } else if (gameMode_ == MODE_RANGE) {
                for (unsigned i = targets_.Size(); i-- > 0; ) {
                    if (!targets_[i].isActive_) {
                        RemoveColliderLite(targets_[i].colliderIdx_);
                        // ФИКС: узел 3D-модели раньше не удалялся. Каждый респавн
                        // добавлял в сцену невидимый StaticModel, и на длинной сессии
                        // «Полигон» превращался в свалку сотен нод (просадка FPS).
                        if (targets_[i].node_) targets_[i].node_->Remove();
                        targets_.Erase(i);
                    }
                }
                int activeCount = 0;
                for (unsigned i = 0; i < (unsigned)targets_.Size(); ++i) if (targets_[i].isActive_) activeCount++;
                if (activeCount < 3) {
                    rangeRespawnTimer_ += dt;
                    if (rangeRespawnTimer_ > 8.0f) {
                        rangeRespawnTimer_ = 0.0f;
                        float rx = (float)(RandMod(30) - 15);
                        float rz = (float)(RandMod(30) - 15);
                        // Держим мишень в кадре игрока и на уровне глаз, а не по
                        // случайному углу всей арены: раньше она могла появиться
                        // за спиной или внутри декора.
                        if (cameraNode_) {
                            Vector3 fwd = cameraNode_->GetWorldDirection();
                            float ang = atan2f(fwd.x_, fwd.z_) + ((float)(RandMod(120) - 60)) * 0.01745329f;
                            float dist = 9.0f + (float)(RandMod(8));
                            Vector3 base = cameraNode_->GetPosition();
                            rx = base.x_ + sinf(ang) * dist;
                            rz = base.z_ + cosf(ang) * dist;
                            const float limit = 58.0f;
                            rx = Clamp(rx, -limit, limit);
                            rz = Clamp(rz, -limit, limit);
                        }
                        CreateTarget(Vector3(rx, 1.5f, rz), Vector3(0, 0, 1));
                    }
                }
            }
        }
    }
    
    void HandlePostUpdate(StringHash eventType, VariantMap& eventData) {
        using namespace PostUpdate;
        (void)eventType;
        (void)eventData;
        // Scene/Octree уже закончили кадр: безопасно чистим узлы, удалённые
        // эффектами, и только теперь компактифицируем Lite-коллайдеры.
        PruneTransientEffectsAfterSceneUpdate();
        if (colliderGarbage_ > 64 ||
            (colliderGarbage_ > 0 && colliderGarbage_ * 2 >= (int)colliders_.Size()))
            CompactColliders();
    }
    
    void HandleMouseMove(StringHash eventType, VariantMap& eventData) {
        using namespace MouseMove;
        (void)eventType; (void)eventData;
        if (casinoOpen_ || banyaOpen_) {
            auto* input = GetSubsystem<Input>();
            if (input && input->GetMouseButtonDown(MOUSEB_RIGHT))
                miniOrbit_ = Clamp(miniOrbit_ + input->GetMouseMove().x_ * 0.2f, -35.0f, 35.0f);
            return;
        }
        if (loadingScreenActive_ || isMouseVisible_ || banyaOpen_ || paused_ || helpOpen_ || perkShopOpen_) return;
        
        auto* input = GetSubsystem<Input>();
        IntVector2 mouseMove = input->GetMouseMove();
        
        static const float kSensMult[3] = { 0.55f, 1.0f, 1.65f };
        float sens = GameConstants::MOUSE_SENSITIVITY * kSensMult[Clamp(mouseSensIdx_, 0, 2)];
        if (isAiming_) sens *= 0.45f;
        if (isCrouching_) sens *= 0.8f;
        yaw_ += (float)mouseMove.x_ * sens;
        pitch_ += (float)mouseMove.y_ * sens;
        pitch_ = Clamp(pitch_, -GameConstants::MAX_PITCH, GameConstants::MAX_PITCH);
    }

    // Скриншоты пишем в пользовательскую папку, а не в ProgramDir(): при установке
    // в /usr, /opt или Program Files запись молча проваливалась. Имя с датой,
    // чтобы файлы сортировались по времени в любом файловом менеджере.
    void Save4KScreenshot() {
        auto* gfx = GetSubsystem<Graphics>();
        auto* fs  = GetSubsystem<FileSystem>();
        if (!gfx || !fs) return;
        String dir = AddTrailingSlash(fs->GetAppPreferencesDir("CHIKENGUN", "CHIKENGUN2.1")) + "Screenshots";
        if (dir == "." + String("/Screenshots")) dir = "Screenshots";
        if (!fs->DirExists(dir) && !fs->CreateDir(dir)) {
            // Крайний случай (read-only профиль): не оставляем игрока без скриншота.
            dir = fs->GetProgramDir() + "Screenshots";
            if (!fs->DirExists(dir)) fs->CreateDir(dir);
        }
        Image img(context_);
        if (!gfx->TakeScreenShot(img)) {
            ShowMessage("Не удалось снять скриншот (нет доступа к кадру)");
            return;
        }
        char stamp[32] = {};
        const time_t now = time(nullptr);
        if (now == (time_t)-1 || !std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", std::localtime(&now)))
            std::snprintf(stamp, sizeof(stamp), "%d", (int)(timeAcc_ * 100.0f));
        const String path = AddTrailingSlash(dir) + String("chikengun_") + stamp + ".png";
        if (img.SavePNG(path))
            ShowMessage(String("Скриншот сохранён: ") + path);
        else
            ShowMessage(String("Не удалось сохранить скриншот в ") + dir);
    }
    
    void HandleKeyDown(StringHash eventType, VariantMap& eventData) {
        using namespace KeyDown;
        (void)eventType;

        if (loadingScreenActive_) {
            // Аварийный выход из загрузки. Раньше здесь был голый `return`:
            // если загрузочный экран залипал (не доходила очередь шагов или
            // фаза затухания не тикала), игра выглядела полностью мёртвой —
            // ни меню, ни ESC, ни WASD (движение тоже блокируется флагом).
            // Теперь любая клавиша после того, как мир уже создан (шаг 5 —
            // это UI и меню), закрывает загрузочный экран.
            const int key = KeyFromEvent(eventData);
            if (!splashActive_ && loadStepIndex_ >= 5 &&
                (key == KEY_ESCAPE || key == KEY_RETURN || key == KEY_SPACE)) {
                HideLoadingScreen();
                ShowMainMenu(true);
            }
            return;
        }

        using namespace KeyDown;
        lastScanCode_ = (unsigned)VarToInt(eventData[P_SCANCODE]);
        lastKeyCode_ = (int)VarToInt(eventData[P_KEY]);
        int key = KeyFromEvent(eventData);

        // Глобальные горячие клавиши 4K Ultra & Cyber Overload
        if (key == KEY_F3) {
            showTelemetry_ = !showTelemetry_;
            PlayUISound();
            ShowMessage(showTelemetry_
                ? "Телеметрия [F3]: ВКЛ — здесь же строка INPUT (фокус, режим мыши) и MONITORS"
                : "Телеметрия [F3]: ВЫКЛ");
            return;
        }
        if (key == KEY_F7) {
            adaptiveQuality_ = !adaptiveQuality_;
            if (adaptiveQuality_) adaptiveTier_ = 0;
            MarkSettingsDirty();
            PlayUISound();
            ShowMessage(adaptiveQuality_ ? "Адаптивное качество [F7]: ВКЛ (авто-подстройка под FPS)"
                                         : "Адаптивное качество [F7]: ВЫКЛ (фиксированные настройки)");
            return;
        }
        if (key == KEY_F8) {
            CycleAtmosphere();
            return;
        }
        // Ctrl+F9 — ступень качества КАЗИНО (не всего пресета). Нужна, когда
        // зал лагает, а арена нормально: снижаем только зал, не мыля игру.
        if (key == KEY_F9 && GetSubsystem<Input>() &&
            (GetSubsystem<Input>()->GetKeyDown(KEY_LCTRL) ||
             GetSubsystem<Input>()->GetKeyDown(KEY_RCTRL))) {
            casinoTier_ = (casinoTier_ + 1) % 4;
            casinoTierResolved_ = true;   // ручной выбор главнее автодетекта
            if (casinoOpen_) ApplyCasinoTier();
            static const char* tierNames[4] = { "КИНО", "ВЫСОКОЕ", "СРЕДНЕЕ", "БЫСТРОЕ" };
            PlayUISound();
            ShowMessage(String("Казино: качество ") + tierNames[casinoTier_] +
                        String("  (пост-проходов: ") +
                        String(CasinoPerf::PostPasses(casinoTier_, gfxMsaaIdx_ > 0)) + ")");
            return;
        }
        if (key == KEY_F9) {
            static const char* qNames[4] = { "НИЗКИЙ", "СРЕДНИЙ", "ВЫСОКИЙ", "4K УЛЬТРА" };
            gfxQualityIdx_ = (gfxQualityIdx_ + 1) % 4;
            ApplyQualityPresetDefaults();
            ApplyGraphicsSettings();
            MarkSettingsDirty();
            PlayUISound();
            ShowMessage(String("Пресет графики [F9]: ") + qNames[gfxQualityIdx_]);
            return;
        }
        if (key == KEY_F10) {
            // F10 — выбрать монитор и сразу перенести на него окно.
            // В настройках этот пункт тоже есть, но на мультимониторе нужен
            // быстрый способ проверить, что игра действительно на своём экране.
            auto* gfx = GetSubsystem<Graphics>();
            const int count = gfx ? Max(1, gfx->GetMonitorCount()) : 1;

            // Если драйвер объединил два экрана в один (Surround/Eyefinity),
            // настоящих мониторов для SDL нет — зато есть половины. F10 в этом
            // режиме просто переносит окно на другую половину: картинка целиком
            // на одном физическом экране, без разрыва посередине.
            WindowMonitor::Display stripeDisplay;
            if (count == 1 && WindowMonitor::Query(stripeDisplay) &&
                MonitorLayout::HStripeCount(stripeDisplay.desktop.w,
                                            stripeDisplay.desktop.h) > 1) {
                gfxWindowStripe_ = (gfxWindowStripe_ == 0) ? 1 : 0;
                if (WindowMonitor::MoveToStripe(gfxWindowStripe_)) {
                    pendingUiRebuild_ = true;
                    uiRebuildDelay_ = 0.08f;
                    PlayUISound();
                    ShowMessage(String("Экраны объединены драйвером [F10]: окно на ") +
                                (gfxWindowStripe_ == 0 ? "левой" : "правой") +
                                " половине. Чтобы F10 видел два настоящих монитора, " +
                                "раздели их в панели видеодрайвера.");
                } else {
                    gfxWindowStripe_ = (gfxWindowStripe_ == 0) ? 1 : 0;
                }
                return;
            }

            gfxWindowStripe_ = -1;   // нормальный мультимонитор — половин нет
            gfxMonitorIdx_ = MonitorLayout::CycleMonitor(gfxMonitorIdx_, count, 1);
            ApplyDisplayMode();
            MarkSettingsDirty();
            PlayUISound();
            ShowMessage(count > 1
                ? String("Монитор [F10]: ") + String(gfxMonitorIdx_ + 1) + "/" + String(count)
                : String("Монитор только один"));
            return;
        }
        if (key == KEY_F11) {
            // Было: F11 из оконного режима выкидывал СРАЗУ в полный экран,
            // и на мультимониторе картинка растягивалась по моде драйвера.
            // Теперь F11 — это как в браузере: окно <-> без рамки на весь
            // свой монитор, а настоящий полный экран остаётся в настройках.
            if (gfxDisplayMode_ == 2) gfxDisplayMode_ = 0;
            else gfxDisplayMode_ = (gfxDisplayMode_ == 0) ? 1 : 0;
            ApplyDisplayMode();
            MarkSettingsDirty();
            PlayUISound();
            ShowMessage(gfxDisplayMode_ == 1
                        ? "Режим экрана [F11]: БЕЗ РАМКИ на выбранном мониторе"
                        : "Режим экрана [F11]: ОКОННЫЙ");
            return;
        }
        if (key == KEY_F12) {
            Save4KScreenshot();
            return;
        }

        // ===== Нативная «Золотая рулетка» [J] (только виртуальные фишки) =====
        // Магазин скинов: пока открыт — все клавиши его, кроме F-ряда выше.
        if (skinShopOpen_) { HandleSkinShopKey(key); return; }

        // Y — магазин / рынок / апгрейдер / кейсы. Работает и в казино, и в
        // зале, и в меню: это общий прогресс игрока, не режим стола.
        if (key == KEY_Y) { ToggleSkinShop(); return; }

        if (casinoOpen_) {
            HandleCasinoKey(key);
            return;
        }

        // ===== Симулятор парной «КОЧЕТ В БАНЬКЕ» [P] =====
        if (banyaOpen_) {
            HandleBanyaKey(key);
            return;
        }
        // ===== Pixel Arcade [K] =====
        if (arcadeOpen_) {
            HandleArcadeKey(key);
            return;
        }

        // ===== Справка [F1] =====
        if (helpOpen_) {
            if (key == KEY_F1 || key == KEY_ESCAPE) { PlayUISound(); ToggleHelp(); }
            return;
        }

        // ===== Арсенал [TAB] =====
        if (armoryOpen_) {
            if (key == KEY_TAB || key == KEY_ESCAPE) { ToggleArmory(); return; }
            if (key >= (int)KEY_1 && key <= (int)KEY_9) {
                int idx = key - KEY_1;
                if (idx < WEAPON_COUNT) { EquipWeapon(idx, false); UpdateArmoryHighlight(); ShowMessage(String("Оружие: ") + WEAPON_DEFS[idx].name); }
                return;
            }
            if (key == KEY_Q) { CycleSkin(1); return; }
            if (key == KEY_E) { CycleSkin(-1); return; }
            return;
        }

        // ===== Магазин перков [B] =====
        if (perkShopOpen_) {
            if (key >= (int)KEY_1 && key <= (int)KEY_4) { BuyPerk(key - (int)KEY_1); return; }
            if (key == KEY_B || key == KEY_ESCAPE) { TogglePerkShop(); return; }
            return;
        }

        // ===== Экран GAME OVER =====
        if (gameOver_) {
            if (key == KEY_RETURN || key == KEY_SPACE) { PlayUISound(); RestartArena(); }
            else if (key == KEY_P) { PlayUISound(); ShowGameOver(false); OpenBanyaSimulator(true); }
            else if (key == KEY_J) { PlayUISound(); ShowGameOver(false); OpenCasino(true); }
            else if (key == KEY_K) { PlayUISound(); ShowGameOver(false); OpenArcade(true); }
            else if (key == KEY_ESCAPE) { PlayUISound(); ShowGameOver(false); ShowMainMenu(true); }
            return;
        }

        // ===== Главное меню (7 пунктов: вкл. Баньку, Рулетку, Миниигры) и 15-строчные 4K настройки =====
        if (inMenu_) {
            // Курсор в меню должен быть видим и в абсолютном режиме, иначе игрок
            // не понимает, что от него хотят. Дублируем здесь, потому что
            // SyncMouseLock вызывается только при входе в меню и при потере фокуса.
            RestoreMenuCursorOnce();
            if (inSettings_) {
                const int kRows = SETTINGS_ROW_COUNT;
                // Режим «нажмите новую клавишу»: следующее нажатие — это и есть
                // ответ. ESC отменяет, занятые клавиши (меню/уже назначенные)
                // отклоняются с объяснением, а не молча.
                if (awaitingKeyBind_) {
                    const int action = settingsSel_ - 14;   // строки 14..19 — привязки
                    if (key == KEY_ESCAPE) {
                        awaitingKeyBind_ = false;
                        keyBindMessage_ = "Назначение отменено";
                    } else if (action >= 0 && action < Binds::ACT_ACTION_COUNT) {
                        if (!Binds::IsAssignable(key)) {
                            keyBindMessage_ = String(Binds::KeyName(key)) + " занята меню — выберите другую";
                        } else if (const int clash = Binds::ConflictWith(keyBinds_, action, key); clash >= 0) {
                            keyBindMessage_ = String(Binds::KeyName(key)) + " уже назначена на «" + Binds::ActionName(clash) + "»";
                        } else {
                            *Binds::Field(keyBinds_, action) = key;
                            awaitingKeyBind_ = false;
                            keyBindMessage_ = String("Готово: ") + Binds::ActionName(action) + " → " + Binds::KeyName(key);
                            MarkSettingsDirty();
                        }
                    } else {
                        awaitingKeyBind_ = false;
                    }
                    PlayUISound();
                    UpdateSettingsDisplay();
                    return;
                }
                if (key == KEY_UP || key == KEY_W) { settingsSel_ = (settingsSel_ + kRows - 1) % kRows; PlayUISound(); UpdateSettingsDisplay(); }
                else if (key == KEY_DOWN || key == KEY_S) { settingsSel_ = (settingsSel_ + 1) % kRows; PlayUISound(); UpdateSettingsDisplay(); }
                else if (key == KEY_LEFT || key == KEY_A) { if (settingsSel_ < 14) ChangeSetting(-1); }
                else if (key == KEY_RIGHT || key == KEY_D) { ChangeSetting(1); }
                else if (key == KEY_RETURN || key == KEY_SPACE) {
                    if (settingsSel_ == kRows - 1) { ShowSettings(false); }
                    else if (settingsSel_ >= 14 && settingsSel_ < 14 + Binds::ACT_ACTION_COUNT) {
                        // Строка привязки: не «переключить значение», а ждать клавишу.
                        awaitingKeyBind_ = true;
                        keyBindMessage_ = String("Нажмите клавишу для «") + Binds::ActionName(settingsSel_ - 14) + "» (ESC — отмена)";
                        PlayUISound();
                        UpdateSettingsDisplay();
                    }
                    else ChangeSetting(1);
                }
                else if (key == KEY_ESCAPE) { ShowSettings(false); }
                return;
            }
            // Раньше P/J/K здесь мгновенно проваливались в баню/казино/аркаду,
            // минуя выбор пункта. Теперь в меню работают ровно те клавиши, что
            // написаны в подсказке снизу: стрелки/WASD, ENTER и ESC.
            if (key == KEY_UP || key == KEY_W) { menuSel_ = (menuSel_ + 6) % 7; PlayUISound(); UpdateMainMenuSelection(); }
            else if (key == KEY_DOWN || key == KEY_S) { menuSel_ = (menuSel_ + 1) % 7; PlayUISound(); UpdateMainMenuSelection(); }
            else if (key == KEY_RETURN || key == KEY_SPACE) {
                if (menuSel_ == 0) StartGameMode(MODE_RANGE);
                else if (menuSel_ == 1) StartGameMode(MODE_ARENA);
                else if (menuSel_ == 2) OpenBanyaSimulator(true);
                else if (menuSel_ == 3) OpenCasino(true);
                else if (menuSel_ == 4) OpenArcade(true);
                else if (menuSel_ == 5) ShowSettings(true);
                else engine_->Exit();
            }
            else if (key == KEY_ESCAPE) engine_->Exit();
            return;
        }

        // ===== Пауза =====
        if (paused_) {
            if (key == KEY_F1) { PlayUISound(); ToggleHelp(); return; }
            if (key == KEY_P)  { TogglePause(); OpenBanyaSimulator(false); return; }
            if (key == KEY_J)  { TogglePause(); OpenCasino(false); return; }
            if (key == KEY_K)  { TogglePause(); OpenArcade(false); return; }
            if (key == KEY_ESCAPE || key == KEY_RETURN) TogglePause();
            else if (key == KEY_M) { TogglePause(); ShowMainMenu(true); }
            else if (key == KEY_Q) engine_->Exit();
            return;
        }

        // P — банька, J — рулетка, K — миниигры прямо из боя
        if (key == KEY_P) {
            OpenBanyaSimulator(false);
            return;
        }
        if (key == KEY_J) {
            OpenCasino(false);
            return;
        }
        if (key == KEY_K) {
            OpenArcade(false);
            return;
        }

        if (key == KEY_F1) { PlayUISound(); ToggleHelp(); return; }

        // F2 — 4K Фоторежим (скрывает HUD и оружие для чистых 4K кадров, F12 — сохранить PNG)
        if (key == KEY_F2) {
            photoMode_ = !photoMode_;
            SetGameHudVisible(!photoMode_);
            if (weaponNode_) weaponNode_->SetEnabled(!photoMode_);
            if (laserDotNode_ && photoMode_) laserDotNode_->SetEnabled(false);
            PlayUISound();
            if (!photoMode_) ShowMessage("Фоторежим выключен (F12 — сохранить 4K PNG)");
            return;
        }

        if (key == KEY_F) {
            StartGameMode(gameMode_ == MODE_RANGE ? MODE_ARENA : MODE_RANGE);
            return;
        }
        
        if (key == KEY_LSHIFT || key == KEY_RSHIFT) {
            isSprinting_ = !isCrouching_;
        }

        // ALT — реактивный рывок (Jet-Dash)
        if (key == KEY_LALT || key == KEY_RALT) {
            TriggerDash();
            return;
        }

        // Z — энергетический грэппл-крюк (Cyber Grapple Hook)
        if (key == KEY_Z) {
            TriggerGrapple();
            return;
        }

        // X — орбитальный лазерный удар «ЯЙЦЕГЕДДОН» (Orbital Ion Strike)
        if (key == KEY_X) {
            TriggerOrbitalStrike();
            return;
        }

        // M — смена фонового кибер-саундтрека
        if (key == KEY_M) {
            CycleMusicTrack();
            return;
        }

        // V — ближний удар кибер-крылом (Wing-Slap)
        if (key == KEY_V) {
            TriggerWingSlap();
            return;
        }

        // G — бросок кластерной яйце-гранаты
        if (key == KEY_G) {
            ThrowClusterGrenade();
            return;
        }

        // T — установка авто-турели «КУРОРЕЗ»
        if (key == KEY_T) {
            DeployCyberTurret();
            return;
        }

        // B — лаборатория кибер-перков
        if (key == KEY_B) {
            TogglePerkShop();
            return;
        }

        // I — осмотр 4K PBR-скина оружия
        if (key == KEY_I && !weapon_.isReloading_ && !isAiming_) {
            inspectTimer_ = 2.1f;
            PlayUISound();
            return;
        }

        // L — тактический 3D лазерный целеуказатель
        if (key == KEY_L) {
            laserOn_ = !laserOn_;
            PlayUISound();
            ShowMessage(laserOn_ ? "Лазерный прицел: ВКЛ" : "Лазерный прицел: ВЫКЛ");
            return;
        }
        
        // BACKSPACE — аварийный «вытащи меня» из геометрии.
        // Зачем отдельная клавиша: баг «провалился в стену» может всплыть
        // снова (новая геометрия, новый режим), и игрок не должен ради этого
        // перезапускать матч. Это не чит: кнопка просто вытаскивает в
        // ближайшую свободную точку и пишет, насколько глубоко он был.
        if (key == KEY_BACKSPACE && !inMenu_ && cameraNode_) {
            Vector3 camPos = cameraNode_->GetPosition();
            Vector3 feet(camPos.x_, camPos.y_ - eyeHeight_, camPos.z_);
            const float ph = isCrouching_ ? GameConstants::PLAYER_HEIGHT_CROUCH
                                          : GameConstants::PLAYER_HEIGHT;
            const bool stuckLow = BlockedLite(Vector3(feet.x_, feet.y_ + 0.40f, feet.z_), 0.35f,
                                              Collision::STATIC_MASK | Collision::BARREL_MASK);
            const bool stuckHigh = BlockedLite(Vector3(feet.x_, feet.y_ + ph - 0.45f, feet.z_), 0.35f,
                                               Collision::STATIC_MASK | Collision::BARREL_MASK);
            Vector3 fallback(0.0f, GameConstants::FLOOR_Y, 0.0f);
            if ((stuckLow || stuckHigh) && UnstuckPlayerLite(feet, 0.35f, ph, fallback)) {
                cameraNode_->SetPosition(Vector3(feet.x_, feet.y_ + eyeHeight_, feet.z_));
                verticalVelocity_ = 0.0f;
                playerVelocity_ = Vector3::ZERO;
                ShowMessage("Вытащил из геометрии. Сообщи, где это было: [F3] покажет координаты");
                PlayUISound();
            } else {
                ShowMessage("Ты не в геометрии — вытаскивать нечего");
                PlayEmptyClickSound();
            }
            return;
        }

        // Перезарядка: клавиша из настроек (по умолчанию R). Сравниваем
        // канонический код, поэтому перепривязка работает и на другой раскладке.
        if (key == keyBinds_.reload && !inMenu_ && !weapon_.isReloading_) {
            StartReload();
        }
        
        if (key == KEY_TAB) { ToggleArmory(); return; }

        if (key == KEY_ESCAPE) {
            if (photoMode_) {
                photoMode_ = false;
                SetGameHudVisible(true);
                if (weaponNode_) weaponNode_->SetEnabled(true);
            } else if (helpOpen_) { ToggleHelp(); }
            else if (armoryOpen_) { ToggleArmory(); }
            else if (perkShopOpen_) { TogglePerkShop(); }
            else { TogglePause(); }
            return;
        }

        if (key >= (int)KEY_1 && key <= (int)KEY_9) {
            int idx = key - KEY_1;
            if (idx < WEAPON_COUNT) { EquipWeapon(idx, false); ShowMessage(String("Оружие: ") + WEAPON_DEFS[idx].name); }
            return;
        }
        if (key == KEY_0) {
            EquipWeapon(9, false);
            ShowMessage(String("Оружие: ") + WEAPON_DEFS[9].name);
            return;
        }
        if (key == SDLK_LEFTBRACKET) { CycleWeapon(-1); return; }
        if (key == SDLK_RIGHTBRACKET) { CycleWeapon(1); return; }

        if (key == KEY_Q) { CycleSkin(1); return; }
        if (key == KEY_E) { CycleSkin(-1); return; }
    }
    
    void HandleKeyUp(StringHash eventType, VariantMap& eventData) {
        using namespace KeyUp;
        (void)eventType;
        int key = KeyFromEvent(eventData);
        if (key == KEY_LSHIFT || key == KEY_RSHIFT) {
            isSprinting_ = false;
        }
    }
    
    void HandleMouseButtonDown(StringHash eventType, VariantMap& eventData) {
        using namespace MouseButtonDown;
        (void)eventType;
        int button = VarToInt(eventData[P_BUTTON]);

        // Клик по окну = игрок хочет играть. Возвращаем настоящий фокус ввода:
        // на Linux/Wayland после alt-tab окно может быть активным с точки
        // зрения WM, но SDL не получать ни клавиш, ни движения мыши.
        if (!WindowMonitor::HasFocus()) {
            WindowMonitor::EnsureFocus();
            windowFocusLost_ = false;
            SyncMouseLock();
        }

        if (loadingScreenActive_) return;
        
        // Магазин скинов модален: пока он открыт, клики не должны доходить
        // ни до стола, ни до кнопок казино. Проверяем его ПЕРВЫМ.
        if (skinShopOpen_) {
            if (button == MOUSEB_LEFT) {
                auto* in = GetSubsystem<Input>();
                const IntVector2 mp = in ? in->GetMousePosition() : IntVector2(-1, -1);
                skinShop_->HandleClick(mp.x_, mp.y_);
                casinoBalance_ = skinShop_->Wallet();
            }
            return;
        }

        if (casinoOpen_) {
            if (button == MOUSEB_LEFT) HandleCasinoClick();
            return;
        }

        if (banyaOpen_) {
            if (button == MOUSEB_LEFT) HandleBanyaClick();
            return;
        }
        if (arcadeOpen_) {
            if (button == MOUSEB_LEFT) HandleArcadeClick();
            return;
        }

        if (armoryOpen_) {
            HandleArmoryClick(button == MOUSEB_LEFT);
            return;
        }

        if (inMenu_) {
            auto* input = GetSubsystem<Input>();
            IntVector2 mp = input ? input->GetMousePosition() : IntVector2(-1, -1);
            if (inSettings_) {
                for (unsigned i = 0; i < (unsigned)settingsItems_.Size() && i < (unsigned)SETTINGS_ROW_COUNT; ++i) {
                    if (HitUIElement(settingsItems_[i].Get(), mp)) {
                        settingsSel_ = (int)i;
                        if ((int)i == SETTINGS_ROW_COUNT - 1) { ShowSettings(false); }
                        else { ChangeSetting(button == MOUSEB_RIGHT ? -1 : 1); }
                        return;
                    }
                }
                return;
            }
            for (unsigned i = 0; i < (unsigned)menuRows_.Size() && i < 7u; ++i) {
                if (HitUIElement(menuRows_[i], mp) && button == MOUSEB_LEFT) {
                    menuSel_ = (int)i;
                    UpdateMainMenuSelection();
                    PlayUISound();
                    if (menuSel_ == 0) StartGameMode(MODE_RANGE);
                    else if (menuSel_ == 1) StartGameMode(MODE_ARENA);
                    else if (menuSel_ == 2) OpenBanyaSimulator(true);
                    else if (menuSel_ == 3) OpenCasino(true);
                    else if (menuSel_ == 4) OpenArcade(true);
                    else if (menuSel_ == 5) ShowSettings(true);
                    else engine_->Exit();
                    return;
                }
            }
            return;
        }

        if (button == MOUSEB_LEFT && !inMenu_ && !gameOver_ && !paused_ && !casinoOpen_ && !arcadeOpen_ && !helpOpen_ && !perkShopOpen_ && !photoMode_ && !isMouseVisible_) {
            auto* input = GetSubsystem<Input>();
            if (input && ShouldLockMouse() && input->GetMouseMode() != MM_RELATIVE)
                SyncMouseLock();
            inspectTimer_ = 0.0f;
            TryFire();
        }
        
        if (button == MOUSEB_RIGHT && !inMenu_ && !gameOver_ && !paused_ && !casinoOpen_ && !arcadeOpen_ && !helpOpen_ && !perkShopOpen_ && !photoMode_ && !isMouseVisible_) {
            inspectTimer_ = 0.0f;
            isAiming_ = true;
        }
    }
    
    void HandleMouseButtonUp(StringHash eventType, VariantMap& eventData) {
        using namespace MouseButtonUp;
        (void)eventType;
        int button = VarToInt(eventData[P_BUTTON]);
        if (button == MOUSEB_RIGHT) isAiming_ = false;
    }

    // =========================================================================
    // Новые боевые способности: Jet-Dash (ALT/X), Wing-Slap (V), 3D Лазер (L)
    // =========================================================================

    void TriggerDash() {
        if (dashCooldown_ > 0.0f || isCrouching_ || !cameraNode_) return;
        auto* input = GetSubsystem<Input>();
        Quaternion yawRot(0.0f, yaw_, 0.0f);
        Vector3 forward = yawRot * Vector3(0.0f, 0.0f, 1.0f);
        Vector3 right   = yawRot * Vector3(1.0f, 0.0f, 0.0f);
        Vector3 dir = Vector3::ZERO;
        // Привязки из настроек (src/KeyBinds.h): игрок мог переназначить WASD.
        if (KeyHeld(input, keyBinds_.forward)) dir += forward;
        if (KeyHeld(input, keyBinds_.back))    dir -= forward;
        if (KeyHeld(input, keyBinds_.right))   dir += right;
        if (KeyHeld(input, keyBinds_.left))    dir -= right;
        // Стик добавляется к клавиатуре, а не заменяет её: игрок может держать
        // мышь и контроллер одновременно, и никто из них не «залипает».
        dir += forward * padIntent_.moveY + right * padIntent_.moveX;
        if (dir.LengthSquared() < 0.01f) dir = forward;
        dir.Normalize();

        dashDir_ = dir;
        dashTimer_ = 0.20f;
        dashCooldown_ = 2.2f * powf(0.86f, (float)perkSpdLvl_);
        playerVelocity_ = dir * (21.0f * (1.0f + 0.08f * (float)perkSpdLvl_));
        if (!onGround_) verticalVelocity_ = Max(verticalVelocity_, 2.0f);
        AddCameraShake(0.045f);
        if (soundSource_ && dashSound_) {
            soundSource_->SetGain(SfxGain(0.8f));
            soundSource_->Play(dashSound_);
        }
    }

    // === Кластерная яйце-граната [G] с баллистикой и отскоком ===
    void ThrowClusterGrenade() {
        if (grenadeCooldown_ > 0.0f || inMenu_ || gameOver_ || !cameraNode_) return;
        grenadeCooldown_ = 7.2f * powf(0.86f, (float)perkSpdLvl_);

        Vector3 start = cameraNode_->GetPosition() + cameraNode_->GetWorldDirection() * 0.65f + Vector3(0, -0.1f, 0);
        Vector3 dir   = cameraNode_->GetWorldDirection();
        Node* gn = scene_->CreateChild("ClusterEggGrenade", LOCAL);
        gn->SetPosition(start);
        gn->SetScale(Vector3(0.24f, 0.30f, 0.24f));
        StaticModel* sm = gn->CreateComponent<StaticModel>();
        sm->SetModel(sphereModel_ ? sphereModel_ : boxModel_);
        sm->SetMaterial(hdHazard_ ? hdHazard_ : (combMat_ ? combMat_.Get() : fallbackMat_));
        sm->SetCastShadows(true);

        if (soundSource_ && wingSlapSound_) {
            soundSource_->SetGain(SfxGain(0.65f));
            soundSource_->Play(wingSlapSound_);
        }

        ThrownGrenade tg;
        tg.node_ = gn;
        tg.pos_ = start;
        tg.vel_ = dir * 19.5f + Vector3(0.0f, 4.4f, 0.0f);
        tg.fuse_ = 1.40f;
        if ((unsigned)thrownGrenades_.Size() >= MAX_THROWN_GRENADES) {
            if (thrownGrenades_[0].node_) thrownGrenades_[0].node_->Remove();
            thrownGrenades_.Erase(0);
        }
        thrownGrenades_.Push(tg);
    }

    void UpdateThrownGrenades(float dt) {
        float dmgMul = (1.0f + 0.14f * (float)perkDmgLvl_) * (overdriveTimer_ > 0.0f ? 2.0f : 1.0f);
        for (unsigned i = thrownGrenades_.Size(); i-- > 0; ) {
            ThrownGrenade& g = thrownGrenades_[i];
            g.fuse_ -= dt;
            g.vel_.y_ -= 19.0f * dt;
            Vector3 step = g.vel_ * dt;
            float stepLen = step.Length();
            bool hitEnemy = false;

            if (stepLen > 0.001f) {
                float hd = 0.0f; Vector3 hp, hn; int htag = -1;
                if (RaycastLite(g.pos_, step / stepLen, stepLen + 0.18f, Collision::STATIC_MASK | Collision::TARGET_MASK | Collision::ENEMY_MASK | Collision::BARREL_MASK, hd, hp, &htag, nullptr, &hn)) {
                    if (htag == Collision::ENEMY || htag == Collision::BARREL) {
                        g.pos_ = hp;
                        hitEnemy = true;
                    } else {
                        g.pos_ = hp + hn * 0.16f;
                        float vn = g.vel_.DotProduct(hn);
                        if (vn < 0.0f) g.vel_ = (g.vel_ - hn * (1.58f * vn)) * 0.68f;
                    }
                } else {
                    g.pos_ += step;
                }
            }
            if (g.pos_.y_ < 0.18f) {
                g.pos_.y_ = 0.18f;
                if (g.vel_.y_ < 0.0f) g.vel_.y_ = -g.vel_.y_ * 0.52f;
                g.vel_.x_ *= 0.86f;
                g.vel_.z_ *= 0.86f;
            }
            if (g.node_) {
                g.node_->SetPosition(g.pos_);
                g.node_->Rotate(Quaternion(320.0f * dt, Vector3(1, 0.6f, 0.2f)));
            }

            if (g.fuse_ <= 0.0f || hitEnemy) {
                Vector3 boomPos = g.pos_;
                CreateExplosionEffect(boomPos);
                CreateShockwave(boomPos, nullptr, 0.68f);
                ApplyExplosionDamage(boomPos, 155.0f * dmgMul);
                // 3 мини-кластерных микро-разрыва вокруг эпицентра
                for (int c = 0; c < 3; ++c) {
                    float a = c * 2.09439f + timeAcc_;
                    Vector3 sub = boomPos + Vector3(cosf(a) * 2.3f, 0.2f, sinf(a) * 2.3f);
                    CreateShockwave(sub, nullptr, 0.36f);
                    ApplyExplosionDamage(sub, 62.0f * dmgMul);
                }
                if (barrelBoomSound_) PlaySfx3D(boomPos, barrelBoomSound_, 0.90f);
                else PlayExplosionAt(boomPos);
                AddCameraShake(0.18f);
                if (g.node_) g.node_->Remove();
                thrownGrenades_.Erase(i);
            }
        }
    }

    // === Авто-Турель «КУРОРЕЗ» [T]: союзный боевой дрон-петух ===
    void DeployCyberTurret() {
        if (inMenu_ || gameOver_ || !cameraNode_) return;
        if (turretCooldown_ > 0.0f) {
            ShowMessage("Турель перезаряжается (" + String((int)turretCooldown_ + 1) + "с)");
            PlayEmptyClickSound();
            return;
        }
        int cost = (gameMode_ == MODE_ARENA) ? 100 : 0;
        if (credits_ < cost) {
            ShowMessage("Нужно 100¤ кибер-кредитов для установки авто-турели!");
            PlayEmptyClickSound();
            return;
        }
        credits_ -= cost;
        turretCooldown_ = 16.0f;

        Quaternion flatRot(0.0f, yaw_, 0.0f);
        Vector3 fwd = flatRot * Vector3::FORWARD;
        Vector3 pos = PushOutOfObstacles(
            Vector3(cameraNode_->GetPosition().x_, 0.0f, cameraNode_->GetPosition().z_) + fwd * 2.4f, 0.55f, 0.55f);
        pos.y_ = 0.0f;

        Node* root = scene_->CreateChild("CyberTurret", LOCAL);
        root->SetPosition(pos);
        Material* baseMat = hdPanel_ ? hdPanel_ : metalMaterial_;
        if (!turretLaserMat_) turretLaserMat_ = MakeHDRGlow(Color(0.15f, 2.5f, 1.95f, 1.0f));
        Model* cyl = cylModel_ ? cylModel_ : boxModel_;
        Model* cone = coneModel_ ? coneModel_ : boxModel_;

        // Тренога и бронированная стойка
        AddPart(root, Vector3(0, 0.12f, 0), Vector3(0.95f, 0.24f, 0.95f), baseMat, cyl, true);
        AddPart(root, Vector3(0, 0.55f, 0), Vector3(0.26f, 0.72f, 0.26f), baseMat, cyl, true);
        AddPart(root, Vector3(0, 0.26f, 0), Vector3(0.62f, 0.08f, 0.62f), turretLaserMat_.Get(), cyl, false);

        // Поворотная башня «Петушиный гребень» + сдвоенные плазма-стволы
        Node* head = root->CreateChild("TurretHead");
        head->SetPosition(Vector3(0, 1.02f, 0));
        AddPart(head, Vector3(0, 0, 0), Vector3(0.46f, 0.34f, 0.54f), baseMat, nullptr, true);
        AddPart(head, Vector3(0, 0.25f, 0), Vector3(0.10f, 0.22f, 0.32f), combMat_ ? combMat_.Get() : baseMat, cone, false);
        Node* bL = AddPart(head, Vector3(-0.15f, 0.0f, 0.42f), Vector3(0.08f, 0.08f, 0.52f), turretLaserMat_.Get(), cyl, false);
        Node* bR = AddPart(head, Vector3( 0.15f, 0.0f, 0.42f), Vector3(0.08f, 0.08f, 0.52f), turretLaserMat_.Get(), cyl, false);
        bL->SetRotation(Quaternion(90.0f, Vector3(1, 0, 0)));
        bR->SetRotation(Quaternion(90.0f, Vector3(1, 0, 0)));

        TurretData td;
        td.node_ = root;
        td.headNode_ = head;
        td.pos_ = pos;
        td.ttl_ = 24.0f;
        td.fireTimer_ = 0.20f;
        if ((unsigned)turrets_.Size() >= MAX_TURRETS) {
            if (turrets_[0].node_) turrets_[0].node_->Remove();
            turrets_.Erase(0);
        }
        turrets_.Push(td);

        if (turretDeploySound_) PlaySfx3D(pos, turretDeploySound_, 0.95f);
        CreateShockwave(pos + Vector3(0, 0.15f, 0), turretLaserMat_.Get(), 0.45f);
        ShowMessage("Авто-турель «КУРОРЕЗ» развёрнута на 24 сек!");
        UpdateScoreDisplay();
        UnlockAchievement(8, "ИНЖЕНЕР ПТИЦЕФАБРИКИ (развернуть авто-турель)");
    }

    void UpdateTurrets(float dt) {
        float dmg = 24.0f * (1.0f + 0.14f * (float)perkDmgLvl_);
        for (unsigned i = turrets_.Size(); i-- > 0; ) {
            TurretData& t = turrets_[i];
            t.ttl_ -= dt;
            if (t.ttl_ <= 0.0f || !t.node_) {
                if (t.node_) t.node_->Remove();
                turrets_.Erase(i);
                continue;
            }
            t.fireTimer_ -= dt;
            Vector3 muzzleOrig = t.pos_ + Vector3(0, 1.04f, 0);

            // Поиск ближайшей живой курицы в радиусе 36 м с прямой видимостью
            int bestEnemy = -1;
            float bestDist = 36.0f;
            for (unsigned ei = 0; ei < (unsigned)enemies_.Size(); ++ei) {
                if (!enemies_[ei].alive_ || !enemies_[ei].node_) continue;
                Vector3 ep = enemies_[ei].node_->GetPosition() + Vector3(0, 0.9f, 0);
                float d = (ep - muzzleOrig).Length();
                if (d < bestDist && HasLineOfSight(muzzleOrig, ep)) {
                    bestDist = d;
                    bestEnemy = (int)ei;
                }
            }

            if (bestEnemy >= 0) {
                Vector3 targetPos = enemies_[bestEnemy].node_->GetPosition() + Vector3(0, 0.92f, 0);
                if (Node* hn = t.headNode_.Get()) hn->LookAt(targetPos);
                if (t.fireTimer_ <= 0.0f) {
                    t.fireTimer_ = 0.27f;
                    // Бирюзовый луч турели
                    Node* tr = scene_->CreateChild("TurretBeam", LOCAL);
                    tr->SetPosition((muzzleOrig + targetPos) * 0.5f);
                    tr->LookAt(targetPos);
                    StaticModel* sm = tr->CreateComponent<StaticModel>();
                    sm->SetModel(boxModel_);
                    if (!turretLaserMat_) turretLaserMat_ = MakeHDRGlow(Color(0.15f, 2.5f, 1.95f, 1.0f));
                    sm->SetMaterial(turretLaserMat_.Get());
                    sm->SetCastShadows(false);
                    tr->SetScale(Vector3(0.025f, 0.025f, (targetPos - muzzleOrig).Length()));
                    AddTracer(tr, 0.06f);

                    if (turretShotSound_) PlaySfx3D(muzzleOrig, turretShotSound_, 0.52f);
                    SpawnFloatingDamage(targetPos, (int)dmg, false);
                    DamageEnemy(enemies_[bestEnemy], dmg);
                }
            } else if (Node* hn = t.headNode_.Get()) {
                hn->Rotate(Quaternion(48.0f * dt, Vector3::UP));
            }
        }
    }

    void TriggerWingSlap() {
        if (meleeCooldown_ > 0.0f || !cameraNode_) return;
        meleeCooldown_ = 0.60f;
        meleeAnimTimer_ = 0.28f;
        inspectTimer_ = 0.0f;
        AddCameraShake(0.06f);
        if (soundSource_ && wingSlapSound_) {
            soundSource_->SetGain(SfxGain(0.85f));
            soundSource_->Play(wingSlapSound_);
        }

        Vector3 camPos = cameraNode_->GetPosition();
        Vector3 camDir = cameraNode_->GetWorldDirection();
        float dmg = 65.0f * (overdriveTimer_ > 0.0f ? 2.0f : 1.0f);
        bool hitAny = false;

        // Удар крылом по курам в конусе 3.0 м перед игроком + сильный отброс
        for (unsigned i = 0; i < (unsigned)enemies_.Size(); ++i) {
            EnemyData& e = enemies_[i];
            if (!e.alive_ || !e.node_) continue;
            Vector3 ep = e.node_->GetPosition() + Vector3(0, 0.9f, 0);
            Vector3 toE = ep - camPos;
            float dist = toE.Length();
            if (dist < 3.1f && (dist < 1.1f || (toE / dist).DotProduct(camDir) > 0.42f)) {
                Vector3 knock = Vector3(toE.x_, 0.0f, toE.z_);
                if (knock.LengthSquared() > 0.001f) knock.Normalize();
                Vector3 pushed = PushOutOfObstacles(e.node_->GetPosition() + knock * 2.2f, 0.55f, 0.55f);
                e.node_->SetPosition(pushed);
                MoveColliderLite(e.colliderIdx_, pushed + Vector3(0, 0.85f, 0));
                SpawnFloatingDamage(ep, (int)dmg, false);
                ShowHitMarker(e.health_ - dmg <= 0.0f, false);
                DamageEnemy(e, dmg);
                hitAny = true;
            }
        }
        // Также можно ударить мишень или взрывную бочку!
        float rDist = 0.0f; Vector3 rHit, rNorm; int rTag = -1; void* rPtr = nullptr;
        if (!hitAny && RaycastLite(camPos, camDir, 2.9f, Collision::ENEMY_MASK | Collision::BARREL_MASK | Collision::MOVING_TARGET_MASK, rDist, rHit, &rTag, &rPtr, &rNorm)) {
            CheckTargetHit(rTag, rPtr, rHit, dmg);
        }
    }

    void UpdateLaserSight() {
        if (!laserDotNode_) return;
        if (!laserOn_ || inMenu_ || gameOver_ || paused_ || photoMode_ || !cameraNode_) {
            laserDotNode_->SetEnabled(false);
            return;
        }
        Vector3 start = cameraNode_->GetPosition();
        Vector3 dir = cameraNode_->GetWorldDirection();
        float hitDist = 0.0f; Vector3 hitPos, hitNorm;
        if (RaycastLite(start, dir, 95.0f, Collision::STATIC_MASK | Collision::TARGET_MASK | Collision::ENEMY_MASK | Collision::BARREL_MASK | Collision::MOVING_TARGET_MASK, hitDist, hitPos, nullptr, nullptr, &hitNorm) && hitDist > 0.4f) {
            laserDotNode_->SetPosition(hitPos + hitNorm * 0.03f);
            float s = Clamp(0.030f + hitDist * 0.0016f, 0.03f, 0.14f);
            laserDotNode_->SetScale(Vector3::ONE * s);
            laserDotNode_->SetEnabled(true);
        } else {
            laserDotNode_->SetEnabled(false);
        }
    }

    // =========================================================================
    // 2.3 ГРЭППЛ-КРЮК [Z], ОРБИТАЛЬНЫЙ УДАР «ЯЙЦЕГЕДДОН» [X] И 3D-ПОГОДА [F8]
    // =========================================================================

    void TriggerGrapple() {
        if (!cameraNode_ || !scene_) return;
        if (grappleActive_) {
            grappleActive_ = false;
            if (grappleBeamNode_) grappleBeamNode_->SetEnabled(false);
            return;
        }
        if (grappleCooldown_ > 0.0f) return;

        Vector3 origin = cameraNode_->GetPosition();
        Vector3 dir    = cameraNode_->GetWorldDirection();
        float hitDist  = 0.0f;
        Vector3 hitPos, hitNorm;
        if (!RaycastLite(origin, dir, 58.0f, Collision::STATIC_MASK | Collision::TARGET_MASK | Collision::ENEMY_MASK | Collision::BARREL_MASK | Collision::MOVING_TARGET_MASK, hitDist, hitPos, nullptr, nullptr, &hitNorm) || hitDist < 2.2f) {
            ShowMessage("Грэппл-крюк [Z]: нет точки зацепа в пределах 58 м");
            PlayEmptyClickSound();
            return;
        }

        grappleActive_   = true;
        grappleTime_     = 1.45f;
        grappleCooldown_ = 3.2f * powf(0.88f, (float)perkSpdLvl_);
        // ЯКОРЬ ОТОДВИГАЕМ ОТ ПОВЕРХНОСТИ. Раньше крюк цеплялся ровно за
        // точку попадания — то есть за плоскость стены. Тяга вела игрока В
        // стену, и на входе он оказывался внутри бокса: ровно то, что игрок
        // и получил («провалился внутрь стенки и не могу выйти»). Отступаем
        // по нормали на 1.15 м — радиус игрока плюс запас — чтобы якорь был
        // в воздухе перед стеной.
        grappleAnchor_   = hitPos + hitNorm * 1.15f;
        onGround_        = false;
        airborneFromPad_ = true; // фраги на лету с крюка тоже дают аэро-бонус!

        if (!grappleBeamNode_) {
            grappleBeamNode_ = scene_->CreateChild("GrappleBeam", LOCAL);
            StaticModel* bm = grappleBeamNode_->CreateComponent<StaticModel>();
            bm->SetModel(cylModel_ ? cylModel_ : boxModel_);
            bm->SetMaterial(MakeHDRGlow(Color(0.18f, 0.96f, 1.0f, 0.95f), 2.4f).Get());
            bm->SetCastShadows(false);
        }
        grappleBeamNode_->SetEnabled(true);
        if (soundSource_ && grappleSound_) {
            soundSource_->SetGain(SfxGain(0.88f));
            soundSource_->Play(grappleSound_);
        }
        UnlockAchievement(10, "НЕБЕСНЫЙ АБОРДАЖ (зацеп энергетическим крюком [Z])");
        UpdateDashAndBuffHUD();
    }

    void UpdateGrapple(float dt) {
        if (!grappleActive_ || !cameraNode_) {
            if (grappleBeamNode_) grappleBeamNode_->SetEnabled(false);
            return;
        }
        grappleTime_ -= dt;
        Vector3 handPos = cameraNode_->GetPosition() + cameraNode_->GetWorldRight() * 0.28f - Vector3(0.0f, 0.22f, 0.0f);
        Vector3 seg = grappleAnchor_ - handPos;
        float len = seg.Length();
        if (grappleTime_ <= 0.0f || len < 1.8f) {
            grappleActive_ = false;
            if (grappleBeamNode_) grappleBeamNode_->SetEnabled(false);
            return;
        }
        if (grappleBeamNode_) {
            grappleBeamNode_->SetPosition((handPos + grappleAnchor_) * 0.5f);
            Quaternion q;
            q.FromRotationTo(Vector3::UP, seg / Max(0.001f, len));
            grappleBeamNode_->SetRotation(q);
            float pulse = 0.038f + 0.014f * sinf(timeAcc_ * 34.0f);
            grappleBeamNode_->SetScale(Vector3(pulse, len, pulse));
            grappleBeamNode_->SetEnabled(true);
        }
    }

    void TriggerOrbitalStrike() {
        if (!cameraNode_ || !scene_) return;
        if (orbitalCharge_ < 99.9f) {
            if (credits_ >= Cyber::ORBITAL_EMERGENCY_CREDITS) {
                credits_ -= Cyber::ORBITAL_EMERGENCY_CREDITS;
                PushKillFeed("[ОРБИТА] СРОЧНЫЙ ВЫЗОВ ЗА " + String(Cyber::ORBITAL_EMERGENCY_CREDITS) + "¤!");
            } else {
                ShowMessage("Орбитальный удар [X]: заряд " + String((int)orbitalCharge_) + "% (или " +
                            String(Cyber::ORBITAL_EMERGENCY_CREDITS) + "¤ для мгновенного залпа)");
                PlayEmptyClickSound();
                return;
            }
        } else {
            orbitalCharge_ = 0.0f;
        }

        Vector3 origin = cameraNode_->GetPosition();
        Vector3 dir    = cameraNode_->GetWorldDirection();
        float hitDist  = 0.0f;
        Vector3 strikePos = origin + Vector3(dir.x_, 0.0f, dir.z_).Normalized() * 18.0f;
        strikePos.y_ = GameConstants::FLOOR_Y;
        if (RaycastLite(origin, dir, 120.0f, Collision::STATIC_MASK | Collision::TARGET_MASK | Collision::ENEMY_MASK | Collision::BARREL_MASK | Collision::MOVING_TARGET_MASK, hitDist, strikePos)) {
            strikePos.y_ = Max(GameConstants::FLOOR_Y, strikePos.y_);
        }

        // Создаём исполинский 65-метровый ионный столб с небес + ударное кольцо
        OrbitalStrikeFX fx;
        fx.pos_    = strikePos;
        fx.ttl_    = 1.25f;
        fx.maxTtl_ = 1.25f;
        fx.beamNode_ = scene_->CreateChild("OrbitalBeam", LOCAL);
        fx.beamNode_->SetPosition(strikePos + Vector3(0.0f, 32.0f, 0.0f));
        fx.beamNode_->SetScale(Vector3(2.8f, 64.0f, 2.8f));
        StaticModel* bm = fx.beamNode_->CreateComponent<StaticModel>();
        bm->SetModel(cylModel_ ? cylModel_ : boxModel_);
        bm->SetMaterial(MakeHDRGlow(Color(0.32f, 0.96f, 1.0f, 0.92f), 3.4f).Get());
        bm->SetCastShadows(false);

        Node* coreLightN = fx.beamNode_->CreateChild("OrbitalLight", LOCAL);
        coreLightN->SetPosition(Vector3(0.0f, -0.45f, 0.0f));
        Light* ol = coreLightN->CreateComponent<Light>();
        ol->SetLightType(LIGHT_POINT);
        ol->SetColor(Color(0.45f, 0.95f, 1.0f));
        ol->SetBrightness(4.8f);
        ol->SetRange(28.0f);

        fx.ringNode_ = scene_->CreateChild("OrbitalRing", LOCAL);
        fx.ringNode_->SetPosition(Vector3(strikePos.x_, GameConstants::FLOOR_Y + 0.12f, strikePos.z_));
        fx.ringNode_->SetScale(Vector3(2.0f, 0.08f, 2.0f));
        StaticModel* rm = fx.ringNode_->CreateComponent<StaticModel>();
        rm->SetModel(cylModel_ ? cylModel_ : sphereModel_);
        rm->SetMaterial(MakeHDRGlow(Color(1.0f, 0.84f, 0.25f, 0.9f), 2.8f).Get());
        rm->SetCastShadows(false);
        if ((unsigned)orbitalStrikes_.Size() >= MAX_ORBITAL_STRIKES) {
            if (orbitalStrikes_[0].beamNode_) orbitalStrikes_[0].beamNode_->Remove();
            if (orbitalStrikes_[0].ringNode_) orbitalStrikes_[0].ringNode_->Remove();
            orbitalStrikes_.Erase(0);
        }
        orbitalStrikes_.Push(fx);

        if (soundSource_ && orbitalSound_) {
            soundSource_->SetGain(SfxGain(0.96f));
            soundSource_->Play(orbitalSound_);
        }
        AddCameraShake(0.24f);
        CreateExplosionEffect(strikePos + Vector3(0, 0.6f, 0));

        float maxDmg = Cyber::ORBITAL_BASE_DAMAGE * (1.0f + 0.15f * (float)perkDmgLvl_) * (overdriveTimer_ > 0.0f ? 1.5f : 1.0f);
        int strikeKills = 0;
        for (unsigned i = 0; i < (unsigned)enemies_.Size(); ++i) {
            EnemyData& e = enemies_[i];
            if (!e.alive_ || !e.node_) continue;
            float d = (e.node_->GetPosition() - strikePos).Length();
            if (d <= Cyber::ORBITAL_RADIUS) {
                float dmg = maxDmg * (1.0f - 0.55f * (d / Cyber::ORBITAL_RADIUS));
                bool wasAlive = e.alive_;
                SpawnFloatingDamage(e.node_->GetPosition() + Vector3(0, 1.4f, 0), (int)dmg, true);
                DamageEnemy(e, dmg);
                if (wasAlive && !e.alive_) ++strikeKills;
            }
        }
        for (unsigned bi = 0; bi < (unsigned)barrels_.Size(); ++bi) {
            if (!barrels_[bi].exploded_ && (barrels_[bi].home_ - strikePos).Length() <= Cyber::ORBITAL_RADIUS)
                DetonateBarrel(barrels_[bi]);
        }

        if (strikeKills >= 3) {
            slowMoTimer_ = Max(slowMoTimer_, 0.42f);
            UnlockAchievement(11, "ЯЙЦЕГЕДДОН С ОРБИТЫ (3+ кур одним орбитальным залпом)");
        }
        ShowWaveBanner("[!] ОРБИТАЛЬНЫЙ УДАР «ЯЙЦЕГЕДДОН»!", Color(0.32f, 0.96f, 1.0f));
        UpdateDashAndBuffHUD();
        UpdateScoreDisplay();
    }

    void UpdateOrbitalStrikes(float dt) {
        for (unsigned i = orbitalStrikes_.Size(); i-- > 0; ) {
            OrbitalStrikeFX& fx = orbitalStrikes_[i];
            fx.ttl_ -= dt;
            if (fx.ttl_ <= 0.0f) {
                if (fx.beamNode_) fx.beamNode_->Remove();
                if (fx.ringNode_) fx.ringNode_->Remove();
                orbitalStrikes_.Erase(i);
                continue;
            }
            float u = 1.0f - Clamp(fx.ttl_ / fx.maxTtl_, 0.0f, 1.0f);
            if (fx.beamNode_) {
                float w = Max(0.05f, 3.2f * (1.0f - u * u));
                fx.beamNode_->SetScale(Vector3(w, 64.0f, w));
            }
            if (fx.ringNode_) {
                float r = 2.0f + u * Cyber::ORBITAL_RADIUS * 2.0f;
                fx.ringNode_->SetScale(Vector3(r, Max(0.02f, 0.10f * (1.0f - u)), r));
            }
        }
    }

    void UpdateWeatherParticles(float dt) {
        if (!scene_ || !cameraNode_) return;
        if (gfxQualityIdx_ <= 0) {
            if (!weatherMotes_.Empty()) {
                for (unsigned i = 0; i < (unsigned)weatherMotes_.Size(); ++i)
                    if (weatherMotes_[i].node_) weatherMotes_[i].node_->Remove();
                weatherMotes_.Clear();
            }
            return;
        }
        if (weatherAtmBuilt_ != atmosphereIdx_ || weatherMotes_.Empty()) {
            for (unsigned i = 0; i < (unsigned)weatherMotes_.Size(); ++i)
                if (weatherMotes_[i].node_) weatherMotes_[i].node_->Remove();
            weatherMotes_.Clear();
            weatherAtmBuilt_ = atmosphereIdx_;

            static const Color kMoteCol[4] = {
                Color(1.0f, 0.72f, 0.26f, 0.85f), // Закат: золотые искры
                Color(0.20f, 0.92f, 1.0f, 0.85f), // Кибер-полночь: неоновый дождь
                Color(1.0f, 0.22f, 0.28f, 0.85f), // Затмение: восходящий багровый пепел
                Color(0.86f, 0.95f, 1.0f, 0.90f), // Арктика: снежная метель
            };
            SharedPtr<Material> wMat = MakeHDRGlow(kMoteCol[Clamp(atmosphereIdx_, 0, 3)], 1.55f);
            const int kCount = 36;
            for (int i = 0; i < kCount; ++i) {
                WeatherMote m;
                m.node_ = scene_->CreateChild("WeatherMote", LOCAL);
                m.offset_ = Vector3((float)(RandMod(320) - 160) * 0.1f,
                                    (float)(RandMod(140)) * 0.1f - 2.0f,
                                    (float)(RandMod(320) - 160) * 0.1f);
                m.speed_ = 2.2f + (float)(RandMod(30)) * 0.1f;
                m.phase_ = (float)(RandMod(628)) * 0.01f;
                if (atmosphereIdx_ == 1) m.node_->SetScale(Vector3(0.025f, 0.42f, 0.025f));
                else                     m.node_->SetScale(Vector3(0.055f, 0.055f, 0.055f));
                StaticModel* sm = m.node_->CreateComponent<StaticModel>();
                sm->SetModel(boxModel_);
                sm->SetMaterial(wMat.Get());
                sm->SetCastShadows(false);
                weatherMotes_.Push(m);
            }
        }

        Vector3 camPos = cameraNode_->GetPosition();
        for (unsigned i = 0; i < (unsigned)weatherMotes_.Size(); ++i) {
            WeatherMote& m = weatherMotes_[i];
            if (!m.node_) continue;
            m.phase_ += dt * 1.8f;
            if (atmosphereIdx_ == 1) {
                m.offset_.y_ -= m.speed_ * 3.6f * dt; // неоновый ливень вниз
                if (m.offset_.y_ < -3.0f) m.offset_.y_ = 11.0f;
            } else if (atmosphereIdx_ == 2) {
                m.offset_.y_ += m.speed_ * 0.9f * dt; // восходящий пепел затмения
                m.offset_.x_ += sinf(m.phase_) * 0.7f * dt;
                if (m.offset_.y_ > 11.0f) m.offset_.y_ = -2.5f;
            } else if (atmosphereIdx_ == 3) {
                m.offset_.y_ -= m.speed_ * 1.15f * dt; // арктический снегопад
                m.offset_.x_ += cosf(m.phase_) * 1.4f * dt;
                if (m.offset_.y_ < -2.5f) m.offset_.y_ = 10.5f;
            } else {
                m.offset_.y_ += sinf(m.phase_) * 0.45f * dt; // парящие золотые искры заката
                m.offset_.x_ += cosf(m.phase_ * 0.7f) * 0.45f * dt;
            }
            if (m.offset_.x_ > 16.0f) m.offset_.x_ -= 32.0f;
            if (m.offset_.x_ < -16.0f) m.offset_.x_ += 32.0f;
            m.node_->SetPosition(camPos + m.offset_);
        }
    }

    // =========================================================================
    // Контроллер игрока: движение + прыжки + присед + реактивный рывок
    // =========================================================================

    float ProbeGround(const Vector3& feetPos) {
        float bestY = -1e6f;
        const float probeTop = feetPos.y_ + eyeHeight_ * 0.5f;
        const float probeLen = eyeHeight_ + 3.0f;
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                Vector3 offset(sx * 0.22f, 0.0f, sz * 0.22f);
                float dist; Vector3 hitPoint;
                if (RaycastLite(Vector3(feetPos.x_ + offset.x_, probeTop, feetPos.z_ + offset.z_),
                                Vector3(0, -1, 0), probeLen, Collision::STATIC_MASK | Collision::BARREL_MASK | Collision::MOVING_TARGET_MASK, dist, hitPoint)) {
                    bestY = Max(bestY, hitPoint.y_);
                }
            }
        }
        return bestY;
    }

    bool HeadBlocked(const Vector3& feetPos) {
        float dist; Vector3 hitPoint;
        if (RaycastLite(Vector3(feetPos.x_, feetPos.y_ + 0.1f, feetPos.z_),
                        Vector3(0, 1, 0), GameConstants::PLAYER_HEIGHT + 0.1f, Collision::STATIC_MASK | Collision::BARREL_MASK | Collision::MOVING_TARGET_MASK, dist, hitPoint)) {
            return dist > 0.05f && dist < GameConstants::PLAYER_HEIGHT;
        }
        return false;
    }

    // ── Коллизии игрока через Lite-реестр ────────────────────────────────
    // Три тонкие обёртки над MoveSolve: «занято ли», «вытолкни», «спаси».
    // Держим их в одном месте, чтобы логика мира (какие слои участвуют) не
    // расползалась по HandleMovement.
    bool BlockedLite(const Vector3& center, float radius, int tagMask) const {
        for (unsigned i = 0; i < (unsigned)colliders_.Size(); ++i) {
            const Lite::Collider& c = colliders_[i];
            if (c.tag == Collision::REMOVED) continue;
            if (!(tagMask & Collision::Mask(static_cast<Collision::Tag>(c.tag)))) continue;
            const float dx = std::fabs(center.x_ - c.center.x_);
            const float dz = std::fabs(center.z_ - c.center.z_);
            if (c.sphere) {
                // Сфера-коллайдер: горизонтальное расстояние + радиус.
                const float hx = std::fmax(dx - c.half.x_, 0.0f);
                const float hz = std::fmax(dz - c.half.x_, 0.0f);
                if (hx * hx + hz * hz < radius * radius &&
                    std::fabs(center.y_ - c.center.y_) < c.half.y_ + radius) return true;
                continue;
            }
            if (dx > c.half.x_ + radius || dz > c.half.z_ + radius) continue;
            if (std::fabs(center.y_ - c.center.y_) > c.half.y_ + radius) continue;
            // Круг против прямоугольника: ближайшая точка, а не «квадрат».
            const float qx = std::fmax(dx - c.half.x_, 0.0f);
            const float qz = std::fmax(dz - c.half.z_, 0.0f);
            if (qx * qx + qz * qz < radius * radius) return true;
        }
        return false;
    }

    // Собираем ближайшие боксы в формат MoveSolve и выталкиваем игрока.
    // Возвращает число шагов выталкивания (0 — нечего исправлять).
    int ResolvePlayerOverlapsLite(Vector3& feet, float radius, float height) {
        MoveSolve::BoxT<Vector3> boxes[24];
        int count = 0;
        const float reach = 4.0f;   // боксы дальше не могут пересекать капсулу
        for (unsigned i = 0; i < (unsigned)colliders_.Size() && count < 24; ++i) {
            const Lite::Collider& c = colliders_[i];
            if (c.tag != Collision::STATIC && c.tag != Collision::BARREL) continue;
            if (std::fabs(c.center.x_ - feet.x_) > c.half.x_ + reach) continue;
            if (std::fabs(c.center.z_ - feet.z_) > c.half.z_ + reach) continue;
            MoveSolve::BoxT<Vector3> b;
            b.center = c.center;
            b.half = c.sphere ? Vector3(c.half.x_, c.half.y_, c.half.x_) : c.half;
            boxes[count++] = b;
        }
        if (count == 0) return 0;
        return MoveSolve::ResolveOverlaps(feet, radius, height, boxes, count);
    }

    bool UnstuckPlayerLite(Vector3& feet, float radius, float height, const Vector3& fallback) {
        auto blocked = [this, radius](const Vector3& f, float, float h) {
            return BlockedLite(Vector3(f.x_, f.y_ + 0.40f, f.z_), radius,
                               Collision::STATIC_MASK | Collision::BARREL_MASK | Collision::MOVING_TARGET_MASK)
                || BlockedLite(Vector3(f.x_, f.y_ + h - 0.45f, f.z_), radius,
                               Collision::STATIC_MASK | Collision::BARREL_MASK | Collision::MOVING_TARGET_MASK);
        };
        const bool freed = MoveSolve::Unstuck(feet, radius, height, blocked, fallback, 14.0f);
        if (freed) MoveColliderSanity();
        return freed;
    }

    // После «телепорта» игрока зажатые клавиши и курсор не должны считать,
    // что мир сломался: сбрасываем буферы прыжка/рывка.
    void MoveColliderSanity() {
        jumpBufferTimer_ = 0.0f;
        coyoteTimer_ = 0.0f;
        grappleActive_ = false;
    }

    void HandleMovement(float dt) {
        auto* input = GetSubsystem<Input>();

        Vector3 camPos = cameraNode_->GetPosition();
        Vector3 feetPos(camPos.x_, camPos.y_ - eyeHeight_, camPos.z_);

        Quaternion yawRot(0.0f, yaw_, 0.0f);
        Vector3 forward = yawRot * Vector3(0.0f, 0.0f, 1.0f);
        Vector3 right = yawRot * Vector3(1.0f, 0.0f, 0.0f);

        Vector3 wishDir = Vector3::ZERO;
        // Привязки из настроек (src/KeyBinds.h): игрок мог переназначить WASD.
        if (KeyHeld(input, keyBinds_.forward)) wishDir += forward;
        if (KeyHeld(input, keyBinds_.back))    wishDir -= forward;
        if (KeyHeld(input, keyBinds_.right))   wishDir += right;
        if (KeyHeld(input, keyBinds_.left))    wishDir -= right;
        // Левый стик геймпада: та же нормализация ниже, поэтому диагональ не быстрее.
        wishDir += forward * padIntent_.moveY + right * padIntent_.moveX;
        if (wishDir.LengthSquared() > 0.0f) wishDir.Normalize();

        bool wantCrouch = input->GetKeyDown(KEY_LCTRL) || input->GetKeyDown(KEY_RCTRL) || KeyHeld(input, 'c') ||
                          padIntent_.crouch;   // LT геймпада (src/Gamepad.h)
        if (!wantCrouch && isCrouching_ && HeadBlocked(feetPos)) {
            wantCrouch = true;
        }
        isCrouching_ = wantCrouch;
        float targetEye = isCrouching_ ? GameConstants::PLAYER_HEIGHT_CROUCH : GameConstants::PLAYER_HEIGHT;
        eyeHeight_ = Lerp(eyeHeight_, targetEye, Min(1.0f, GameConstants::CROUCH_TRANSITION_SPEED * dt));

        if (grappleActive_) {
            bool releaseNow = false;
            Vector3 pull = Lite::ComputeGrapplePullT(camPos, grappleAnchor_,
                                                     28.0f * (1.0f + 0.06f * (float)perkSpdLvl_),
                                                     2.0f, releaseNow);
            if (releaseNow) {
                grappleActive_ = false;
                verticalVelocity_ = Max(verticalVelocity_, pull.y_);
                if (grappleBeamNode_) grappleBeamNode_->SetEnabled(false);
            } else {
                const Vector3 pullVel(pull.x_, 0.0f, pull.z_);
                // Проверяем, куда тяга приведёт на следующем кадре: если там
                // стена — не влетаем в неё, а мягко отпускаем крюк. Без этой
                // проверки крюк был самым быстрым способом попасть внутрь
                // геометрии (тяга 28 м/с против шага 0.15 м у обычного бега).
                Vector3 probe(camPos.x_ + pullVel.x_ * dt,
                              camPos.y_ - eyeHeight_ + 0.40f,
                              camPos.z_ + pullVel.z_ * dt);
                const bool wouldHit = BlockedLite(probe, 0.38f, Collision::STATIC_MASK | Collision::BARREL_MASK);
                if (wouldHit) {
                    grappleActive_ = false;
                    if (grappleBeamNode_) grappleBeamNode_->SetEnabled(false);
                    playerVelocity_ = Vector3::ZERO;
                    verticalVelocity_ = Max(verticalVelocity_, 1.5f);
                    ShowMessage("Крюк отпущен: на пути стена");
                } else {
                    playerVelocity_ = pullVel;
                    verticalVelocity_ = pull.y_;
                    onGround_ = false;
                }
            }
        } else if (dashTimer_ > 0.0f) {
            // 20.5 м/с при dt=0.02 — это 0.41 м за кадр при радиусе 0.35:
            // именно поэтому ниже движение идёт через Sweep, а не «сдвиг на
            // вектор»: иначе рывок проскакивал сквозь тонкие стойки.
            playerVelocity_ = dashDir_ * (20.5f * (1.0f + 0.08f * (float)perkSpdLvl_));
        } else {
            float speed = GameConstants::PLAYER_SPEED * (1.0f + 0.08f * (float)perkSpdLvl_);
            if (overdriveTimer_ > 0.0f) speed *= 1.18f;
            if (isCrouching_) speed *= GameConstants::PLAYER_CROUCH_MULTIPLIER;
            else if (isSprinting_ && wishDir.DotProduct(forward) > 0.0f && !isAiming_)
                speed *= GameConstants::PLAYER_SPRINT_MULTIPLIER;
            if (isAiming_) speed *= 0.6f;
            if (minigunSpinupActive_) speed *= 0.35f;

            Vector3 targetVel = wishDir * speed;
            float accel = onGround_ ? 14.0f : 4.0f;
            playerVelocity_ = Lerp(playerVelocity_, targetVel, Min(1.0f, accel * dt));
        }

        float gravMul = (gameMode_ == MODE_ARENA) ? Cyber::GetMutatorInfo(activeMutator_).gravityMul : 1.0f;
        if (!grappleActive_)
            verticalVelocity_ -= GameConstants::GRAVITY * gravMul * dt;

        if (onGround_) coyoteTimer_ = GameConstants::COYOTE_TIME;
        else coyoteTimer_ -= dt;
        if (jumpBufferTimer_ > 0.0f) jumpBufferTimer_ -= dt;

        bool wantJump = KeyHeld(input, keyBinds_.jump);
        if (wantJump && jumpBufferTimer_ <= 0.0f) jumpBufferTimer_ = GameConstants::JUMP_BUFFER_TIME;

        if (jumpBufferTimer_ > 0.0f && coyoteTimer_ > 0.0f) {
            verticalVelocity_ = GameConstants::JUMP_IMPULSE;
            jumpBufferTimer_ = 0.0f;
            coyoteTimer_ = 0.0f;
            onGround_ = false;
            landDuckOffset_ = -0.03f;
            PlayJumpSound();
        }

        // ── Горизонтальное движение с разрешением коллизий ────────────────
        // Раньше здесь стояли четыре горизонтальных луча из точки на высоте
        // 0.4 м. У этого подхода три дырки, и все три игрок уже находил:
        //
        //  * попав ВНУТРЬ бокса, лучи выталкивают в противоположные стороны и
        //    в сумме дают ноль — игрок остаётся в стене навсегда (ровно то,
        //    что случилось после прыжка с батута: он подбрасывает на 14.6 м/с,
        //    игрок влетает в стену сверху, а лучи на высоте 0.4 м этого не
        //    видят и выталкивать не могут);
        //  * на 14.6 м/с при кадре 0.1 с смещение 1.46 м — проверка только
        //    конечной точки пропускает игрока сквозь стену;
        //  * в углу две стены гасят друг друга, и игрок «залипает».
        //
        // Теперь: капсула против боксов, выталкивание по кратчайшей оси,
        // sweep по всему пути (шаг не больше 0.15 м) и скольжение вдоль стены.
        const float radius = 0.35f;
        const float playerH = isCrouching_ ? GameConstants::PLAYER_HEIGHT_CROUCH
                                           : GameConstants::PLAYER_HEIGHT;

        auto blockedAt = [this, radius](const Vector3& feet, float h) {
            // Нижняя сфера — на уровне середины голени: так игрок не
            // «наезжает» на бордюр, но и не залезает на стену.
            const Vector3 low(feet.x_, feet.y_ + 0.40f, feet.z_);
            const Vector3 high(feet.x_, feet.y_ + h - 0.45f, feet.z_);
            return BlockedLite(low, radius, Collision::STATIC_MASK | Collision::BARREL_MASK | Collision::MOVING_TARGET_MASK)
                || BlockedLite(high, radius, Collision::STATIC_MASK | Collision::BARREL_MASK | Collision::MOVING_TARGET_MASK);
        };

        Vector3 newPos = feetPos;
        {
            // Сначала выталкиваем, если игрок УЖЕ внутри геометрии (спавн,
            // телепорт, батут, лаг). Без этого следующий шаг начинается из
            // стены, и ни один sweep не поможет.
            Vector3 cur = feetPos;
            if (blockedAt(cur, playerH)) {
                // Собираем боксы вокруг игрока и решаем «в лоб».
                lastStuckFrames_++;
                const int resolved = ResolvePlayerOverlapsLite(cur, radius, playerH);
                if (resolved == 0) {
                    // Даже по кратчайшей оси выхода нет (угол/замурован).
                    Vector3 fallback(0.0f, GameConstants::FLOOR_Y, 0.0f);
                    if (UnstuckPlayerLite(cur, radius, playerH, fallback)) {
                        verticalVelocity_ = 0.0f;
                        ShowMessage("Вытащил из геометрии — не должен был здесь оказаться");
                    }
                }
            } else {
                lastStuckFrames_ = 0;
            }

            const Vector3 delta(playerVelocity_.x_ * dt, 0.0f, playerVelocity_.z_ * dt);
            auto blockedFn = [&](const Vector3& feet, float rr, float h) { (void)rr; return blockedAt(feet, h); };
            const MoveSolve::MoveResult mv = MoveSolve::Sweep(cur, delta, radius, playerH, blockedFn, 0.15f);
            if (mv.blockedFull && !mv.slid) {
                // Полный упор: гасим горизонтальную скорость, иначе игрок
                // «накапливает» её в стену и на следующем кадре дёргается.
                playerVelocity_.x_ = 0.0f;
                playerVelocity_.z_ = 0.0f;
            }
            newPos = cur;
        }

        float arenaSize = GameConstants::ARENA_SIZE * GameConstants::TILE_SIZE / 2.0f;
        newPos.x_ = Clamp(newPos.x_, -arenaSize + 2.0f, arenaSize - 2.0f);
        newPos.z_ = Clamp(newPos.z_, -arenaSize + 2.0f, arenaSize - 2.0f);

        newPos.y_ += verticalVelocity_ * dt;
        float groundY = ProbeGround(newPos);
        if (groundY < -1e5f) groundY = 0.0f;

        bool wasOnGround = onGround_;
        if (verticalVelocity_ <= 0.0f && newPos.y_ <= groundY + 0.02f) {
            fallSpeedOnLand_ = -verticalVelocity_;
            newPos.y_ = groundY;
            verticalVelocity_ = 0.0f;
            onGround_ = true;
            airborneFromPad_ = false;
            if (!wasOnGround) {
                float impact = Clamp(fallSpeedOnLand_ / 12.0f, 0.0f, 1.0f);
                landDuckOffset_ = -GameConstants::LAND_DUCK_AMOUNT * impact;
                camShakeAmount_ = Max(camShakeAmount_, impact * 0.06f);
                if (impact > 0.15f) PlayLandSound(impact);
            }
        } else if (newPos.y_ > groundY + 0.05f) {
            onGround_ = false;
        }
        groundY_ = groundY;

        cameraNode_->SetPosition(Vector3(newPos.x_, newPos.y_ + eyeHeight_, newPos.z_));
        UpdateDynamicCamera(dt, playerVelocity_.Length());
    }

    // =========================================================================
    // Динамическая 4K камера от 1-го лица (настраиваемый FOV + эффекты рывка)
    // =========================================================================

    void UpdateDynamicCamera(float dt, float horizSpeed) {
        Camera* camera = cameraNode_->GetComponent<Camera>();

        float speedRatio = Clamp(horizSpeed / GameConstants::PLAYER_SPEED, 0.0f, 2.0f);
        float targetIntensity = (onGround_ && horizSpeed > 0.5f && !isAiming_) ? Min(speedRatio, 1.5f) : 0.0f;
        headBobIntensity_ = Lerp(headBobIntensity_, targetIntensity, Min(1.0f, 8.0f * dt));
        headBobPhase_ += GameConstants::HEAD_BOB_FREQ * dt * (0.6f + speedRatio * 0.7f);

        float amp = GameConstants::HEAD_BOB_AMP * headBobIntensity_;
        float bobY = fabsf(sinf(headBobPhase_)) * amp;
        float bobX = cosf(headBobPhase_ * 0.5f) * amp * 0.7f;

        landDuckOffset_ = Lerp(landDuckOffset_, 0.0f, Min(1.0f, GameConstants::LAND_DUCK_RECOVERY * dt));

        // Затухание экспонентой: линейный Lerp на просадке кадров мог «перелететь»
        // и дать отрицательную тряску. Сдвиг — детерминированный шум на двух
        // косинусах (Feel.h): rand() на каждом кадре читается как баг, а не удар.
        camShakeAmount_ = Feel::DecayShake(camShakeAmount_, dt, GameConstants::CAMERA_SHAKE_DECAY);
        shakePhase_ += dt;
        float shakeOff[2];
        Feel::ShakeOffset(shakePhase_, camShakeAmount_, shakeOff);
        const float shakeX = shakeOff[0];
        const float shakeY = shakeOff[1];

        Vector3 pos = cameraNode_->GetPosition();
        pos.y_ += bobY + landDuckOffset_ + shakeY;
        pos.x_ += shakeX;
        cameraNode_->SetPosition(pos);

        float roll = bobX * 60.0f;
        if (!onGround_ && verticalVelocity_ < -2.0f) {
            roll += Clamp(verticalVelocity_, -15.0f, 0.0f) * GameConstants::FALL_CAM_TILT * 0.15f;
        }
        cameraNode_->SetRotation(Quaternion(pitch_, yaw_, roll));

        float targetFov = fovBase_;
        if (isAiming_) targetFov -= (currentWeapon_ == W_SNIPER ? 38.0f : GameConstants::ADS_FOV_SUB);
        else if (dashTimer_ > 0.0f) targetFov += 11.0f;
        else if (isSprinting_ && horizSpeed > GameConstants::PLAYER_SPEED * 1.1f)
            targetFov += GameConstants::SPRINT_FOV_ADD;
        if (isCrouching_) targetFov -= 4.0f;
        if (!onGround_) targetFov += verticalVelocity_ * 0.35f;
        currentFov_ = Lerp(currentFov_, targetFov, Min(1.0f, 8.0f * dt));
        if (camera) camera->SetFov(Clamp(currentFov_, 35.0f, 120.0f));
    }

    void AddCameraShake(float amount) {
        camShakeAmount_ = Min(camShakeAmount_ + amount, 0.25f);
    }
    
    void UpdateWeaponBob(float dt) {
        if (!weaponNode_) return;
        bool moving = playerVelocity_.LengthSquared() > 0.5f;

        if (moving && !weapon_.isReloading_ && !isAiming_ && inspectTimer_ <= 0.0f) {
            weapon_.weaponBobPhase_ += GameConstants::WEAPON_BOB_FREQUENCY * dt * (0.7f + headBobIntensity_ * 0.6f);

            float bobAmount = GameConstants::WEAPON_BOB_AMOUNT * (0.5f + headBobIntensity_);
            if (isSprinting_ && !isCrouching_) bobAmount *= 2.0f;
            if (isCrouching_) bobAmount *= 0.5f;

            float bobX = cosf(weapon_.weaponBobPhase_) * bobAmount;
            float bobY = fabsf(sinf(weapon_.weaponBobPhase_ * 2.0f)) * bobAmount;

            Vector3 base = WeaponBasePose();
            weaponNode_->SetPosition(Vector3(base.x_ + bobX, base.y_ - bobY, base.z_));
        } else {
            Vector3 currentPos = weaponNode_->GetPosition();
            weaponNode_->SetPosition(Lerp(currentPos, WeaponBasePose(), Min(1.0f, 10.0f * dt)));
        }

        if (wingHandL_ && wingHandR_) {
            float breathe = 8.0f * sinf(timeAcc_ * 2.2f);
            float reload = weapon_.isReloading_ ? 1.0f : 0.0f;
            float slap = meleeAnimTimer_ > 0.0f ? sinf((1.0f - meleeAnimTimer_ / 0.28f) * 3.14159f) * 65.0f : 0.0f;
            wingHandL_->SetRotation(Quaternion( breathe + 30.0f * reload + slap, Vector3(0, 0, 1)));
            wingHandR_->SetRotation(Quaternion(-breathe - 30.0f * reload - slap, Vector3(0, 0, 1)));
        }
    }

    void UpdateWeaponAnimation(float dt) {
        if (!weaponModelNode_) return;
        weaponAnimTime_ += dt;

        // Механические узлы не «замирают» в руках: миниган раскручивается,
        // крио-кольца охлаждаются, а ионная пила продолжает опасно вращаться.
        if (weaponSpinNode_) {
            float speed = 80.0f;
            if (currentWeapon_ == W_MINIGUN)
                speed = minigunSpinupActive_ ? 980.0f : 110.0f;
            else if (currentWeapon_ == W_SAW)
                speed = (weapon_.fireTimer_ > 0.0f) ? 820.0f : 420.0f;
            else if (currentWeapon_ == W_CRYO)
                speed = 120.0f + 24.0f * sinf(weaponAnimTime_ * 2.0f);
            Vector3 axis = (currentWeapon_ == W_SAW) ? Vector3::UP : Vector3::FORWARD;
            weaponSpinNode_->SetRotation(Quaternion(weaponAnimTime_ * speed, axis));
        }

        // Светящиеся ядра дышат постоянно и расширяются во вспышке выстрела.
        if (weaponPulseNode_) {
            float pulse = 1.0f + 0.10f * sinf(weaponAnimTime_ * 5.0f);
            if (muzzleFlashTimer_ > 0.0f) pulse += 0.32f;
            if (currentWeapon_ == W_ARC && weapon_.fireTimer_ > 0.0f) pulse += 0.16f;
            weaponPulseNode_->SetScale(weaponPulseBaseScale_ * pulse);
        }

        // Универсальный визуальный «удар затвора» для энергетических стволов:
        // модель чуть подаётся вперёд на первых кадрах после спина и возвращается.
        if (weaponModelNode_ && weapon_.fireTimer_ > 0.0f) {
            const float rate = Max(0.05f, WEAPON_DEFS[currentWeapon_].fireRate);
            float kick = Clamp(weapon_.fireTimer_ / rate, 0.0f, 1.0f);
            if (currentWeapon_ == W_ARC || currentWeapon_ == W_CRYO || currentWeapon_ == W_SAW)
                weaponModelNode_->SetPosition(Vector3(0.0f, 0.0f, -0.018f * kick));
            else
                weaponModelNode_->SetPosition(Vector3::ZERO);
        } else if (weaponModelNode_) {
            weaponModelNode_->SetPosition(Vector3::ZERO);
        }

        // Новый тяжёлый арсенал имеет отдельный подвижный затвор/кожух.
        // На перезарядке он уходит назад и возвращается с лёгким поворотом;
        // при выстреле получает короткий механический импульс.
        if (weaponSlideNode_) {
            float motion = 0.0f;
            if (weapon_.isReloading_) {
                float duration = Max(0.05f, WEAPON_DEFS[currentWeapon_].reloadTime);
                float progress = Clamp(1.0f - weapon_.reloadTimer_ / duration, 0.0f, 1.0f);
                motion = sinf(progress * 3.1415926f);
            } else if (weapon_.fireTimer_ > 0.0f) {
                float rate = Max(0.05f, WEAPON_DEFS[currentWeapon_].fireRate);
                motion = Clamp(weapon_.fireTimer_ / rate, 0.0f, 1.0f);
            }
            weaponSlideNode_->SetPosition(weaponSlideBasePosition_ + Vector3(0.0f, 0.0f, -0.085f * motion));
            weaponSlideNode_->SetRotation(weaponSlideBaseRotation_ * Quaternion(-8.0f * motion, Vector3::RIGHT));
        }
    }

    Vector3 WeaponBasePose() {
        Vector3 base(0.3f, -0.25f, 0.5f);
        if (isAiming_) return Vector3(0.0f, -0.16f, 0.45f);
        if (meleeAnimTimer_ > 0.0f) {
            float s = sinf((1.0f - meleeAnimTimer_ / 0.28f) * 3.14159f);
            return Vector3(0.18f - 0.14f * s, -0.20f + 0.06f * s, 0.50f + 0.22f * s);
        }
        if (inspectTimer_ > 0.0f) {
            float s = sinf(Clamp((2.1f - inspectTimer_) / 2.1f, 0.0f, 1.0f) * 3.14159f);
            return Vector3(0.14f * (1.0f - 0.6f * s), -0.19f + 0.05f * s, 0.52f);
        }
        if (isCrouching_) base.y_ -= 0.05f;
        if (!onGround_) base.y_ += 0.04f;
        return base;
    }
    
    void ApplyRecoilToWeapon() {
        if (!weaponNode_) return;
        Vector3 basePos = weaponNode_->GetPosition();
        Vector3 recoilOffset(-weapon_.recoilY_ * 0.01f, -weapon_.recoilX_ * 0.01f, -weapon_.recoilX_ * 0.02f);
        weaponNode_->SetPosition(basePos + recoilOffset);
        
        Quaternion recoilRot(weapon_.recoilX_ * 0.5f, -weapon_.recoilY_ * 0.3f, 0.0f);
        if (inspectTimer_ > 0.0f) {
            float t = (2.1f - inspectTimer_) / 2.1f;
            float env = sinf(Clamp(t, 0.0f, 1.0f) * 3.14159f);
            Quaternion inspRot(-14.0f * env, -38.0f * sinf(t * 6.28318f) * env, 24.0f * env);
            recoilRot = recoilRot * inspRot;
        }
        weaponNode_->SetRotation(recoilRot);
    }
    
    void TryFire() {
        if (weapon_.isReloading_ || weapon_.fireTimer_ > 0) return;
        
        if (weapon_.currentAmmo_ <= 0) {
            PlayEmptyClickSound();
            ShowMessage("Магазин пуст! Нажмите R для перезарядки");
            return;
        }
        
        FireWeapon();
    }
    
    // Класс «ощущения» оружия для тряски/отдачи (см. src/Feel.h).
    static int WeaponFeelClass(int w) {
        switch (w) {
        case W_PISTOL: case W_SMG:              return Feel::FEEL_LIGHT;
        case W_RIFLE:  case W_SHOTGUN:          return Feel::FEEL_STANDARD;
        case W_SNIPER: case W_LAUNCHER:         return Feel::FEEL_HEAVY;
        case W_MINIGUN:                         return Feel::FEEL_SPINUP;
        default:                                return Feel::FEEL_STANDARD;
        }
    }

    void FireWeapon() {
        weapon_.currentAmmo_--;
        player_.shotsFired_++;
        
        float rofDiv = (1.0f + 0.12f * (float)perkRofLvl_);
        weapon_.fireTimer_ = (WEAPON_DEFS[currentWeapon_].fireRate / rofDiv) * (overdriveTimer_ > 0.0f ? 0.82f : 1.0f);
        
        // Отдача по классу оружия (Feel.h): тяжёлое бьёт сильнее, миниган дрожит
        // мельче. Боковой увод чередуется по выстрелам, поэтому очередь не
        // уползает строго в одну сторону — раньше rand() давал перекос.
        const int feelClass = WeaponFeelClass(currentWeapon_);
        float kickPitch = 0.0f, kickYaw = 0.0f;
        Feel::RecoilKick(kickPitch, kickYaw, feelClass, player_.shotsFired_);
        float recoilMul = (currentWeapon_ == W_RAILGUN) ? 1.85f : 1.0f;
        weapon_.recoilX_ += GameConstants::RECOIL_AMOUNT * kickPitch * 0.6f * recoilMul;
        weapon_.recoilY_ += kickYaw * 0.5f;
        // Тряска камеры тоже зависит от класса: пистолет — толчок, миниган — дрожь.
        AddCameraShake(Feel::ShotShake(feelClass));
        
        PlayMuzzleFlash();
        PlayShootSound();
        const bool isEnergyWeapon = currentWeapon_ == W_RAILGUN || currentWeapon_ == W_PLASMA ||
                                     currentWeapon_ == W_ARC || currentWeapon_ == W_CRYO || currentWeapon_ == W_SAW;
        if (!isEnergyWeapon) SpawnShellCasing();
        
        const WeaponDef& wdef = WEAPON_DEFS[currentWeapon_];
        float banyaDmgMul = (banyaBuffTier_ >= 2) ? 1.15f : 1.0f;
        float dmg = wdef.damage * (1.0f + 0.14f * (float)perkDmgLvl_) * banyaDmgMul * (overdriveTimer_ > 0.0f ? 2.0f : 1.0f);
        bool anyPelletHit = false;
        if (currentWeapon_ == W_RAILGUN) {
            anyPelletHit = PerformRailgunPierce(dmg, wdef.spread);
        } else if (currentWeapon_ == W_PLASMA) {
            SpawnPlasmaBolt(dmg, wdef.spread);
            anyPelletHit = true;
        } else if (currentWeapon_ == W_ARC) {
            anyPelletHit = PerformArcCannon(dmg, wdef.spread);
        } else {
            for (int p = 0; p < wdef.pellets; ++p) {
                if (PerformRaycast(dmg, wdef.spread)) anyPelletHit = true;
            }
            if (currentWeapon_ == W_CRYO && cameraNode_) {
                // Крио-импульс оставляет холодный след прямо у дульного среза.
                if (!cryoCoreMat_) cryoCoreMat_ = MakeHDRGlow(Color(0.24f, 1.65f, 3.0f, 1.0f));
                CreateShockwave(cameraNode_->GetPosition() + cameraNode_->GetWorldDirection() * 1.25f,
                                cryoCoreMat_.Get(), 0.22f);
            }
        }
        if (anyPelletHit && currentWeapon_ != W_PLASMA) player_.shotsHit_++;

        UpdateAmmoDisplay();
        UpdateAccuracyDisplay();
    }

    // === ARC CANNON [10]: дуговой выстрел с цепным поражением ближайшей стаи ===
    bool PerformArcCannon(float damage, float spread) {
        bool primaryHit = PerformRaycast(damage, spread);
        if (!cameraNode_) return primaryHit;

        Vector3 start = cameraNode_->GetPosition();
        Vector3 dir = (Quaternion(pitch_, yaw_, 0.0f) * Vector3::FORWARD).Normalized();
        float hitDist = 0.0f; Vector3 hitPoint, hitNormal; int hitTag = -1; void* hitPtr = nullptr;
        if (!RaycastLite(start, dir, 120.0f, Collision::STATIC_MASK | Collision::TARGET_MASK | Collision::ENEMY_MASK | Collision::BARREL_MASK | Collision::MOVING_TARGET_MASK,
                         hitDist, hitPoint, &hitTag, &hitPtr, &hitNormal))
            return primaryHit;

        if (!arcCoreMat_) arcCoreMat_ = MakeHDRGlow(Color(2.8f, 1.55f, 0.16f, 1.0f));
        CreateShockwave(hitPoint, arcCoreMat_.Get(), 0.34f);
        int chained = 0;
        Vector<unsigned> chainedIndices;
        // Не порядок массива, а ближайшие цели: цепь должна быть предсказуемой
        // при разных порядках спавна волн и не «пролетать» мимо ближайшей курицы.
        while (chained < 3) {
            int bestIndex = -1;
            float bestDist = 7.5f;
            for (unsigned i = 0; i < (unsigned)enemies_.Size(); ++i) {
                EnemyData& candidate = enemies_[i];
                if (!candidate.alive_ || !candidate.node_ ||
                    (hitTag == Collision::ENEMY && candidate.node_ == static_cast<Node*>(hitPtr))) continue;
                bool alreadyChained = false;
                for (unsigned ci = 0; ci < (unsigned)chainedIndices.Size(); ++ci)
                    if (chainedIndices[ci] == i) { alreadyChained = true; break; }
                if (alreadyChained) continue;
                float candidateDist = (candidate.node_->GetPosition() + Vector3(0, 0.85f, 0) - hitPoint).Length();
                if (candidateDist <= bestDist) {
                    bestDist = candidateDist;
                    bestIndex = (int)i;
                }
            }
            if (bestIndex < 0) break;
            EnemyData& enemy = enemies_[(unsigned)bestIndex];
            Vector3 enemyPoint = enemy.node_->GetPosition() + Vector3(0, 0.85f, 0);
            float chainDamage = damage * (0.54f - 0.09f * (float)chained);
            SpawnTracer(hitPoint, enemyPoint);
            DamageEnemy(enemy, chainDamage);
            SpawnFloatingDamage(enemyPoint, (int)chainDamage, false);
            chainedIndices.Push((unsigned)bestIndex);
            ++chained;
        }
        if (chained > 0) {
            AddCameraShake(0.055f + 0.018f * chained);
            PushKillFeed("[ARC] ДУГОВОЙ РАЗРЯД: цепь x" + String(chained));
        }
        return primaryHit || chained > 0;
    }

    // === Квантовый Рельсотрон [8]: прошивает ВСЕХ врагов, мишени и бочки насквозь! ===
    bool PerformRailgunPierce(float damage, float spread) {
        Quaternion spreadRot(pitch_ + ((float)(RandMod(200) - 100) / 1000.0f) * spread * 57.3f,
                             yaw_   + ((float)(RandMod(200) - 100) / 1000.0f) * spread * 57.3f, 0.0f);
        Vector3 dir = (spreadRot * Vector3::FORWARD).Normalized();
        Vector3 startPos = cameraNode_->GetPosition();

        // Находим первую твёрдую стену/пол (Collision::STATIC)
        float maxDist = 180.0f;
        float wallDist = maxDist;
        Vector3 wallHit = startPos + dir * maxDist;
        Vector3 wallNorm = Vector3::UP;
        if (RaycastLite(startPos, dir, maxDist, Collision::STATIC_MASK, wallDist, wallHit, nullptr, nullptr, &wallNorm)) {
            maxDist = wallDist;
            CreateImpactEffect(wallHit, wallNorm);
        }

        // Яркий гиперзвуковой рельсовый луч + ударные кольца вдоль траектории
        if (!railBeamMat_) railBeamMat_ = MakeHDRGlow(Color(0.25f, 1.95f, 3.2f, 1.0f));
        Vector3 beamFrom = startPos + dir * 0.55f;
        float beamLen = (wallHit - beamFrom).Length();
        if (beamLen > 0.4f) {
            Node* bm = scene_->CreateChild("RailBeam", LOCAL);
            bm->SetPosition((beamFrom + wallHit) * 0.5f);
            bm->LookAt(wallHit);
            StaticModel* sm = bm->CreateComponent<StaticModel>();
            sm->SetModel(cylModel_ ? cylModel_ : boxModel_);
            sm->SetMaterial(railBeamMat_.Get());
            sm->SetCastShadows(false);
            bm->SetScale(Vector3(0.085f, 0.085f, beamLen));
            AddTracer(bm, 0.24f);

            for (float d = 5.0f; d < Min(beamLen, 55.0f); d += 7.0f) {
                CreateShockwave(startPos + dir * d, railBeamMat_.Get(), 0.28f);
            }
        }
        AddCameraShake(0.14f);

        // Проверяем ВСЕ динамические коллайдеры (враги, бочки и мишени), пересекаемые лучом до maxDist!
        struct HitEntry { int tag; void* ptr; Vector3 pt; float dist; };
        Vector<HitEntry> hits;
        for (unsigned ci = 0; ci < (unsigned)colliders_.Size(); ++ci) {
            const Lite::Collider& c = colliders_[ci];
            if (c.tag == Collision::STATIC || c.tag == Collision::REMOVED || !c.ptr) continue;
            float t = c.sphere ? Lite::RaySphere(startPos, dir, c.center, c.half.x_)
                               : Lite::RayBox(startPos, dir, c.center, c.half);
            if (t >= 0.1f && t <= maxDist + 0.25f) {
                hits.Push(HitEntry{ c.tag, c.ptr, startPos + dir * t, t });
            }
        }

        int killsBefore = player_.kills_;
        for (unsigned hi = 0; hi < (unsigned)hits.Size(); ++hi) {
            CheckTargetHit(hits[hi].tag, hits[hi].ptr, hits[hi].pt, damage);
        }
        int killsMade = player_.kills_ - killsBefore;
        if (killsMade >= 2) {
            slowMoTimer_ = Max(slowMoTimer_, 0.34f);
            PushKillFeed("◆ СКВОЗНОЙ РЕЛЬС x" + String(killsMade) + "!");
            UnlockAchievement(5, "СКВОЗНОЙ РЕЛЬС (2+ врага одним выстрелом Railgun)");
        }
        return !hits.Empty();
    }

    // === Плазменный Яйцемёт [9]: рикошетные сгустки биоплазмы с AoE взрывом ===
    void SpawnPlasmaBolt(float damage, float spread) {
        if (!plasmaOrbMat_) plasmaOrbMat_ = MakeHDRGlow(Color(0.20f, 2.8f, 1.45f, 1.0f));
        float rx = ((float)(RandMod(1000) - 500) / 1000.0f) * spread * (isAiming_ ? 0.35f : 1.0f);
        float ry = ((float)(RandMod(1000) - 500) / 1000.0f) * spread * (isAiming_ ? 0.35f : 1.0f);
        Quaternion rot(pitch_ + ry * 57.3f, yaw_ + rx * 57.3f, 0.0f);
        Vector3 dir = (rot * Vector3::FORWARD).Normalized();
        Vector3 start = cameraNode_->GetPosition() + dir * 0.65f + Vector3(0, -0.08f, 0);

        Node* orb = scene_->CreateChild("PlasmaBolt", LOCAL);
        orb->SetPosition(start);
        orb->SetScale(Vector3(0.22f, 0.22f, 0.32f));
        orb->LookAt(start + dir);
        StaticModel* sm = orb->CreateComponent<StaticModel>();
        sm->SetModel(sphereModel_ ? sphereModel_ : boxModel_);
        sm->SetMaterial(plasmaOrbMat_.Get());
        sm->SetCastShadows(false);

        PlasmaBoltData pb;
        pb.node_ = orb;
        pb.vel_ = dir * 46.0f;
        pb.damage_ = damage;
        pb.ttl_ = 2.4f;
        pb.bouncesLeft_ = 1;
        if ((unsigned)playerPlasmaBolts_.Size() >= MAX_PLASMA_BOLTS) {
            if (playerPlasmaBolts_[0].node_) playerPlasmaBolts_[0].node_->Remove();
            playerPlasmaBolts_.Erase(0);
        }
        playerPlasmaBolts_.Push(pb);
    }

    void UpdatePlasmaBolts(float dt) {
        for (unsigned i = playerPlasmaBolts_.Size(); i-- > 0; ) {
            PlasmaBoltData& b = playerPlasmaBolts_[i];
            b.ttl_ -= dt;
            if (b.ttl_ <= 0.0f || !b.node_) {
                if (b.node_) b.node_->Remove();
                playerPlasmaBolts_.Erase(i);
                continue;
            }
            Vector3 pos = b.node_->GetPosition();
            Vector3 step = b.vel_ * dt;
            float len = step.Length();
            if (len < 0.0005f) continue;

            float hd = 0.0f; Vector3 hp, hn; int htag = -1; void* hptr = nullptr;
            if (RaycastLite(pos, step / len, len + 0.14f, Collision::STATIC_MASK | Collision::TARGET_MASK | Collision::ENEMY_MASK | Collision::BARREL_MASK | Collision::MOVING_TARGET_MASK, hd, hp, &htag, &hptr, &hn)) {
                if (htag == Collision::STATIC && b.bouncesLeft_ > 0) {
                    // 1 энергетический рикошет от стены/пола!
                    b.bouncesLeft_--;
                    float vn = b.vel_.DotProduct(hn);
                    if (vn < 0.0f) b.vel_ -= hn * (2.0f * vn);
                    Vector3 np = hp + hn * 0.12f;
                    b.node_->SetPosition(np);
                    b.node_->LookAt(np + b.vel_);
                    CreateHitSpark(hp);
                    continue;
                }
                player_.shotsHit_++;
                UpdateAccuracyDisplay();
                if (htag != Collision::STATIC) CheckTargetHit(htag, hptr, hp, b.damage_);
                // Изумрудный плазменный мини-всплеск по соседям в радиусе 2.8 м
                CreateShockwave(hp, plasmaOrbMat_.Get(), 0.30f);
                for (unsigned ei = 0; ei < (unsigned)enemies_.Size(); ++ei) {
                    if (!enemies_[ei].alive_ || !enemies_[ei].node_) continue;
                    float d = (enemies_[ei].node_->GetPosition() + Vector3(0, 0.8f, 0) - hp).Length();
                    if (d < 2.8f) DamageEnemy(enemies_[ei], b.damage_ * 0.42f * (1.0f - d / 2.8f));
                }
                b.node_->Remove();
                playerPlasmaBolts_.Erase(i);
            } else {
                b.node_->SetPosition(pos + step);
            }
        }
    }
    
    bool PerformRaycast(float damage, float spread) {
        auto* camera = cameraNode_->GetComponent<Camera>();
        if (!camera) return false;
        
        float spreadAngle = spread * (1.0f - player_.GetAccuracy() / 200.0f);
        if (isAiming_) spreadAngle *= 0.35f;
        if (isCrouching_) spreadAngle *= 0.7f;
        if (laserOn_) spreadAngle *= 0.78f;
        if (!onGround_) spreadAngle *= 1.6f;
        float randomX = (float)(RandMod(1000) - 500) / 1000.0f * spreadAngle;
        float randomY = (float)(RandMod(1000) - 500) / 1000.0f * spreadAngle;
        
        Quaternion spreadRot(pitch_ + randomY * 57.3f, yaw_ + randomX * 57.3f, 0.0f);
        Vector3 shootDirection = spreadRot * Vector3(0.0f, 0.0f, 1.0f);
        
        Vector3 startPos = cameraNode_->GetPosition();
        // ION SAW — ближний энергетический диск, а не универсальная винтовка:
        // после 36 м он затухает и больше не достаёт дальние цели.
        const float rayRange = (currentWeapon_ == W_SAW) ? 36.0f : GameConstants::BULLET_RANGE;
        Vector3 endPos = startPos + shootDirection * rayRange;
        
        float hitDist = 0.0f; Vector3 hitPosition; Vector3 hitNormal; int hitTag = -1; void* hitPtr = nullptr;
        bool anyHit = RaycastLite(startPos, shootDirection, rayRange,
                                  Collision::STATIC_MASK | Collision::TARGET_MASK | Collision::ENEMY_MASK | Collision::BARREL_MASK | Collision::MOVING_TARGET_MASK, hitDist, hitPosition, &hitTag, &hitPtr, &hitNormal);
        if (anyHit) {
            SpawnTracer(startPos + shootDirection * 0.6f, hitPosition);
            CreateImpactEffect(hitPosition, hitNormal);
            
            if (currentWeapon_ == W_LAUNCHER) {
                CreateExplosionEffect(hitPosition);
                ApplyExplosionDamage(hitPosition, damage);
                PlayExplosionAt(hitPosition);
                AddCameraShake(0.12f);
                ShowHitMarker(false);
            } else {
                float appliedDamage = damage;
                if (currentWeapon_ == W_SAW) {
                    float distanceT = Clamp(hitDist / rayRange, 0.0f, 1.0f);
                    appliedDamage *= Lerp(1.0f, 0.42f, distanceT);
                }
                CheckTargetHit(hitTag, hitPtr, hitPosition, appliedDamage);
            }
        } else {
            const float tracerRange = Min(rayRange, 55.0f);
            SpawnTracer(startPos + shootDirection * 0.6f, startPos + shootDirection * tracerRange);
            // Промах не должен оставлять пулевую дыру в воздухе.
            CreateImpactEffect(endPos, Vector3::ZERO);
        }
        return anyHit;
    }

    void SpawnTracer(const Vector3& from, const Vector3& to) {
        float len = (to - from).Length();
        if (len < 0.5f || len > 120.0f) return;
        Node* tr = scene_->CreateChild("Tracer", LOCAL);
        tr->SetPosition((from + to) * 0.5f);
        tr->LookAt(to);
        StaticModel* sm = tr->CreateComponent<StaticModel>();
        sm->SetModel(boxModel_);
        if (!tracerMat_) tracerMat_ = MakeHDRGlow(Color(1.0f, 0.88f, 0.45f), 2.4f);
        sm->SetMaterial(tracerMat_.Get());
        sm->SetCastShadows(false);
        tr->SetScale(Vector3(0.018f, 0.018f, len));
        AddTracer(tr, 0.065f);
    }

    void UpdateTracers(float dt) {
        for (unsigned i = tracers_.Size(); i-- > 0; ) {
            tracers_[i].ttl_ -= dt;
            if (tracers_[i].ttl_ <= 0.0f) {
                if (tracers_[i].node_) tracers_[i].node_->Remove();
                tracers_.Erase(i);
            }
        }
    }
    
    void CheckTargetHit(int hitTag, void* hitPtr, const Vector3& hitPosition, float damage) {
        // Взрывоопасные бочки (Collision::BARREL, ptr == Node* бочки)
        if (hitTag == Collision::BARREL && hitPtr) {
            Node* bNode = static_cast<Node*>(hitPtr);
            for (unsigned bi = 0; bi < (unsigned)barrels_.Size(); ++bi) {
                ExplosiveBarrel& eb = barrels_[bi];
                if (!eb.exploded_ && eb.node_ == bNode) {
                    eb.hp_ -= damage;
                    CreateHitSpark(hitPosition);
                    PlayHitSound();
                    bool boom = (eb.hp_ <= 0.0f);
                    ShowHitMarker(boom, false);
                    SpawnFloatingDamage(hitPosition, (int)damage, false);
                    if (boom) DetonateBarrel(eb);
                    break;
                }
            }
            return;
        }

        Node* hitNode = nullptr;
        if ((hitTag == Collision::TARGET || hitTag == Collision::ENEMY || hitTag == Collision::MOVING_TARGET) && hitPtr)
            hitNode = static_cast<Node*>(hitPtr);
        if (!hitNode) return;

        // Роботы-курицы (Collision::ENEMY) + детектор ХЭДШОТОВ по высоте головы курицы!
        if (hitTag == Collision::ENEMY) {
            for (unsigned ei = 0; ei < (unsigned)enemies_.Size(); ++ei) {
                EnemyData& e = enemies_[ei];
                if (e.alive_ && e.node_ == hitNode) {
                    float sc = Max(0.1f, hitNode->GetScale().y_);
                    float headThreshY = hitNode->GetPosition().y_ + 1.04f * sc;
                    bool headshot = (hitPosition.y_ >= headThreshY);
                    float finalDmg = headshot ? (damage * 2.0f) : damage;
                    bool killed = (e.health_ - finalDmg <= 0.0f);

                    ShowHitMarker(killed, headshot);
                    SpawnFloatingDamage(hitPosition, (int)finalDmg, headshot);

                    if (headshot) {
                        player_.headshots_++;
                        if (player_.headshots_ >= 10)
                            UnlockAchievement(1, "КУРИНЫЙ СНАЙПЕР (10 критических хэдшотов)");
                        if (soundSource_ && headshotSound_) {
                            soundSource_->SetGain(SfxGain(0.85f));
                            soundSource_->Play(headshotSound_);
                        }
                        if (killed) PushKillFeed("[CRIT] КРИТИЧЕСКИЙ ХЭДШОТ!");
                    }
                    const Vector3 fromShooter = cameraNode_ ? cameraNode_->GetPosition() : hitPosition;
                    DamageEnemy(e, finalDmg, headshot, hitNode->GetPosition() - fromShooter);
                    if (currentWeapon_ == W_CRYO && e.alive_) {
                        // Попадание крио-лучом режет скорость, но не стакается
                        // бесконечно: свежий импульс только продлевает эффект.
                        e.cryoSlowTimer_ = Max(e.cryoSlowTimer_, 1.35f);
                        e.cryoSlowMul_ = 0.52f;
                    }
                    break;
                }
            }
            return;
        }

        // Мишени тира (Collision::TARGET или Collision::MOVING_TARGET)
        for (unsigned ti = 0; ti < (unsigned)targets_.Size(); ++ti) {
            TargetData& target = targets_[ti];
            if (target.isActive_ && target.node_ == hitNode) {
                bool bullseye = (hitPosition - hitNode->GetPosition()).Length() < 0.35f;
                float finalDmg = bullseye ? (damage * 1.5f) : damage;
                bool killed = (target.health_ - finalDmg <= 0.0f);
                ShowHitMarker(killed, bullseye);
                SpawnFloatingDamage(hitPosition, (int)finalDmg, bullseye);
                target.health_ -= finalDmg;
                CreateHitSpark(hitNode->GetPosition());
                StaticModel* model = hitNode->GetComponent<StaticModel>();
                if (model) model->SetMaterial(targetHitMaterial_);
                PlayHitSound();
                if (target.health_ <= 0) DestroyTarget(target);
                break;
            }
        }
    }

    void DestroyTarget(TargetData& target) {
        target.isActive_ = false;
        const int removedCollider = target.colliderIdx_;
        RemoveColliderLite(removedCollider); // мишень больше не участвует в рейкастах
        target.colliderIdx_ = -1;
        // Движущаяся мишень держит SharedPtr в отдельном Lite-реестре.
        // Убираем запись сразу после уничтожения, а не оставляем «призрак»
        // до следующего полного ResetRangeTargets().
        for (unsigned mi = movingTargetsLite_.Size(); mi-- > 0; ) {
            if (movingTargetsLite_[mi].colliderIdx_ == removedCollider) {
                movingTargetsLite_.Erase(mi);
                break;
            }
        }
        
        // Комбо-очки (серия убийств подряд)
        AddScoreWithCombo(target.scoreValue_);
        player_.kills_++;
        credits_ += 15;
        if (player_.kills_ == 1) UnlockAchievement(0, "ПЕРВОЕ ПЕРО (первая цель уничтожена)");
        
        // Удаляем мишень
        Node* targetNode = target.node_.Get();
        if (targetNode) {
            // Эффект разрушения
            CreateExplosionEffect(targetNode->GetPosition());
            CreateDebrisBurst(targetNode->GetPosition());
            PlayDestroySound();
            
            // Удаляем из сцены
            targetNode->Remove();
        }
        
        // Обновляем UI
        UpdateScoreDisplay();
        
        // Сообщение
        ShowMessage("МИШЕНЬ УНИЧТОЖЕНА! +" + String(target.scoreValue_) + " очков");
        
        // Проверяем, остались ли мишени
        int activeTargets = 0;
        for (const auto& t : targets_) {
            if (t.isActive_) activeTargets++;
        }
        
        if (activeTargets == 0) {
            ShowMessage("ПОЗДРАВЛЯЕМ! ВСЕ МИШЕНИ УНИЧТОЖЕНЫ!\nВаш счет: " + String(player_.score_));
        }
    }
    
    // Пулевое отверстие: тёмный плоский «пятак», развёрнутый по нормали поверхности.
    // DecalSet в этой сборке нет, поэтому это тонкий бокс с TTL и лимитом количества.
    void CreateBulletDecal(const Vector3& position, const Vector3& normal) {
        if (!decalMat_) decalMat_ = MakeTinted(nullptr, nullptr, Color(22, 20, 18));
        Node* d = scene_->CreateChild("BulletHole");
        d->SetPosition(position + normal * 0.012f);
        d->SetScale(Vector3(0.20f, 0.20f, 0.02f));
        Vector3 n = normal.LengthSquared() > 0.001f ? normal.Normalized() : Vector3::UP;
        d->LookAt(position + n * 2.0f);   // тот же приём, что у эффекта попадания
        StaticModel* sm = d->CreateComponent<StaticModel>();
        sm->SetModel(boxModel_);
        sm->SetMaterial(decalMat_.Get());
        sm->SetCastShadows(false);
        decals_.Push(SharedPtr<Node>(d));
        // Лимит декалей зависит от железа: 60 пулевых отверстий это 60 объектов
        // в каждом проходе рендера (а на встройке проходов меньше, но каждый
        // дороже). На iGPU держим 18 — на скорость боя не влияет, на кадры влияет.
        const int decalLimit = (gpuTier_ <= 1) ? 18 : (gpuTier_ == 2 ? 40 : 60);
        if (decals_.Size() > decalLimit) {
            Node* oldest = decals_[0];
            if (oldest) oldest->Remove();
            decals_.Erase(0);
        }
        QueuePendingRemove(d, (gpuTier_ <= 1) ? 8.0f : 12.0f);
    }

    // Ударная волна: кольцо, которое расширяется и исчезает (см. UpdateShockwaves)
    void CreateShockwave(const Vector3& position, Material* overrideMat = nullptr, float ttl = 0.55f) {
        if (!shockMat_) shockMat_ = MakeTinted(nullptr, nullptr, Color(255, 205, 130));
        Material* mat = overrideMat ? overrideMat : shockMat_.Get();
        Node* root = scene_->CreateChild("Shockwave");
        root->SetPosition(Vector3(position.x_, 0.15f, position.z_));
        for (int i = 0; i < 16; ++i) {
            float ang = (float)i * 22.5f;
            float rad = ang * 0.0174533f;
            Node* seg = AddPart(root, Vector3(cosf(rad), 0.0f, sinf(rad)), Vector3(0.42f, 0.05f, 0.16f), mat);
            seg->SetRotation(Quaternion(90.0f - ang, Vector3(0, 1, 0)));
        }
        ShockwaveData sw; sw.node_ = SharedPtr<Node>(root); sw.ttl_ = ttl; sw.max_ = Max(0.02f, ttl);
        AddShockwave(sw);
    }

    void UpdateShockwaves(float dt) {
        for (unsigned i = shockwaves_.Size(); i-- > 0; ) {
            ShockwaveData& sw = shockwaves_[i];
            Node* n = sw.node_.Get();
            if (!n) { shockwaves_.Erase(i); continue; }
            sw.ttl_ -= dt;
            if (sw.ttl_ <= 0.0f) { n->Remove(); shockwaves_.Erase(i); continue; }
            float t = 1.0f - sw.ttl_ / sw.max_;     // 0..1
            float radius = 0.6f + t * 9.0f;          // волна разбегается до 9 м
            n->SetScale(Vector3(radius, 1.0f, radius));
        }
    }

    void CreateImpactEffect(const Vector3& position, const Vector3& normal) {
        const bool hasSurface = normal.LengthSquared() > 0.001f;
        if (haveParticles_ && sparkEffect_) {
            Node* effectNode = scene_->CreateChild("ImpactEffect");
            effectNode->SetPosition(position);
            effectNode->LookAt(position + (hasSurface ? normal : Vector3::UP));

            ParticleEmitter* emitter = effectNode->CreateComponent<ParticleEmitter>();
            emitter->SetEffect(sparkEffect_);

            QueuePendingRemove(effectNode, 1.0f);
        }

        // Отверстие от пули только на реальной поверхности, не в точке промаха.
        if (hasSurface) CreateBulletDecal(position, normal);
    }
    
    void CreateExplosionEffect(const Vector3& position) {
        Node* effectNode = scene_->CreateChild("ExplosionEffect");
        effectNode->SetPosition(position);
        
        // Эмиттер дыма
        if (haveParticles_ && smokeEffect_) {
            ParticleEmitter* smokeEmitter = effectNode->CreateComponent<ParticleEmitter>();
            smokeEmitter->SetEffect(smokeEffect_);
        }
        
        // Точечный свет для вспышки
        Node* lightNode = effectNode->CreateChild("ExplosionLight");
        Light* light = lightNode->CreateComponent<Light>();
        light->SetLightType(LIGHT_POINT);
        light->SetColor(Color(1.0f, 0.5f, 0.0f, 1.0f));
        light->SetRange(10.0f);
        
        // Ударная волна по полу (свет удаляется вместе с узлом эффекта)
        CreateShockwave(position);

        QueuePendingRemove(effectNode, 2.0f);
    }
    
    void PlayMuzzleFlash() {
        // Раньше свет включался и в ТОМ ЖЕ кадре выключался — вспышки не было видно вообще.
        if (muzzleLight_ && muzzleLightNode_) {
            muzzleLightNode_->SetEnabled(true);
            muzzleFlashTimer_ = 0.05f;
        }
    }
    
    void StartReload() {
        // Размер магазина и время перезарядки берём из оружия, а не из глобальных MAX_AMMO/RELOAD_TIME
        // (иначе пистолет с магазином 12 «перезаряжался» до 30 и все стволы перезаряжались за 2 с).
        const WeaponDef& def = WEAPON_DEFS[currentWeapon_];
        if (weapon_.currentAmmo_ >= def.magSize) {
            ShowMessage("Магазин полон!");
            return;
        }
        
        if (weapon_.reserveAmmo_ <= 0) {
            ShowMessage("Нет запасных патронов!");
            return;
        }
        
        weapon_.isReloading_ = true;
        weapon_.reloadTimer_ = def.reloadTime;
        
        PlayReloadSound();
        ShowMessage("Перезарядка...");
    }
    
    void CompleteReload() {
        int needed = WEAPON_DEFS[currentWeapon_].magSize - weapon_.currentAmmo_;
        int available = weapon_.reserveAmmo_;
        int toReload = Min(needed, available);
        
        weapon_.currentAmmo_ += toReload;
        weapon_.reserveAmmo_ -= toReload;
        weapon_.isReloading_ = false;
        weapon_.reloadTimer_ = 0.0f;
        
        ShowMessage("Перезарядка завершена!");
        UpdateAmmoDisplay();
    }
    
    // =========================================================================
    // Звуковые эффекты (заглушки)
    // =========================================================================
    
    float SfxGain(float base) const { return Clamp(base * sfxVolume_, 0.0f, 1.0f); }

    // Пул позиционных источников: 6 штук по кругу хватает, чтобы кудахтанье
    // и шлепки яиц не обрывали друг друга.
    void InitSfx3DPool() {
        if (!sfx3DPool_.Empty()) return;
        for (int i = 0; i < 6; ++i) {
            Node* n = scene_->CreateChild("Sfx3D" + String(i));
            SoundSource3D* src = n->CreateComponent<SoundSource3D>();
            if (!src) continue;
            src->SetGain(0.0f);
            sfx3DPool_.Push(SharedPtr<SoundSource3D>(src));
        }
    }

    void PlaySfx3D(const Vector3& pos, Sound* s, float gain) {
        if (!s || sfx3DPool_.Empty()) return;
        SoundSource3D* src = sfx3DPool_[(unsigned)sfx3DNext_ % sfx3DPool_.Size()];
        ++sfx3DNext_;
        if (!src) return;
        src->GetNode()->SetWorldPosition(pos);
        src->SetGain(SfxGain(gain));
        src->Play(s);
    }

    void PlayCluck(const Vector3& pos, float gain = 0.45f) {
        Sound* s = cluckSounds_[RandMod(2)];
        PlaySfx3D(pos, s, gain);
    }

    // Гильза: летит вправо-вверх от оружия, живёт 1.6 с (физика — UpdateDebrisLite)
    void SpawnShellCasing() {
        if (!weaponNode_) return;
        if (!shellMat_) shellMat_ = MakeTinted(nullptr, nullptr, Color(215, 175, 80));
        Vector3 muzzle = weaponNode_->GetWorldPosition() + weaponNode_->GetWorldDirection() * 0.4f;
        Node* c = scene_->CreateChild("Shell", LOCAL);
        c->SetPosition(muzzle);
        c->SetScale(Vector3(0.035f, 0.035f, 0.09f));
        StaticModel* sm = c->CreateComponent<StaticModel>();
        sm->SetModel(cylModel_ ? cylModel_ : boxModel_);
        sm->SetMaterial(shellMat_.Get());
        sm->SetCastShadows(false);
        Vector3 right = weaponNode_->GetWorldRight();
        DebrisData d;
        d.node_ = c;
        d.pos_ = muzzle;
        d.vel_ = right * (2.0f + (float)(RandMod(20)) / 10.0f) + Vector3(0, 2.6f, 0);
        d.spin_ = Vector3(12.0f, 8.0f, 16.0f);
        d.ttl_ = 1.6f;
        AddDebris(d);
    }

    void PlayShootSound() {
        if (!soundSource_) return;
        Sound* s = shootSounds_[currentWeapon_];
        if (!s) return;
        // Вариация высоты/громкости — выстрелы не звучат клонами
        float gainVar = Max(0.4f, Min(1.0f, 0.85f + (RandMod(100) - 50) / 300.0f)) * SfxGain(1.0f);
        soundSource_->SetGain(gainVar);
        soundSource_->Play(s);
    }
    
    void PlayReloadSound() {
        if (soundSource_ && reloadSound_) { soundSource_->SetGain(SfxGain(0.8f)); soundSource_->Play(reloadSound_); }
    }
    
    void PlayEmptyClickSound() {
        if (soundSource_ && emptyClickSound_) { soundSource_->SetGain(SfxGain(0.6f)); soundSource_->Play(emptyClickSound_); }
    }
    
    void PlayHitSound() {
        if (soundSource_ && hitSound_) { soundSource_->SetGain(SfxGain(0.7f)); soundSource_->Play(hitSound_); }
    }
    
    void PlayDestroySound() {
        if (soundSource_ && destroySound_) { soundSource_->SetGain(SfxGain(0.9f)); soundSource_->Play(destroySound_); }
    }

    void PlayUISound() {
        if (soundSource_ && uiSelectSound_) { soundSource_->SetGain(SfxGain(0.5f)); soundSource_->Play(uiSelectSound_); }
    }

    void PlayJumpSound() {
        if (soundSource_ && jumpSound_) { soundSource_->SetGain(SfxGain(0.45f)); soundSource_->Play(jumpSound_); }
    }

    void PlayLandSound(float impact) {
        if (soundSource_ && landSound_) { soundSource_->SetGain(Clamp(impact * 0.9f, 0.15f, 0.9f)); soundSource_->Play(landSound_); }
    }

    void PlayExplosionAt(const Vector3& pos) {
        if (!explosionSource3D_ || !explosionSound_) return;
        explosionSource3D_->GetNode()->SetWorldPosition(pos);
        explosionSource3D_->Play(explosionSound_);
    }
    
    // =========================================================================
    // ПОЛНОЦЕННЫЙ 4K ЗАГРУЗОЧНЫЙ ЭКРАН (многокадровый GPU-конвейер + арт 4K)
    // =========================================================================

    void CreateLoadingScreen(bool preserveTip = false) {
        RefreshUIScale();
        auto* cache = GetSubsystem<ResourceCache>();
        if (!font_) {
            font_ = cache->GetResource<Font>("Fonts/Anonymous Pro.ttf");
            if (!font_) font_ = cache->GetResource<Font>("Fonts/BlueHighway.ttf");
            if (!font_) font_ = cache->GetResource<Font>("Fonts/DejaVuSans.ttf");
            if (!font_) font_ = cache->GetResource<Font>("Fonts/Anonymous Pro.sdf");
        }
        auto* ui = GetSubsystem<UI>();
        auto* root = ui->GetRoot();
        int sw = GetSubsystem<Graphics>()->GetWidth();
        int sh = GetSubsystem<Graphics>()->GetHeight();

        loadSteps_.Clear();
        loadSteps_.Push("Инициализация 4K HDR пайплайна, ACES Filmic и шейдера CAS");
        loadSteps_.Push("Загрузка 4K PBR текстур, нормалей и шероховатости/металла");
        loadSteps_.Push("Синтез кубической карты неба 4K и IBL-отражений арены");
        loadSteps_.Push("Построение кибер-арены 256×256, джамп-падов и бочек «ОПАСНО»");
        loadSteps_.Push("Каскадные тени 4K, перья PBR и арсенал (12 стволов)");
        loadSteps_.Push("Перки [B], кластерные гранаты, волны 2.5 и 3D-аудио пул");
        loadSteps_.Push("ПЕРО СУДЬБЫ готово. В бой!");

        static const char* kTips[6] = {
            "СОВЕТ: Хедшот курицы — 2.0× КРИТИЧЕСКОГО урона (золотой маркер ★).",
            "СОВЕТ: ALT или X — реактивный рывок (Jet-Dash) сквозь стаю врагов!",
            "СОВЕТ: Красные бочки «ОПАСНО» — цепная детонация выносит целую волну.",
            "СОВЕТ: Фиолетовая сфера ОВЕРДРАЙВА удваивает урон всех стволов на 12 секунд.",
            "СОВЕТ: V — удар кибер-крылом вблизи, L — 3D лазер, G — граната-клёцка.",
            "СОВЕТ: F8 переключает атмосферу 4K — от золотого заката до кровавого затмения."
        };
        if (!preserveTip) loadingTipIdx_ = RandMod(6);

        loadingPanel_ = root->CreateChild<UIElement>("LoadingPanel");
        loadingPanel_->SetSize(sw, sh);
        loadingPanel_->SetPriority(1000);

        // 1) 4K фоновый кибер-арт (Textures/LoadingBg4K.png)
        loadingBgImg_ = loadingPanel_->CreateChild<BorderImage>("LoadingArt4K");
        loadingBgImg_->SetSize(sw, sh);
        if (Texture2D* bgTex = cache->GetResource<Texture2D>("Textures/LoadingBg4K.png")) {
            bgTex->SetFilterMode(FILTER_TRILINEAR);
            loadingBgImg_->SetTexture(bgTex);
            loadingBgImg_->SetFullImageRect();
            loadingBgImg_->SetColor(Color(0.92f, 0.95f, 1.0f, 1.0f));
        } else {
            loadingBgImg_->SetColor(Color(0.015f, 0.025f, 0.055f, 1.0f));
        }

        // 2) Кинематографические letterbox-полосы сверху и снизу + центральная стеклянная карточка
        BorderImage* topBar = loadingPanel_->CreateChild<BorderImage>();
        topBar->SetPosition(0, 0);
        topBar->SetSize(sw, S(78));
        topBar->SetColor(Color(0.008f, 0.015f, 0.032f, 0.88f));

        BorderImage* botBar = loadingPanel_->CreateChild<BorderImage>();
        botBar->SetPosition(0, sh - S(165));
        botBar->SetSize(sw, S(165));
        botBar->SetColor(Color(0.008f, 0.015f, 0.032f, 0.90f));

        BorderImage* card = loadingPanel_->CreateChild<BorderImage>();
        int cardW = S(860), cardH = S(390);
        card->SetPosition(sw / 2 - cardW / 2, sh / 2 - S(235));
        card->SetSize(cardW, cardH);
        card->SetColor(Color(0.012f, 0.024f, 0.048f, 0.76f));

        // Неоновая рамка карточки
        BorderImage* cTop = loadingPanel_->CreateChild<BorderImage>();
        cTop->SetPosition(sw / 2 - cardW / 2, sh / 2 - S(235));
        cTop->SetSize(cardW, Max(2, S(2.5f)));
        cTop->SetColor(Color(0.20f, 0.92f, 1.0f, 0.85f));

        BorderImage* cBot = loadingPanel_->CreateChild<BorderImage>();
        cBot->SetPosition(sw / 2 - cardW / 2, sh / 2 - S(235) + cardH - Max(2, S(2.0f)));
        cBot->SetSize(cardW, Max(2, S(2.0f)));
        cBot->SetColor(Color(1.0f, 0.78f, 0.22f, 0.75f));

        // Верхний статус движка
        Text* sysTag = loadingPanel_->CreateChild<Text>();
        sysTag->SetFont(font_, SF(15));
        sysTag->SetText("URHO3D 4K PBR   •   ACES FILMIC HDR   •   SSAO4K   •   CAS 4K   •   ПЕРО СУДЬБЫ 2.5");
        sysTag->SetTextAlignment(HA_CENTER);
        sysTag->SetPosition(sw / 2 - S(500), S(28));
        sysTag->SetWidth(S(1000));
        sysTag->SetColor(Color(0.45f, 0.90f, 1.0f, 0.92f));
        StyleFadingText(sysTag);

        // Кибер-эмблема (геометрический значок куриного гребня/прицела)
        BorderImage* embOuter = loadingPanel_->CreateChild<BorderImage>();
        embOuter->SetPosition(sw / 2 - S(52), sh / 2 - S(215));
        embOuter->SetSize(S(104), S(6));
        embOuter->SetColor(Color(1.0f, 0.78f, 0.22f, 0.95f)); // золотое перо

        loadingTitleText_ = loadingPanel_->CreateChild<Text>();
        loadingTitleText_->SetFont(font_, SF(60));
        loadingTitleText_->SetText("CHIKENGUN 2.5");
        loadingTitleText_->SetTextAlignment(HA_CENTER);
        loadingTitleText_->SetPosition(sw / 2 - S(410), sh / 2 - S(198));
        loadingTitleText_->SetWidth(S(820));
        loadingTitleText_->SetColor(Color(1.0f, 0.86f, 0.25f, 1.0f));
        StyleFadingText(loadingTitleText_, true);

        loadingSubText_ = loadingPanel_->CreateChild<Text>();
        loadingSubText_->SetFont(font_, SF(19));
        loadingSubText_->SetText("П Е Р О   С У Д Ь Б Ы     |     C Y B E R   A R E N A");
        loadingSubText_->SetTextAlignment(HA_CENTER);
        loadingSubText_->SetPosition(sw / 2 - S(410), sh / 2 - S(124));
        loadingSubText_->SetWidth(S(820));
        loadingSubText_->SetColor(Color(0.42f, 0.88f, 1.0f, 0.95f));
        StyleFadingText(loadingSubText_);

        // Чек-лист инициализации подсистем
        loadingSpecText_ = loadingPanel_->CreateChild<Text>();
        loadingSpecText_->SetFont(font_, SF(15));
        loadingSpecText_->SetPosition(sw / 2 - S(360), sh / 2 - S(82));
        loadingSpecText_->SetWidth(S(720));
        loadingSpecText_->SetColor(Color(0.82f, 0.93f, 0.98f, 0.95f));
        StyleFadingText(loadingSpecText_);

        // Полоса загрузки в нижней консоли (ширина 760 масштабируемых пикселей)
        int barW = S(760), barH = S(16);
        int barX = sw / 2 - barW / 2;
        int barY = sh - S(108);

        loadingBarTrack_ = loadingPanel_->CreateChild<BorderImage>();
        loadingBarTrack_->SetPosition(barX, barY);
        loadingBarTrack_->SetSize(barW, barH);
        loadingBarTrack_->SetColor(Color(0.08f, 0.13f, 0.20f, 0.95f));

        loadingBarFill_ = loadingPanel_->CreateChild<BorderImage>();
        loadingBarFill_->SetPosition(barX, barY);
        loadingBarFill_->SetSize(S(12), barH);
        loadingBarFill_->SetColor(Color(0.18f, 0.95f, 0.68f, 1.0f));

        loadingBarShimmer_ = loadingPanel_->CreateChild<BorderImage>();
        loadingBarShimmer_->SetPosition(barX, barY - S(3));
        loadingBarShimmer_->SetSize(S(24), barH + S(6));
        loadingBarShimmer_->SetColor(Color(0.65f, 1.0f, 0.95f, 0.90f));
        loadingBarShimmer_->SetBlendMode(BLEND_ADDALPHA); // respects the loading-panel dissolve

        loadingStageText_ = loadingPanel_->CreateChild<Text>();
        loadingStageText_->SetFont(font_, SF(16));
        loadingStageText_->SetPosition(barX, barY - S(28));
        loadingStageText_->SetColor(Color(0.88f, 0.95f, 1.0f, 0.96f));
        StyleFadingText(loadingStageText_);

        loadingPctText_ = loadingPanel_->CreateChild<Text>();
        loadingPctText_->SetFont(font_, SF(18));
        loadingPctText_->SetTextAlignment(HA_RIGHT);
        loadingPctText_->SetPosition(barX + barW - S(120), barY - S(30));
        loadingPctText_->SetWidth(S(120));
        loadingPctText_->SetColor(Color(1.0f, 0.88f, 0.28f, 1.0f));
        StyleFadingText(loadingPctText_);

        loadingTipText_ = loadingPanel_->CreateChild<Text>();
        loadingTipText_->SetFont(font_, SF(15));
        loadingTipText_->SetText(kTips[loadingTipIdx_]);
        loadingTipText_->SetTextAlignment(HA_CENTER);
        loadingTipText_->SetPosition(sw / 2 - S(480), sh - S(62));
        loadingTipText_->SetWidth(S(960));
        loadingTipText_->SetColor(Color(0.75f, 0.86f, 0.96f, 0.92f));
        StyleFadingText(loadingTipText_);

        UpdateLoadingVisuals(0.04f, 0);
    }

    void RebuildLoadingScreenIfResized() {
        auto* gfx = GetSubsystem<Graphics>();
        if (!gfx || !loadingPanel_ || gfx->GetWidth() <= 0 || gfx->GetHeight() <= 0) return;
        if (loadingPanel_->GetWidth() == gfx->GetWidth() && loadingPanel_->GetHeight() == gfx->GetHeight()) return;
        // The loading panel is already underneath the intro. Rebuild it as well,
        // so a resize during the long intro does not reveal a cropped screen.
        const float progress = loadProgress_;
        const float opacity = loadingPanel_->GetOpacity();
        loadingPanel_->Remove();
        loadingPanel_ = nullptr;
        CreateLoadingScreen(true); // keep the same tip while the window is resized
        if (loadingPanel_) loadingPanel_->SetOpacity(opacity);
        UpdateLoadingVisuals(progress, Clamp(loadStepIndex_, 0, 6));
    }

    void UpdateLoadingVisuals(float progress, int activeStage) {
        if (!loadingPanel_) return;
        loadProgress_ = Clamp(progress, 0.0f, 1.0f);
        int sw = GetSubsystem<Graphics>()->GetWidth();
        int sh = GetSubsystem<Graphics>()->GetHeight();
        int barW = S(760), barH = S(16);
        int barX = sw / 2 - barW / 2;
        int barY = sh - S(108);
        int fillW = Max(S(8), (int)(barW * loadProgress_));

        if (loadingBarFill_) {
            loadingBarFill_->SetSize(fillW, barH);
            float pulse = 0.85f + 0.15f * sinf(timeAcc_ * 8.0f);
            loadingBarFill_->SetColor(Color(0.15f * pulse, 0.95f * pulse, 0.72f + 0.25f * loadProgress_, 1.0f));
        }
        if (loadingBarShimmer_) {
            loadingBarShimmer_->SetPosition(barX + Max(0, fillW - S(16)), barY - S(3));
        }
        if (loadingPctText_) {
            loadingPctText_->SetText(String((int)(loadProgress_ * 100.0f + 0.5f)) + "%");
        }
        if (loadingStageText_ && !loadSteps_.Empty()) {
            int idx = Clamp(activeStage, 0, (int)loadSteps_.Size() - 1);
            loadingStageText_->SetText("ЭТАП " + String(idx + 1) + "/" + String((int)loadSteps_.Size()) +
                                       ":  " + loadSteps_[idx]);
        }
        if (loadingSpecText_) {
            static const char* shortNames[6] = {
                "Шейдеры 4K HDR / SSAO4K / ACES / CAS",
                "Пакет 4K PBR (Diffuse + Normal + RoughMetal)",
                "Sky4K кубемапа и IBL-отражения арены",
                "Арена 256×256, джамп-пады, бочки «ОПАСНО»",
                "Тени 4K, перья PBR, арсенал (12 стволов)",
                "Волны 2.5 «ПЕРО СУДЬБЫ», перки и радар 110 м"
            };
            String list;
            for (int i = 0; i < 6; ++i) {
                if (i < activeStage)      list += "  [✓]  ";
                else if (i == activeStage) list += "  [›]  ";
                else                      list += "  [·]  ";
                list += String(shortNames[i]) + "\n";
            }
            loadingSpecText_->SetText(list);
        }
    }

    // Выполняет ровно ОДИН тяжёлый шаг инициализации за отрендеренный кадр,
    // чтобы игрок видел настоящую плавную загрузку без зависания окна!
    void UpdateBootLoading(float dt) {
        bootStageTimer_ += dt;
        if (loadingTitleText_) {
            float p = 0.90f + 0.10f * sinf(timeAcc_ * 1.1f);
            loadingTitleText_->SetColor(Color(1.0f, 0.86f * p, 0.25f * p, 1.0f));
        }

        const float kMinStepHold = 0.11f;
        const float kLoadingFadeDuration = 1.05f;
        if (loadStepIndex_ < 7) {
            if (bootStageTimer_ < kMinStepHold && loadStepIndex_ > 0) return;
            bootStageTimer_ = 0.0f;

            switch (loadStepIndex_) {
            case 0:
                LoadCoreModelsAndFont();
                UpdateLoadingVisuals(0.16f, 1);
                break;
            case 1:
                CreateMaterials();
                CreateParticleEffects();
                UpdateLoadingVisuals(0.36f, 2);
                break;
            case 2:
                EnsureSkyCubemap();
                LoadAudioAssets();
                UpdateLoadingVisuals(0.54f, 3);
                break;
            case 3:
                CreateScene();
                UpdateLoadingVisuals(0.74f, 4);
                break;
            case 4:
                CreatePlayer();
                StartMusicPlayback();
                ApplyGraphicsSettings();
                UpdateLoadingVisuals(0.90f, 5);
                break;
            case 5:
                CreateUI();
                CreateMainMenu();
                SetupInput();
                ShowMainMenu(true);
                if (loadingPanel_) loadingPanel_->BringToFront();
                UpdateLoadingVisuals(1.0f, 6);
                loadingFadeAlpha_ = kLoadingFadeDuration;
                break;
            case 6:
                break;
            }
            ++loadStepIndex_;
            return;
        }

        if (loadingFadeAlpha_ > 0.0f) {
            loadingFadeAlpha_ -= dt;
            const float a = SplashIntro::Smooth(loadingFadeAlpha_ / kLoadingFadeDuration);
            if (kochThemeSrc_) kochThemeSrc_->SetGain(musicVolume_ * a);
            if (loadingPanel_) loadingPanel_->SetOpacity(a);
            if (loadingFadeAlpha_ <= 0.0f) {
                HideLoadingScreen();
            }
        } else {
            HideLoadingScreen();
        }
    }

    void HideLoadingScreen() {
        // Останавливаем интро-тему «koch.studios» и включаем основную петлю арены
        if (kochThemeSrc_) { kochThemeSrc_->Stop(); kochThemeSrc_ = nullptr; }
        splashSfxSrc_ = nullptr;
        kochMusicNode_ = nullptr;
        splashScene_ = nullptr;
        StartMusicPlayback();
        if (loadingPanel_) {
            loadingPanel_->Remove();
            loadingPanel_ = nullptr;
        }
        loadingBgImg_ = nullptr;
        loadingTitleText_ = nullptr;
        loadingSubText_ = nullptr;
        loadingStageText_ = nullptr;
        loadingPctText_ = nullptr;
        loadingSpecText_ = nullptr;
        loadingTipText_ = nullptr;
        loadingBarTrack_ = nullptr;
        loadingBarFill_ = nullptr;
        loadingBarShimmer_ = nullptr;
        loadingScreenActive_ = false;
        SyncMouseLock();
        SyncActiveViewport();
    }

    // =========================================================================
    // SPLASH INTRO — медленная световая волна и посимвольное появление.
    // Тайминг вынесен в SplashIntro.h; финал мягко растворяется в загрузке.
    // Скип: клик / Space / Enter / Esc.
    // =========================================================================
    void SplashEnterStage(int stage) {
        auto* cache = GetSubsystem<ResourceCache>();
        if (!cache || !splashSfxSrc_) return;
        const char* snd = stage == 0 ? "Sounds/UI_Select.wav"
                        : stage == 1 ? "Sounds/Powerup.wav"
                                     : "Sounds/Chicken_Boss.wav";
        Sound* s = cache->GetResource<Sound>(snd);
        if (!s && stage == 2) s = cache->GetResource<Sound>("Sounds/RoosterBoss.wav");
        if (s) {
            splashSfxSrc_->Stop();
            splashSfxSrc_->SetGain(SfxGain(stage == 2 ? 0.9f : 0.7f));
            splashSfxSrc_->Play(s);
        }
    }

    BorderImage* CreateSplashLight(UIElement* parent, Texture2D* texture) {
        BorderImage* image = parent->CreateChild<BorderImage>();
        // BLEND_ADD ignores alpha in Urho3D: transparent pixels of the glow
        // texture would become a solid rectangle and fades would not work.
        image->SetBlendMode(BLEND_ADDALPHA);
        image->SetColor(Color(1.0f, 1.0f, 1.0f, 0.0f));
        if (texture) {
            image->SetTexture(texture);
            image->SetFullImageRect();
        } else {
            image->SetVisible(false); // no untextured white rectangle on missing assets
        }
        return image;
    }

    void ClearSplashGlyphs() {
        if (splashGlyphLayer_) splashGlyphLayer_->RemoveAllChildren();
        if (splashGlyphGlowLayer_) splashGlyphGlowLayer_->RemoveAllChildren();
        splashGlyphs_.Clear();
        splashGlyphHalos_.Clear();
        splashGlyphBase_.Clear();
        splashGlyphWidths_.Clear();
        splashGlyphIndex_.Clear();
    }

    void BuildSplashGlyphs(int stage, int sw, int sh) {
        ClearSplashGlyphs();
        if (!splashMeasure_ || !splashGlyphLayer_ || !splashGlyphGlowLayer_) return;
        Font* stageFont = stage == 2 && splashTitleFont_ ? splashTitleFont_ : font_;
        if (!stageFont) return;

        const int n = (int)splashFullText_.Length();
        if (n <= 0) return;
        const int baseSizes[3] = { 44, 72, 142 };
        int fs = SF(baseSizes[stage]);
        float tracking = (stage == 2 ? 2.0f : 0.0f) * uiScale_;
        splashMeasure_->SetTextAlignment(HA_LEFT);
        splashMeasure_->SetFont(stageFont, fs);
        splashMeasure_->SetText(splashFullText_);
        auto measureWidth = [&]() {
            const Vector2 pos = splashMeasure_->GetCharPosition(n - 1);
            const Vector2 size = splashMeasure_->GetCharSize(n - 1);
            return Max(1.0f, pos.x_ + size.x_ + tracking * (n - 1));
        };
        float totalW = measureWidth();
        // Leave room for the initial outward drift, including on small windows.
        const float maxWidth = Max(1.0f, sw * 0.82f);
        if (totalW > maxWidth) {
            const float fit = maxWidth / totalW;
            fs = Max(9, (int)(fs * fit));
            tracking *= fit;
            splashMeasure_->SetFont(stageFont, fs);
            totalW = measureWidth();
        }

        splashFontSize_ = fs;
        splashTextWidth_ = totalW;
        splashTextLeft_ = (sw - totalW) * 0.5f;
        splashTextHeight_ = Max(1, splashMeasure_->GetHeight());
        splashTextY_ = sh / 2 - splashTextHeight_ / 2 - S(5);
        splashLineY_ = splashTextY_ + splashTextHeight_ + S(stage == 2 ? 20 : 16);

        for (int i = 0; i < n; ++i) {
            if (splashFullText_[i] == ' ') continue;
            const Vector2 pos = splashMeasure_->GetCharPosition(i);
            const Vector2 charSize = splashMeasure_->GetCharSize(i);
            const float x = splashTextLeft_ + pos.x_ + tracking * i;
            const float width = Max(1.0f, charSize.x_);

            BorderImage* halo = CreateSplashLight(splashGlyphGlowLayer_, splashGlowTexture_);
            halo->SetSize(1, 1);
            splashGlyphHalos_.Push(SharedPtr<BorderImage>(halo));

            Text* glyph = splashGlyphLayer_->CreateChild<Text>();
            glyph->SetUseDerivedOpacity(true); // includes the final/skip overlay dissolve
            glyph->SetFont(stageFont, fs);
            glyph->SetTextAlignment(HA_LEFT);
            glyph->SetText(splashFullText_.Substring(i, 1));
            glyph->SetPosition((int)x, splashTextY_);
            glyph->SetOpacity(0.0f); // also fades the text effect, not just the glyph
            glyph->SetTextEffect(TE_STROKE);
            glyph->SetEffectStrokeThickness(Max(1, S(stage == 2 ? 2.0f : 1.0f)));
            glyph->SetEffectColor(stage == 0 ? Color(0.10f, 0.52f, 0.86f, 0.22f)
                                  : Color(1.0f, 0.48f, 0.12f, stage == 2 ? 0.32f : 0.22f));
            splashGlyphs_.Push(SharedPtr<Text>(glyph));
            splashGlyphBase_.Push(Vector2(x, (float)splashTextY_));
            splashGlyphWidths_.Push(width);
            splashGlyphIndex_.Push(i);
        }
    }

    void ConfigureSplashStage(int stage) {
        auto* gfx = GetSubsystem<Graphics>();
        if (!gfx) return;
        splashFullText_ = SplashIntro::kStages[stage].text;
        BuildSplashGlyphs(stage, gfx->GetWidth(), gfx->GetHeight());
    }

    void LayoutSplashIntro() {
        auto* gfx = GetSubsystem<Graphics>();
        if (!gfx || !splashPanel_) return;
        const int sw = gfx->GetWidth(), sh = gfx->GetHeight();
        RefreshUIScale();
        splashPanel_->SetSize(sw, sh);
        if (splashBackground_) splashBackground_->SetSize(sw, sh);
        if (splashGlyphGlowLayer_) splashGlyphGlowLayer_->SetSize(sw, sh);
        if (splashGlyphLayer_) splashGlyphLayer_->SetSize(sw, sh);
        if (splashHint_) {
            splashHint_->SetFont(font_, SF(14));
            splashHint_->SetWidth(sw);
            splashHint_->SetPosition(0, sh - S(66));
        }
        ConfigureSplashStage(splashTimeline_.CurrentStage());
    }

    void CreateSplashIntro() {
        auto* ui = GetSubsystem<UI>();
        auto* gfx = GetSubsystem<Graphics>();
        auto* cache = GetSubsystem<ResourceCache>();
        if (!ui || !gfx || !cache) return;
        if (!font_) {
            font_ = cache->GetResource<Font>("Fonts/Anonymous Pro.ttf");
            if (!font_) font_ = cache->GetResource<Font>("Fonts/BlueHighway.ttf");
            if (!font_) font_ = cache->GetResource<Font>("Fonts/DejaVuSans.ttf");
            if (!font_) font_ = cache->GetResource<Font>("Fonts/Anonymous Pro.sdf");
        }
        if (!font_) {
            URHO3D_LOGWARNING("Шрифт интро не найден: переход к загрузке без заставки.");
            return;
        }
        splashTitleFont_ = cache->GetResource<Font>("Fonts/BlueHighway.ttf");
        splashGlowTexture_ = cache->GetResource<Texture2D>("Textures/SplashGlow.png");
        Texture2D* sheenTexture = cache->GetResource<Texture2D>("Textures/SplashSheen.png");
        if (splashGlowTexture_) splashGlowTexture_->SetFilterMode(FILTER_TRILINEAR);
        if (sheenTexture) sheenTexture->SetFilterMode(FILTER_TRILINEAR);

        splashPanel_ = ui->GetRoot()->CreateChild<UIElement>("KochSplashIntro");
        splashPanel_->SetPriority(1200); // above the loading screen
        splashPanel_->SetTraversalMode(TM_DEPTH_FIRST); // keep light/text layers in the intended order
        splashBackground_ = splashPanel_->CreateChild<BorderImage>();
        splashBackground_->SetColor(Color(0.002f, 0.004f, 0.008f, 1.0f));

        // Layers are intentionally ordered: atmosphere, motes, glyph halos,
        // line, lettering, then a delicate moving glint in front of the text.
        splashGlow_ = CreateSplashLight(splashPanel_, splashGlowTexture_);
        splashCoreGlow_ = CreateSplashLight(splashPanel_, splashGlowTexture_);
        splashMotes_.Clear();
        for (int i = 0; i < 32; ++i)
            splashMotes_.Push(SharedPtr<BorderImage>(CreateSplashLight(splashPanel_, splashGlowTexture_)));
        splashGlyphGlowLayer_ = splashPanel_->CreateChild<UIElement>();
        splashLineGlow_ = CreateSplashLight(splashPanel_, sheenTexture);
        splashLine_ = splashPanel_->CreateChild<BorderImage>();
        splashLine_->SetColor(Color(1.0f, 0.8f, 0.3f, 0.0f));
        splashGlyphLayer_ = splashPanel_->CreateChild<UIElement>();
        splashSheen_ = CreateSplashLight(splashPanel_, sheenTexture);

        splashMeasure_ = splashPanel_->CreateChild<Text>();
        splashMeasure_->SetVisible(false);
        splashMeasure_->SetPosition(0, -S(500));
        splashHint_ = splashPanel_->CreateChild<Text>();
        splashHint_->SetText("CLICK / SPACE / ENTER / ESC  —  SKIP");
        splashHint_->SetTextAlignment(HA_CENTER);
        splashHint_->SetColor(Color(0.64f, 0.71f, 0.75f, 1.0f));
        splashHint_->SetOpacity(0.0f);
        StyleFadingText(splashHint_);

        splashScene_ = SharedPtr<Scene>(new Scene(context_));
        kochMusicNode_ = SharedPtr<Node>(splashScene_->CreateChild("KochTheme"));
        if (kochMusicNode_) {
            kochThemeSrc_ = kochMusicNode_->CreateComponent<SoundSource>();
            splashSfxSrc_ = kochMusicNode_->CreateComponent<SoundSource>();
            if (kochThemeSrc_) {
                if (Sound* theme = cache->GetResource<Sound>("Music/KochSplashTheme.wav")) {
                    theme->SetLooped(false);
                    kochThemeSrc_->SetGain(musicVolume_);
                    kochThemeSrc_->Play(theme);
                } else {
                    kochThemeSrc_ = nullptr;
                }
            }
        }

        splashTimeline_ = SplashIntro::Timeline();
        splashActive_ = true;
        LayoutSplashIntro();
        UpdateSplashVisuals();
        SplashEnterStage(0);
    }

    void EndSplashIntro() {
        if (splashSfxSrc_) splashSfxSrc_->Stop();
        if (splashPanel_) { splashPanel_->Remove(); splashPanel_ = nullptr; }
        splashBackground_ = nullptr;
        splashGlow_ = nullptr;
        splashCoreGlow_ = nullptr;
        splashSheen_ = nullptr;
        splashLineGlow_ = nullptr;
        splashLine_ = nullptr;
        splashMeasure_ = nullptr;
        splashHint_ = nullptr;
        splashGlyphGlowLayer_ = nullptr;
        splashGlyphLayer_ = nullptr;
        splashGlyphs_.Clear();
        splashGlyphHalos_.Clear();
        splashGlyphBase_.Clear();
        splashGlyphWidths_.Clear();
        splashGlyphIndex_.Clear();
        splashMotes_.Clear();
        splashGlowTexture_ = nullptr;
        splashTitleFont_ = nullptr;
        splashFullText_ = String();
        splashActive_ = false;
    }

    void UpdateSplashVisuals() {
        auto* gfx = GetSubsystem<Graphics>();
        if (!gfx || !splashPanel_) return;
        const int sw = gfx->GetWidth(), sh = gfx->GetHeight();
        const int stage = splashTimeline_.CurrentStage();
        const float t = splashTimeline_.StageTime();
        const float visibility = SplashIntro::StageVisibility(stage, t);
        const float atmosphere = SplashIntro::Smooth(t / 1.25f) * visibility;
        const float breathe = sinf(t * 0.85f) * uiScale_ * 1.5f * SplashIntro::Smooth((t - 1.4f) / 1.5f);
        const float pulse = 0.86f + 0.14f * sinf(t * 0.9f + stage * 0.7f);
        const Color light = stage == 0 ? Color(0.15f, 0.66f, 1.0f, 1.0f)
                          : stage == 1 ? Color(1.0f, 0.43f, 0.16f, 1.0f)
                                       : Color(1.0f, 0.54f, 0.12f, 1.0f);

        if (splashGlow_) {
            const int w = S(stage == 2 ? 1600 : 1300);
            const int h = S(stage == 2 ? 650 : 560);
            splashGlow_->SetSize(w, h);
            splashGlow_->SetPosition(sw / 2 - w / 2, sh / 2 - h / 2 + (int)breathe);
            Color c = light; c.a_ = atmosphere * pulse * (stage == 2 ? 0.25f : 0.18f);
            splashGlow_->SetColor(c);
        }
        if (splashCoreGlow_) {
            const int w = (int)splashTextWidth_ + S(stage == 2 ? 360 : 260);
            const int h = Max(S(180), splashTextHeight_ * 3);
            splashCoreGlow_->SetSize(w, h);
            splashCoreGlow_->SetPosition(sw / 2 - w / 2, splashTextY_ + splashTextHeight_ / 2 - h / 2 + (int)breathe);
            const float swell = SplashIntro::Smooth((t - 0.2f) / 0.9f) *
                                (1.0f - SplashIntro::Smooth((t - 1.7f) / 1.5f));
            Color c = light;
            c.a_ = atmosphere * (stage == 2 ? 0.18f + 0.08f * swell : 0.13f + 0.05f * swell) * pulse;
            splashCoreGlow_->SetColor(c);
        }

        for (unsigned i = 0; i < (unsigned)splashMotes_.Size(); ++i) {
            BorderImage* mote = splashMotes_[i].Get();
            if (!mote) continue;
            const float fx = (float)((i * 73u + 19u) % 101u) / 100.0f;
            const float fy = (float)((i * 47u + 31u) % 97u) / 96.0f;
            const int size = S(5.0f + (float)(i % 5u) * 2.0f);
            const float x = sw * (0.08f + 0.84f * fx) + sinf(t * 0.42f + i * 1.7f) * uiScale_ * 14.0f;
            const float y = sh * (0.18f + 0.64f * fy) - t * uiScale_ * (3.5f + (i % 4u) * 1.3f);
            mote->SetSize(size, size);
            mote->SetPosition((int)x - size / 2, (int)y - size / 2);
            const float shimmer = 0.68f + 0.32f * (0.5f + 0.5f * sinf(t * 1.0f + i * 2.1f));
            Color c = light; c.a_ = atmosphere * shimmer * (i % 7u == 0u ? 0.55f : 0.28f);
            mote->SetColor(c);
        }

        const float sweep = SplashIntro::SweepProgress(stage, t);
        const float sweepEnvelope = sweep > 0.0f && sweep < 1.0f ? sinf(3.14159265f * sweep) : 0.0f;
        const int sheenW = Max(S(80), Min(S(stage == 2 ? 260 : 190), (int)(splashTextWidth_ * 0.45f)));
        const int sheenH = Max(S(48), (int)(splashTextHeight_ * 0.80f));
        const float sheenX = Lerp(splashTextLeft_ - sheenW, splashTextLeft_ + splashTextWidth_, SplashIntro::Smooth(sweep));
        const float sheenCenter = sheenX + sheenW * 0.5f;
        if (splashSheen_) {
            splashSheen_->SetSize(sheenW, sheenH);
            splashSheen_->SetPosition((int)sheenX, splashTextY_ + splashTextHeight_ / 2 - sheenH / 2 + (int)breathe);
            splashSheen_->SetColor(Color(1.0f, 0.83f, 0.52f, sweepEnvelope * visibility * (stage == 2 ? 0.38f : 0.25f)));
        }

        for (unsigned i = 0; i < (unsigned)splashGlyphs_.Size(); ++i) {
            Text* glyph = splashGlyphs_[i].Get();
            BorderImage* halo = splashGlyphHalos_[i].Get();
            if (!glyph) continue;
            const int index = splashGlyphIndex_[i];
            const float progress = SplashIntro::GlyphProgress(stage, index, t);
            const float move = SplashIntro::EaseOut(progress);
            const float alpha = SplashIntro::Smooth(progress) * visibility;
            const float spread = stage == 2 ? 0.08f : (stage == 1 ? 0.035f : 0.0f);
            const float center = splashGlyphBase_[i].x_ + splashGlyphWidths_[i] * 0.5f;
            const float x = splashGlyphBase_[i].x_ + (center - sw * 0.5f) * spread * (1.0f - move);
            const float rise = (stage == 2 ? 34.0f : 28.0f) * uiScale_;
            const float y = splashGlyphBase_[i].y_ + rise * (1.0f - move) + breathe;
            glyph->SetPosition((int)roundf(x), (int)roundf(y));
            glyph->SetOpacity(alpha);

            const bool fallWord = stage == 1 && index >= 11;
            Color top = stage == 0 ? Color(0.91f, 0.98f, 1.0f)
                      : stage == 1 && !fallWord ? Color(0.82f, 0.88f, 0.92f)
                                                : Color(1.0f, 0.95f, 0.76f);
            Color bottom = stage == 0 ? Color(0.48f, 0.78f, 0.94f)
                         : stage == 1 && !fallWord ? Color(0.56f, 0.65f, 0.72f)
                                                   : Color(0.92f, 0.57f, 0.19f);
            const float distance = fabsf((x + splashGlyphWidths_[i] * 0.5f) - sheenCenter);
            const float hit = sweepEnvelope * (1.0f - SplashIntro::Smooth(distance / Max(1.0f, sheenW * 0.65f)));
            const float flash = Clamp((1.0f - SplashIntro::Smooth(progress)) * 0.28f + hit * 0.55f, 0.0f, 0.72f);
            top = top.Lerp(Color::WHITE, flash);
            bottom = bottom.Lerp(Color(1.0f, 0.88f, 0.65f), flash);
            glyph->SetColor(C_TOPLEFT, top);
            glyph->SetColor(C_TOPRIGHT, top);
            glyph->SetColor(C_BOTTOMLEFT, bottom);
            glyph->SetColor(C_BOTTOMRIGHT, bottom);

            if (halo) {
                const int size = Max(1, (int)(splashFontSize_ * (stage == 2 ? 1.55f : 1.65f)));
                halo->SetSize(size, size);
                halo->SetPosition((int)(x + splashGlyphWidths_[i] * 0.5f) - size / 2,
                                  (int)(y + splashTextHeight_ * 0.5f) - size / 2);
                Color c = light;
                c.a_ = alpha * (stage == 2 ? 0.18f : (fallWord ? 0.16f : 0.09f)) * (0.85f + 0.15f * pulse + hit * 0.5f);
                halo->SetColor(c);
            }
        }

        const float lineIn = SplashIntro::EaseOut((t - 0.35f) / 1.9f);
        const int lineW = Max(0, (int)(splashTextWidth_ * (stage == 2 ? 0.92f : 0.84f) * lineIn));
        const float lineAlpha = SplashIntro::Smooth((t - 0.25f) / 1.0f) * visibility;
        if (splashLineGlow_) {
            const int w = lineW + S(100), h = S(36);
            splashLineGlow_->SetSize(w, h);
            splashLineGlow_->SetPosition(sw / 2 - w / 2, splashLineY_ - h / 2);
            Color c = light; c.a_ = lineAlpha * 0.35f;
            splashLineGlow_->SetColor(c);
        }
        if (splashLine_) {
            splashLine_->SetPosition(sw / 2 - lineW / 2, splashLineY_);
            splashLine_->SetSize(lineW, Max(1, S(1.5f)));
            Color c = light; c.a_ = lineAlpha * (stage == 2 ? 0.78f : 0.58f);
            splashLine_->SetColor(c);
        }
        if (splashHint_) splashHint_->SetOpacity(0.32f * SplashIntro::Smooth(splashTimeline_.Elapsed() / 1.8f));
        splashPanel_->SetOpacity(splashTimeline_.OverlayOpacity());
    }

    void UpdateSplashIntro(float dt) {
        auto* input = GetSubsystem<Input>();
        const bool skip = input && (input->GetMouseButtonPress(MOUSEB_LEFT) || input->GetMouseButtonPress(MOUSEB_RIGHT) ||
                                    input->GetKeyPress(KEY_SPACE) || input->GetKeyPress(KEY_RETURN) ||
                                    input->GetKeyPress(KEY_ESCAPE));
        const SplashIntro::Timeline::Result result = splashTimeline_.Advance(dt, skip);
        if (result.finished) { EndSplashIntro(); return; }
        auto* gfx = GetSubsystem<Graphics>();
        const bool resized = gfx && splashPanel_ &&
                             (splashPanel_->GetWidth() != gfx->GetWidth() || splashPanel_->GetHeight() != gfx->GetHeight());
        if (resized) LayoutSplashIntro();
        else if (result.stageChanged) ConfigureSplashStage(splashTimeline_.CurrentStage());
        if (result.stageChanged) SplashEnterStage(splashTimeline_.CurrentStage());
        UpdateSplashVisuals();
    }

    // Короткий тактический экран высадки при старте миссии («ТИР» / «АРЕНА»)
    void TriggerMissionDeploy(GameMode mode) {
        auto* root = GetSubsystem<UI>()->GetRoot();
        int sw = GetSubsystem<Graphics>()->GetWidth();
        int sh = GetSubsystem<Graphics>()->GetHeight();
        if (deployPanel_) { deployPanel_->Remove(); deployPanel_ = nullptr; }

        deployPanel_ = root->CreateChild<UIElement>("DeployOverlay");
        deployPanel_->SetSize(sw, sh);
        deployPanel_->SetPriority(900);

        BorderImage* dbg = deployPanel_->CreateChild<BorderImage>();
        dbg->SetSize(sw, sh);
        dbg->SetColor(Color(0.008f, 0.018f, 0.038f, 0.92f));

        deployTitleText_ = deployPanel_->CreateChild<Text>();
        deployTitleText_->SetFont(font_, SF(46));
        deployTitleText_->SetText(mode == MODE_ARENA ? "ВЫСАДКА НА КИБЕР-АРЕНУ" : "ПОЛИГОН ВЫСОКОЙ ТОЧНОСТИ 4K");
        deployTitleText_->SetTextAlignment(HA_CENTER);
        deployTitleText_->SetPosition(sw / 2 - S(460), sh / 2 - S(70));
        deployTitleText_->SetWidth(S(920));
        deployTitleText_->SetColor(Color(1.0f, 0.86f, 0.25f, 1.0f));
        StyleCrispText(deployTitleText_, true);

        deployTipText_ = deployPanel_->CreateChild<Text>();
        deployTipText_->SetFont(font_, SF(18));
        deployTipText_->SetText(mode == MODE_ARENA
            ? "ЗАДАЧА: ОТРАЗИТЬ ВОЛНЫ КИБЕР-КУР И БОССА-ИНДЮКА  •  ИСПОЛЬЗУЙ РЫВОК [ALT] И БОЧКИ"
            : "ЗАДАЧА: ПОРАЗИТЬ СТАТИЧНЫЕ И ПОДВИЖНЫЕ МИШЕНИ  •  ЦЕНТР МИШЕНИ ДАЁТ КРИТ 1.5X");
        deployTipText_->SetTextAlignment(HA_CENTER);
        deployTipText_->SetPosition(sw / 2 - S(500), sh / 2 - S(6));
        deployTipText_->SetWidth(S(1000));
        deployTipText_->SetColor(Color(0.48f, 0.90f, 1.0f, 0.95f));
        StyleCrispText(deployTipText_);

        BorderImage* tr = deployPanel_->CreateChild<BorderImage>();
        tr->SetPosition(sw / 2 - S(260), sh / 2 + S(44));
        tr->SetSize(S(520), S(8));
        tr->SetColor(Color(0.08f, 0.14f, 0.22f, 1.0f));

        deployBarFill_ = deployPanel_->CreateChild<BorderImage>();
        deployBarFill_->SetPosition(sw / 2 - S(260), sh / 2 + S(44));
        deployBarFill_->SetSize(S(20), S(8));
        deployBarFill_->SetColor(Color(0.20f, 0.95f, 0.72f, 1.0f));

        deployDuration_ = 0.70f;
        deployTimer_ = deployDuration_;
    }

    void UpdateDeployOverlay(float dt) {
        if (deployTimer_ <= 0.0f || !deployPanel_) return;
        deployTimer_ -= dt;
        float elapsed = 1.0f - Clamp(deployTimer_ / Max(0.01f, deployDuration_), 0.0f, 1.0f);
        if (deployBarFill_) {
            deployBarFill_->SetSize((int)(S(520.0f) * Min(1.0f, elapsed * 1.45f)), S(8));
        }
        float alpha = deployTimer_ < 0.28f ? Clamp(deployTimer_ / 0.28f, 0.0f, 1.0f) : 1.0f;
        deployPanel_->SetOpacity(alpha);
        if (deployTimer_ <= 0.0f) {
            deployPanel_->Remove();
            deployPanel_ = nullptr;
            deployTitleText_ = nullptr;
            deployTipText_ = nullptr;
            deployBarFill_ = nullptr;
        }
    }

    // =========================================================================
    // Утилиты взрывов и урона
    // =========================================================================
    
    void ApplyExplosionDamage(const Vector3& center, float damage) {
        const float radius = 5.5f;
        for (auto& target : targets_) {
            if (!target.isActive_ || !target.node_) continue;
            float dist = (target.node_->GetPosition() - center).Length();
            if (dist <= radius) {
                float falloff = 1.0f - dist / radius;
                target.health_ -= damage * falloff;
                StaticModel* model = target.node_->GetComponent<StaticModel>();
                if (model) model->SetMaterial(targetHitMaterial_);
                if (target.health_ <= 0) DestroyTarget(target);
            }
        }
        for (auto& e : enemies_) {
            if (!e.alive_ || !e.node_) continue;
            float dist = (e.node_->GetPosition() - center).Length();
            if (dist <= radius) {
                float d = damage * (1.0f - dist / radius);
                SpawnFloatingDamage(e.node_->GetPosition() + Vector3(0, 1.2f, 0), (int)d, false);
                DamageEnemy(e, d, false, e.node_->GetPosition() - center);
            }
        }
        // Гранатомёт подрывает и взрывные бочки в радиусе!
        for (unsigned bi = 0; bi < (unsigned)barrels_.Size(); ++bi) {
            if (barrels_[bi].exploded_) continue;
            float dist = (barrels_[bi].home_ - center).Length();
            if (dist <= radius) DetonateBarrel(barrels_[bi]);
        }
        if (cameraNode_) {
            Vector3 camPos = cameraNode_->GetPosition();
            float pdist = (camPos - center).Length();
            if (pdist < radius && !gameOver_) {
                float falloff = 1.0f - pdist / radius;
                DamagePlayer(damage * falloff * 0.4f, center);
            }
        }
    }

    // =========================================================================
    // УРОН ПО ИГРОКУ (с поглощением 65% урона ТИТАНОВОЙ БРОНЁЙ) + GAME OVER
    // =========================================================================

    // Перегрузка с позицией источника — тогда загорается нужный сектор.
    void DamagePlayer(float amount, const Vector3& sourcePos) {
        FlashDamageDirection(sourcePos);
        DamagePlayer(amount);
    }

    void DamagePlayer(float amount) {
        if (gameOver_ || amount <= 0.0f) return;
        // Во время реактивного рывка — снижаем входящий урон вдвое
        if (dashTimer_ > 0.0f) amount *= 0.5f;

        if (player_.armor_ > 0.0f) {
            float absorbed = Min(player_.armor_, amount * 0.65f);
            player_.armor_ = Max(0.0f, player_.armor_ - absorbed);
            amount -= absorbed;
        }
        player_.health_ -= amount;
        damageFlashTimer_ = 0.3f;
        AddCameraShake(Clamp(amount / 60.0f, 0.05f, 0.25f));
        UpdateHealthDisplay();
        if (player_.health_ <= 0.0f) {
            player_.health_ = 0.0f;
            TriggerGameOver();
        }
    }

    void TriggerGameOver() {
        gameOver_ = true;
        photoMode_ = false;
        player_.health_ = 0.0f;
        UpdateHealthDisplay();
        if (cameraNode_) {
            CreateExplosionEffect(cameraNode_->GetPosition());
            PlayExplosionAt(cameraNode_->GetPosition());
        }
        AddCameraShake(0.5f);
        if (player_.score_ > highScore_) {
            highScore_ = player_.score_;
            MarkSettingsDirty();
        }
        lastGameOverStats_ =
            String("СЧЁТ: ") + String(player_.score_) + "   |   ВОЛНА: " + String(waveNum_) + "\n" +
            String("УБИЙСТВ: ") + String(player_.kills_) + "  (ХЭДШОТОВ ◆: " + String(player_.headshots_) + ")   |   ЛУЧШЕЕ КОМБО: x" + String(bestCombo_) + "\n" +
            String("ТОЧНОСТЬ: ") + String((int)player_.GetAccuracy()) + "%   |   РЕКОРД: " + String(highScore_) + "\n" +
            String("ВРЕМЯ: ") + FormatTime(arenaTime_) + "   |   ТЕМП: " +
            String(arenaTime_ > 5.0f ? (int)(player_.kills_ / (arenaTime_ / 60.0f)) : 0) + " уб/мин";
        if (gameOverStatsText_) {
            gameOverStatsText_->SetText(lastGameOverStats_);
        }
        ShowGameOver(true);
    }

    void ShowGameOver(bool show) {
        gameOver_ = show;
        if (show) gameOverPulse_ = 0.0f;
        if (gameOverPanel_) gameOverPanel_->SetVisible(show);
        SetGameHudVisible(!show);
        SyncMouseLock();
    }

    void RestartArena() {
        ShowGameOver(false);
        StartGameMode(MODE_ARENA);
    }

    void CycleWeapon(int dir) {
        int next = (currentWeapon_ + dir + WEAPON_COUNT) % WEAPON_COUNT;
        EquipWeapon(next, false);
        PlayUISound();
        ShowMessage(String("Оружие: ") + WEAPON_DEFS[next].name);
    }

    // Q/E: переключение только по купленным скинам.
    void CycleSkin(int dir) {
        const int next = SkinInv::NextOwnedWeaponSkin(skinInv_, currentSkin_, dir, SKIN_COUNT);
        if (next < 0) { ShowMessage("PBR-скины: ни один не куплен, см. магазин"); return; }
        SelectWeaponSkin(next);
    }

    // Выбор конкретного скина (оружейка). Не купленный не применяется.
    void SelectWeaponSkin(int i) {
        if (!SkinInv::WeaponSkinOwned(skinInv_, i)) {
            ShowMessage(String("Скин «") + SKIN_DEFS[i].name + "» не куплен — см. магазин");
            return;
        }
        currentSkin_ = i;
        PlayUISound();
        RefreshWeaponMaterials();
        BuildWeaponModel(currentWeapon_);
        if (weaponNameText_) weaponNameText_->SetText(String(WEAPON_DEFS[currentWeapon_].name) + "  •  " + String(SKIN_DEFS[currentSkin_].name));
        ShowMessage(String("PBR-скин: ") + SKIN_DEFS[currentSkin_].name);
        if (armoryOpen_) UpdateArmoryHighlight();
    }

    // ================= МАГАЗИН / РЫНОК / АПГРЕЙДЕР / КЕЙСЫ =================
    // Открывается из казино (Y) и из панели помощи. Деньги — те же ¤, что
    // баланс казино: игрок заработал их за столом и тратит на скины, а не
    // на «вторую валюту, которую никто не понимает».
    void ToggleSkinShop(int tab = -1) {
        if (!skinShop_) {
            RefreshUIScale();
            auto* ui = GetSubsystem<UI>();
            if (!ui) return;
            skinShop_.reset(new SkinShopUI::Panel(context_, ui->GetRoot(), font_, uiScale_));
        }
        if (skinShopOpen_ && tab < 0) {
            CloseSkinShop();
            return;
        }
        // Кошелёк магазина = баланс казино. Панель не владеет деньгами:
        // при закрытии забираем то, что она насчитала.
        skinShop_->Bind(&skinInv_, casinoBalance_);
        if (tab >= 0) skinShop_->SetTab(tab);
        skinShop_->Show(true);
        skinShopOpen_ = true;
        // Скины меняют материал оружия — применяем сразу, чтобы в арсенале
        // игрок увидел покупку без перезахода.
        ApplyEquippedSkin();
        SyncMouseLock();
        PlayUISound();
    }

    void CloseSkinShop() {
        if (!skinShopOpen_) return;
        casinoBalance_ = skinShop_->Wallet();
        skinShopOpen_ = false;
        skinShop_->Show(false);
        ApplyEquippedSkin();
        MarkSettingsDirty();
        SyncMouseLock();
        PlayUISound();
    }

    // Надеть скин оружия из инвентаря. Каталог -> SKIN_DEFS через WeaponSkinDefIndex.
    void ApplyEquippedSkin() {
        const int eqCatalog = skinInv_.Equipped(SkinInv::KIND_WEAPON);
        const int eq = SkinInv::WeaponSkinDefIndex(eqCatalog);
        if (eq >= 0 && eq < SKIN_COUNT && eq != currentSkin_) {
            currentSkin_ = eq;
            RefreshWeaponMaterials();
            BuildWeaponModel(currentWeapon_);
            if (weaponNameText_) {
                weaponNameText_->SetText(String(WEAPON_DEFS[currentWeapon_].name) +
                                         "  \u2022  " + String(SKIN_DEFS[currentSkin_].name));
            }
            if (armoryOpen_) UpdateArmoryHighlight();
        }
    }

    // Инвентарь в settings.ini: маска владения + надетые по типам + серия
    // кейсов. Формат — строка из 0/1, чтобы не заводить вторую схему XML
    // ради 22 флагов.
    void SaveSkinInventory(XMLElement& prog) {
        String owned;
        for (int i = 0; i < SkinInv::CatalogSize(); ++i) owned += skinInv_.Owns(i) ? "1" : "0";
        prog.SetString("skinsOwned", owned);
        prog.SetString("skinEquipWeapon", String(skinInv_.Equipped(SkinInv::KIND_WEAPON)));
        prog.SetString("skinEquipChip", String(skinInv_.Equipped(SkinInv::KIND_CHIP)));
        prog.SetString("skinEquipTile", String(skinInv_.Equipped(SkinInv::KIND_TILE)));
    }

    void LoadSkinInventory(const XMLElement& prog) {
        if (!prog.HasAttribute("skinsOwned")) return;
        const String owned = prog.GetAttribute("skinsOwned");
        for (int i = 0; i < SkinInv::CatalogSize() && i < (int)owned.Length(); ++i) {
            if (owned[i] == '1' && !skinInv_.Owns(i)) skinInv_.Grant(i);
        }
        const int eqW = atoi(prog.GetAttribute("skinEquipWeapon").CString());
        const int eqC = atoi(prog.GetAttribute("skinEquipChip").CString());
        const int eqT = atoi(prog.GetAttribute("skinEquipTile").CString());
        if (eqW >= 0) skinInv_.Equip(eqW);
        if (eqC >= 0) skinInv_.Equip(eqC);
        if (eqT >= 0) skinInv_.Equip(eqT);
        ApplyEquippedSkin();
    }

    // ================= МЕНЮ АРСЕНАЛА (TAB) =================
// NOTE: methods below are part of class MyApp (do not remove this brace pair)
    void ToggleArmory() {
        armoryOpen_ = !armoryOpen_;
        if (armoryOpen_) {
            if (!armoryPanel_) CreateArmoryMenu();
            armoryPanel_->SetVisible(true);
            ShowMessage("Арсенал: клик по оружию/скину, TAB — закрыть");
            PlayUISound();
        } else {
            if (armoryPanel_) armoryPanel_->SetVisible(false);
        }
        SyncMouseLock();
        UpdateArmoryHighlight();
    }

    void CreateArmoryMenu() {
        auto* ui = GetSubsystem<UI>();
        auto* root = ui->GetRoot();
        int sw = GetSubsystem<Graphics>()->GetWidth();
        int sh = GetSubsystem<Graphics>()->GetHeight();

        armoryPanel_ = root->CreateChild<UIElement>("ArmoryPanel");
        armoryPanel_->SetSize(sw, sh);

        BorderImage* bg = armoryPanel_->CreateChild<BorderImage>();
        bg->SetSize(sw, sh);
        bg->SetColor(Color(0.012f, 0.022f, 0.045f, 0.88f));

        Text* title = armoryPanel_->CreateChild<Text>();
        title->SetFont(font_, SF(36));
        title->SetText("АРСЕНАЛ 4K PBR — CHIKENGUN 2.5");
        title->SetTextAlignment(HA_CENTER);
        title->SetPosition(sw / 2 - S(360), S(32));
        title->SetWidth(S(720));
        title->SetColor(Color(1.0f, 0.86f, 0.30f, 1.0f));
        StyleCrispText(title, true);

        Text* wHead = armoryPanel_->CreateChild<Text>();
        wHead->SetFont(font_, SF(22));
        wHead->SetText("ВООРУЖЕНИЕ (1–" + String((int)WEAPON_COUNT) + ")");
        wHead->SetPosition(sw / 2 - S(430), S(104));
        wHead->SetColor(Color(0.55f, 0.90f, 1.0f, 1.0f));
        StyleCrispText(wHead);

        for (int i = 0; i < WEAPON_COUNT; ++i) {
            Text* row = armoryPanel_->CreateChild<Text>();
            row->SetFont(font_, SF(18));
            const WeaponDef& d = WEAPON_DEFS[i];
            row->SetText(String(i + 1) + ". " + String(d.name) + "   DMG:" + String(d.damage, 0) +
                         "   ROF:" + String((int)(1.0f / d.fireRate)) + "/с   MAG:" + String(d.magSize));
            row->SetPosition(sw / 2 - S(430), S(138) + i * S(31));
            row->SetVar("index", i);
            StyleCrispText(row);
            armoryWeaponRows_.Push(SharedPtr<Text>(row));
        }

        Text* sHead = armoryPanel_->CreateChild<Text>();
        sHead->SetFont(font_, SF(22));
        sHead->SetText("PBR-ПОКРЫТИЯ (Q / E)");
        sHead->SetPosition(sw / 2 + S(60), S(104));
        sHead->SetWidth(S(420));
        sHead->SetColor(Color(0.55f, 1.0f, 0.80f, 1.0f));
        StyleCrispText(sHead);

        for (int i = 0; i < SKIN_COUNT; ++i) {
            Text* row = armoryPanel_->CreateChild<Text>();
            row->SetFont(font_, SF(19));
            const SkinDef& sk = SKIN_DEFS[i];
            String tag = sk.emissive ? " [HDR GLOW]" : (sk.metallic > 0.65f ? " [PBR МЕТАЛЛ]" : " [PBR МАТ]");
            row->SetText(String(i + 1) + ". " + String(sk.name) + tag);
            row->SetPosition(sw / 2 + S(60), S(142) + i * S(34));
            row->SetVar("index", i);
            StyleCrispText(row);
            armorySkinRows_.Push(SharedPtr<Text>(row));
        }

        Text* hint = armoryPanel_->CreateChild<Text>();
        hint->SetFont(font_, SF(16));
        hint->SetText("ЛКМ — выбрать ствол или PBR-скин   |   I — осмотреть в руках   |   TAB / ESC — закрыть");
        hint->SetTextAlignment(HA_CENTER);
        hint->SetPosition(sw / 2 - S(420), sh - S(64));
        hint->SetWidth(S(840));
        hint->SetColor(Color(0.82f, 0.88f, 0.95f, 1.0f));
        StyleCrispText(hint);

        armoryPanel_->SetVisible(false);
    }

    void UpdateArmoryHighlight() {
        for (unsigned i = 0; i < (unsigned)armoryWeaponRows_.Size(); ++i) {
            bool sel = ((int)i == currentWeapon_);
            armoryWeaponRows_[i]->SetColor(sel ? Color(1.0f, 0.86f, 0.22f, 1.0f) : Color(0.85f, 0.88f, 0.94f, 1.0f));
        }
        for (unsigned i = 0; i < (unsigned)armorySkinRows_.Size(); ++i) {
            bool sel = ((int)i == currentSkin_);
            Color sc = NormByteColor(SKIN_DEFS[i].color);
            if (sel) armorySkinRows_[i]->SetColor(Color(1.0f, 0.86f, 0.22f, 1.0f));
            else armorySkinRows_[i]->SetColor(Color(sc.r_ * 0.75f + 0.25f, sc.g_ * 0.75f + 0.25f, sc.b_ * 0.75f + 0.25f, 1.0f));
        }
    }

    void HandleArmoryClick(bool left) {
        if (!left || !armoryPanel_) return;
        auto* input = GetSubsystem<Input>();
        IntVector2 mp = input->GetMousePosition();
        auto screenPos = [](UIElement* el) -> IntVector2 {
            IntVector2 p;
            for (UIElement* e = el; e; e = e->GetParent()) { p.x_ += e->GetPosition().x_; p.y_ += e->GetPosition().y_; }
            return p;
        };
        for (unsigned i = 0; i < (unsigned)armoryWeaponRows_.Size(); ++i) {
            UIElement* row = armoryWeaponRows_[i];
            IntVector2 rp = screenPos(row);
            if (rp.x_ <= mp.x_ && mp.x_ < rp.x_ + (int)row->GetWidth() && rp.y_ <= mp.y_ && mp.y_ < rp.y_ + (int)row->GetHeight()) { EquipWeapon((int)i, false); UpdateArmoryHighlight(); return; }
        }
        for (unsigned i = 0; i < (unsigned)armorySkinRows_.Size(); ++i) {
            UIElement* row = armorySkinRows_[i];
            IntVector2 rp = screenPos(row);
            if (rp.x_ <= mp.x_ && mp.x_ < rp.x_ + (int)row->GetWidth() && rp.y_ <= mp.y_ && mp.y_ < rp.y_ + (int)row->GetHeight()) { SelectWeaponSkin((int)i); return; }
        }
    }

    // =========================================================================
    // Настройки: settings.ini + мгновенное применение на лету
    // =========================================================================

    static int XmlGetInt(const XMLElement& el, const char* name, int def) {
        if (!el || !el.HasAttribute(name)) return def;
        String s = el.GetAttribute(name).Trimmed().ToLower();
        if (s.Empty()) return def;
        if (s == "true" || s == "on" || s == "yes") return 1;
        if (s == "false" || s == "off" || s == "no") return 0;
        return atoi(s.CString());
    }
    static void XmlSetInt(XMLElement& el, const char* name, int v) {
        el.SetString(name, String(v));
    }
    static float XmlGetFloat(const XMLElement& el, const char* name, float def, float lo, float hi) {
        if (!el || !el.HasAttribute(name)) return def;
        // GetAttribute returns a temporary String; keep it alive while strtof
        // reads its buffer so saved music/SFX levels are not silently lost.
        const String attribute = el.GetAttribute(name);
        return SettingsParsing::Float(attribute.CString(), def, lo, hi);
    }

    String LegacySettingsPath() const {
        auto* fs = GetSubsystem<FileSystem>();
        return fs ? (fs->GetProgramDir() + "settings.ini") : String("settings.ini");
    }

    String SettingsDir() const {
        auto* fs = GetSubsystem<FileSystem>();
        if (!fs) return String(".");
        // Не пишем рядом с бинарником: /usr/bin и Program Files часто read-only.
        String dir = fs->GetAppPreferencesDir("CHIKENGUN", "CHIKENGUN2.1");
        return dir.Empty() ? String(".") : dir;
    }

    String SettingsPath() const {
        auto* fs = GetSubsystem<FileSystem>();
        if (!fs) return String("settings.ini");
        // Старый путь остаётся в LegacySettingsPath() для бесшовной миграции.
        String dir = fs->GetAppPreferencesDir("CHIKENGUN", "CHIKENGUN2.1");
        if (dir.Empty()) return LegacySettingsPath();
        return AddTrailingSlash(dir) + "settings.ini";
    }

    // Повреждённый settings.ini переименовываем рядом (settings.ini.bad-<время>).
    // Игрок не теряет файл (можно прислать разработчику), но и не упирается в него
    // на каждом запуске: дальше игра стартует с дефолтов и пишет их заново.
    void QuarantineBrokenSettings(const String& path) {
        auto* fs = GetSubsystem<FileSystem>();
        if (!fs || path.Empty() || !fs->FileExists(path)) return;
        const char* stamp = "bad";
        char buffer[32] = {};
        const time_t now = time(nullptr);
        if (now != (time_t)-1 && std::strftime(buffer, sizeof(buffer), "%Y%m%d-%H%M%S", std::localtime(&now)))
            stamp = buffer;
        const String quarantined = path + "." + stamp;
        if (fs->Rename(path, quarantined)) {
            settingsRecovered_ = true;
            recoveredSettingsPath_ = quarantined;
            Log::WriteRaw(String("[CHIKENGUN] settings.ini повреждён, отложен в ") + quarantined +
                          " — старт с настройками по умолчанию\n");
        }
    }

    // Читаем таблицу строк из Data. Файл маленький и плоский, поэтому разбор
    // свой (src/Loc.h), без притаскивания JSON-зависимости в игру.
    // После смены языка статический текст (заголовок меню, подпись под ним)
    // нужно перерисовать: он создаётся один раз при сборке UI.
    void RefreshLocalizedStaticTexts() {
        if (menuTitle_) menuTitle_->SetText(Tr("menu.title", "CHIKENGUN 2.5"));
        if (menuHint_)
            menuHint_->SetText(Tr("menu.hint", "WASD — выбор  •  ENTER — подтвердить  •  ESC — выход"));
        if (mainMenuPanel_) UpdateMainMenuSelection();
        if (inSettings_) UpdateSettingsDisplay();
    }

    void LoadLocalization() {
        auto* cache = GetSubsystem<ResourceCache>();
        if (!cache) return;
        // Коды языков — фиксированный список: для каждого свой файл. Один и тот же
        // формат {"key": {"ru": "...", "en": "..."}} во всех.
        static const char* kFiles[Loc::LANG_COUNT] = {
            "StringsEnRu.json", "StringsEnRu.json", "StringsDe.json", "StringsLv.json"
        };
        for (int i = 0; i < Loc::LANG_COUNT; ++i) {
            const String path = kFiles[i];
            SharedPtr<File> file = cache->GetFile(path);
            if (!file) continue;
            // В Urho3D 1.9 Deserializer::ReadBuffer() отдаёт Vector<byte>.
            const Vector<byte> bytes = file->ReadBuffer();
            std::string text;
            if (!bytes.Empty())
                text.assign(reinterpret_cast<const char*>(&bytes[0]), (std::size_t)bytes.Size());
            if (!locCatalog_.LoadJson(text))
                Log::WriteRaw(String("[CHIKENGUN] таблица строк ") + path + " не разобрана\n");
        }
        if (settingsFileHasGfx_) {
            // Язык мог быть выбран игроком раньше — уважаем сохранённое значение.
            locLang_ = (Loc::Lang)Clamp(locLanguage_, 0, (int)Loc::LANG_COUNT - 1);
        }
        Log::WriteRaw(String("[CHIKENGUN] язык интерфейса: ") + Loc::LangName(locLang_) +
                      ", строк в таблице: " + String((int)locCatalog_.Size()) + "\n");
    }

    // Одна строка окружения в лог: по ней разбираются «не запускается» и просадки
    // без просьб прислать DxDiag. Пишется уже после поднятия Graphics.
    void LogStartupEnvironment() {
        auto* gfx = GetSubsystem<Graphics>();
        auto* fs  = GetSubsystem<FileSystem>();
        Log::WriteRaw(String("[CHIKENGUN] версия ") + CHIKENGUN_VERSION_STR + "\n");
        Log::WriteRaw(String("[CHIKENGUN] настройки: ")
                      + (fs ? SettingsPath() : String("(нет FileSystem)")) + "\n");
        Log::WriteRaw(String("[CHIKENGUN] лог: ")
                      + (fs ? AddTrailingSlash(SettingsDir()) + "chikengun.log" : String("(stderr)")) + "\n");
        if (!gfx) {
            Log::WriteRaw("[CHIKENGUN] Graphics недоступен — окно не создано\n");
            return;
        }
        Log::WriteRaw(String("[CHIKENGUN] окно: ") + String(gfx->GetWidth()) + "x" + String(gfx->GetHeight())
                      + (gfx->GetFullscreen() ? " полный экран" : " оконный")
                      + ", мониторов: " + String(gfx->GetMonitorCount()) + "\n");
        // glGetString доступен только при живом GL-контексте, то есть уже после
        // создания окна — здесь это безопасно (в отличие от конструктора).
        const String renderer = QueryRendererName();
        Log::WriteRaw(String("[CHIKENGUN] GPU: ") + (renderer.Empty() ? String("(нет строки GL)") : renderer) + "\n");
        Log::WriteRaw(String("[CHIKENGUN] пресет: качество ") + String(gfxQualityIdx_)
                      + ", разрешение " + String(gfxResIdx_)
                      + ", MSAA " + String(gfxMsaaIdx_)
                      + ", SSAO " + (gfxSsao_ ? "вкл" : "выкл")
                      + ", адаптивное качество " + (adaptiveQuality_ ? "вкл" : "выкл") + "\n");
        Log::WriteRaw(String("[CHIKENGUN] звук: ") + (disableStartupAudio_ ? "выключен (нет устройства)\n" : "включён\n"));
        if (settingsRecovered_)
            Log::WriteRaw(String("[CHIKENGUN] ВНИМАНИЕ: settings.ini был повреждён и отложен в ")
                          + recoveredSettingsPath_ + ", игра стартовала с настройками по умолчанию\n");
    }

    void LoadSettingsFile() {
        auto* fs = GetSubsystem<FileSystem>();
        if (!fs) return;
        const String preferredPath = SettingsPath();
        String path = preferredPath;
        bool migrateLegacy = false;
        // Один раз подхватываем прежний settings.ini рядом с executable.
        if (!fs->FileExists(path)) {
            path = LegacySettingsPath();
            migrateLegacy = path != preferredPath;
        }
        if (!fs->FileExists(path)) return;
        SharedPtr<XMLFile> xml(new XMLFile(context_));
        if (!xml->LoadFile(path)) {
            // Битый пользовательский файл не должен скрывать рабочий legacy-конфиг.
            const String legacyPath = LegacySettingsPath();
            if (path == legacyPath || !fs->FileExists(legacyPath) || !xml->LoadFile(legacyPath)) {
                // Ни один файл не читается: старый settings.ini остаётся на месте и
                // будет ломать каждый следующий запуск. Откладываем его в сторону,
                // чтобы игрок не остался с «вечными» дефолтами без объяснения.
                QuarantineBrokenSettings(path);
                return;
            }
            // Пользовательский файл битый, но legacy-копия рабочая: откладываем первый
            // и продолжаем на втором, иначе каждая правка снова упрётся в мусор.
            if (path != legacyPath) QuarantineBrokenSettings(path);
            path = legacyPath;
            migrateLegacy = path != preferredPath;
        }
        XMLElement rootEl = xml->GetRoot();
        if (!rootEl) {
            // Файл разобрался, но корня нет — это тоже повреждение.
            QuarantineBrokenSettings(path);
            return;
        }

        XMLElement gfx = rootEl.GetChild("graphics");
        if (!gfx) gfx = rootEl;
        // Запоминаем: если секция есть, настройки выставлял игрок — авто-детект
        // железа не должен их перетирать.
        settingsFileHasGfx_ = (bool)gfx && gfx.HasAttribute("qualityPreset");

        gfxQualityIdx_  = Clamp(XmlGetInt(gfx, "qualityPreset", gfxQualityIdx_), 0, 3);
        gfxResIdx_      = Clamp(XmlGetInt(gfx, "resPreset",     gfxResIdx_),     0, 4);
        gfxDisplayMode_ = Clamp(XmlGetInt(gfx, "displayMode",   gfxDisplayMode_),0, 2);
        gfxMonitorIdx_  = Max(0, XmlGetInt(gfx, "monitor",       gfxMonitorIdx_));
        // Размер монитора из прошлой сессии: нужен на старте, пока Graphics
        // ещё не поднят, чтобы не создать окно шире экрана.
        savedMonitorW_  = Max(0, XmlGetInt(gfx, "monitorW", 0));
        savedMonitorH_  = Max(0, XmlGetInt(gfx, "monitorH", 0));
        gfxMsaaIdx_     = Clamp(XmlGetInt(gfx, "msaaIdx",       gfxMsaaIdx_),    0, 3);
        if (!gfx.HasAttribute("msaaIdx") && gfx.HasAttribute("msaa")) {
            int m = XmlGetInt(gfx, "msaa", 4);
            gfxMsaaIdx_ = (m >= 8) ? 3 : (m >= 4 ? 2 : (m >= 2 ? 1 : 0));
        }
        gfxShadowIdx_   = Clamp(XmlGetInt(gfx, "shadows",     gfxShadowIdx_),  0, 2);
        adaptiveQuality_ = XmlGetInt(gfx, "adaptive_quality", adaptiveQuality_ ? 1 : 0) != 0;
        gfxGlowIdx_     = Clamp(XmlGetInt(gfx, "bloom",       gfxGlowIdx_),    0, 2);
        gfxSsao_        = XmlGetInt(gfx, "ssao",    gfxSsao_    ? 1 : 0) != 0;
        gfxHdr_         = XmlGetInt(gfx, "hdr",     gfxHdr_     ? 1 : 0) != 0;
        gfxFxaa_        = XmlGetInt(gfx, "fxaa",    gfxFxaa_    ? 1 : 0) != 0;
        gfxSharpen_     = XmlGetInt(gfx, "sharpen", gfxSharpen_ ? 1 : 0) != 0;
        gfxVsync_       = XmlGetInt(gfx, "vsync",   gfxVsync_   ? 1 : 0) != 0;
        gfxFpsIdx_      = Clamp(XmlGetInt(gfx, "fps",         gfxFpsIdx_),     0, 3);
        gfxAnisoIdx_    = Clamp(XmlGetInt(gfx, "anisotropicIdx", gfxAnisoIdx_), 0, 2);
        if (!gfx.HasAttribute("anisotropicIdx") && gfx.HasAttribute("anisotropic")) {
            int a = XmlGetInt(gfx, "anisotropic", 16);
            gfxAnisoIdx_ = (a >= 8) ? 2 : (a >= 2 ? 1 : 0);
        }
        fovBase_        = (float)Clamp(XmlGetInt(gfx, "fov", (int)fovBase_), 75, 105);
        mouseSensIdx_   = Clamp(XmlGetInt(gfx, "mouse",       mouseSensIdx_),  0, 2);
        atmosphereIdx_  = Clamp(XmlGetInt(gfx, "atmosphere",  atmosphereIdx_), 0, 3);
        locLanguage_    = Clamp(XmlGetInt(gfx, "language",    locLanguage_),    0, (int)Loc::LANG_COUNT - 1);
        // Привязки управления: читаем только валидные коды, иначе остаётся
        // значение по умолчанию (повреждённый файл не должен «отключать» WASD).
        for (int i = 0; i < Binds::ACT_ACTION_COUNT; ++i) {
            int* v = Binds::Field(keyBinds_, i);
            if (!v) continue;
            const String attr = "bind_" + String(Binds::ActionName(i));
            const int saved = XmlGetInt(gfx, attr.CString(), *v);
            if (Binds::IsAssignable(saved)) *v = saved;
        }

        XMLElement snd = rootEl.GetChild("sound");
        if (!snd) snd = rootEl;
        sfxVolume_ = XmlGetFloat(snd, "sfx", sfxVolume_, 0.0f, 1.0f);
        musicVolume_ = XmlGetFloat(snd, "music", musicVolume_, 0.0f, 1.0f);

        XMLElement prog = rootEl.GetChild("progress");
        if (!prog) prog = rootEl;
        helpShownOnce_ = XmlGetInt(prog, "helpSeen", helpShownOnce_ ? 1 : 0) != 0;
        if (prog.HasAttribute("highscore"))
            highScore_ = Max(0, XmlGetInt(prog, "highscore", highScore_));
        if (prog.HasAttribute("achievements"))
            achievementsMask_ = Clamp(XmlGetInt(prog, "achievements", achievementsMask_), 0, Cyber::ALL_ACHIEVEMENTS_MASK);
        if (prog.HasAttribute("banyaSeen"))
            banyaSim_.lifetime.seenEndingsMask = Clamp(XmlGetInt(prog, "banyaSeen", 0), 0, Banya::ALL_ENDINGS_MASK);
        if (prog.HasAttribute("banyaRuns"))
            banyaSim_.lifetime.runs = Max(0, XmlGetInt(prog, "banyaRuns", 0));
        if (prog.HasAttribute("banyaWins"))
            banyaSim_.lifetime.wins = Max(0, XmlGetInt(prog, "banyaWins", 0));
        if (prog.HasAttribute("banyaBest"))
            banyaSim_.lifetime.bestScore = Max(0, XmlGetInt(prog, "banyaBest", 0));
        if (prog.HasAttribute("banyaBuff"))
            banyaBuffTier_ = Clamp(XmlGetInt(prog, "banyaBuff", 0), 0, 2);
        if (prog.HasAttribute("banyaCredits"))
            banyaBonusCredits_ = Clamp(XmlGetInt(prog, "banyaCredits", 0), 0, 50000);
        if (prog.HasAttribute("casinoBalance"))
            casinoBalance_ = Clamp(XmlGetInt(prog, "casinoBalance", casinoBalance_), 0, 100000000);
        if (prog.HasAttribute("econDailyDay")) econDailyDay_ = Clamp(XmlGetInt(prog, "econDailyDay", 0), 0, 100000000);
        if (prog.HasAttribute("econDailyStreak")) econDailyStreak_ = Clamp(XmlGetInt(prog, "econDailyStreak", 0), 0, 7);
        if (prog.HasAttribute("econRescueDay")) econRescueDay_ = Clamp(XmlGetInt(prog, "econRescueDay", 0), 0, 100000000);
        if (prog.HasAttribute("casinoWins"))
            casinoWins_ = Max(0, XmlGetInt(prog, "casinoWins", casinoWins_));
        if (prog.HasAttribute("casinoLosses"))
            casinoLosses_ = Max(0, XmlGetInt(prog, "casinoLosses", casinoLosses_));
        if (prog.HasAttribute("casinoMaxWin"))
            casinoMaxWin_ = Max(0, XmlGetInt(prog, "casinoMaxWin", casinoMaxWin_));
        if (prog.HasAttribute("casinoSpins"))
            casinoSessionSpins_ = Max(0, XmlGetInt(prog, "casinoSpins", casinoSessionSpins_));
        LoadSkinInventory(prog);

        if (migrateLegacy) SaveSettingsFile();
    }

    void SaveSettingsFile() {
        SharedPtr<XMLFile> xml(new XMLFile(context_));
        XMLElement rootEl = xml->CreateRoot("chikengun");
        XMLElement gfx = rootEl.CreateChild("graphics");
        static const int kMsaa[4] = { 1, 2, 4, 8 };
        static const int kAniso[3] = { 1, 4, 16 };
        XmlSetInt(gfx, "qualityPreset", gfxQualityIdx_);
        XmlSetInt(gfx, "resPreset",     gfxResIdx_);
        XmlSetInt(gfx, "displayMode",   gfxDisplayMode_);
        XmlSetInt(gfx, "monitor",       gfxMonitorIdx_);
        // Размер монитора и фактический размер окна — чтобы на следующем
        // старте было понятно, помещается ли запрошенное разрешение в экран,
        // ещё до создания окна (Graphics на тот момент не существует).
        if (auto* gfxSys = GetSubsystem<Graphics>()) {
            const IntVector2 desk = gfxSys->GetDesktopResolution(
                Clamp(gfxMonitorIdx_, 0, Max(1, gfxSys->GetMonitorCount()) - 1));
            if (desk.x_ > 0 && desk.y_ > 0) {
                XmlSetInt(gfx, "monitorW", desk.x_);
                XmlSetInt(gfx, "monitorH", desk.y_);
            }
            XmlSetInt(gfx, "windowW", gfxSys->GetWidth());
            XmlSetInt(gfx, "windowH", gfxSys->GetHeight());
        }
        XmlSetInt(gfx, "msaa",          kMsaa[Clamp(gfxMsaaIdx_, 0, 3)]);
        XmlSetInt(gfx, "msaaIdx",       gfxMsaaIdx_);
        XmlSetInt(gfx, "shadows",       gfxShadowIdx_);
        XmlSetInt(gfx, "adaptive_quality", adaptiveQuality_ ? 1 : 0);
        XmlSetInt(gfx, "bloom",         gfxGlowIdx_);
        XmlSetInt(gfx, "ssao",          gfxSsao_    ? 1 : 0);
        XmlSetInt(gfx, "hdr",           gfxHdr_     ? 1 : 0);
        XmlSetInt(gfx, "fxaa",          gfxFxaa_    ? 1 : 0);
        XmlSetInt(gfx, "sharpen",       gfxSharpen_ ? 1 : 0);
        XmlSetInt(gfx, "vsync",         gfxVsync_   ? 1 : 0);
        XmlSetInt(gfx, "fps",           gfxFpsIdx_);
        XmlSetInt(gfx, "anisotropic",   kAniso[Clamp(gfxAnisoIdx_, 0, 2)]);
        XmlSetInt(gfx, "anisotropicIdx",gfxAnisoIdx_);
        XmlSetInt(gfx, "fov",           (int)fovBase_);
        XmlSetInt(gfx, "mouse",         mouseSensIdx_);
        XmlSetInt(gfx, "atmosphere",    atmosphereIdx_);
        XmlSetInt(gfx, "language",      locLanguage_);
        // Привязки: отдельным атрибутом на действие, чтобы файл оставался
        // читаемым и старые версии просто игнорировали незнакомые ключи.
        for (int i = 0; i < Binds::ACT_ACTION_COUNT; ++i) {
            const int* v = Binds::Field(keyBinds_, i);
            if (v) XmlSetInt(gfx, ("bind_" + String(Binds::ActionName(i))).CString(), *v);
        }
        XMLElement snd = rootEl.CreateChild("sound");
        snd.SetString("sfx", String(sfxVolume_));
        snd.SetString("music", String(musicVolume_));
        XMLElement prog = rootEl.CreateChild("progress");
        XmlSetInt(prog, "highscore",    highScore_);
        XmlSetInt(prog, "helpSeen",     helpShownOnce_ ? 1 : 0);
        XmlSetInt(prog, "achievements", achievementsMask_);
        XmlSetInt(prog, "banyaSeen",    banyaSim_.lifetime.seenEndingsMask);
        XmlSetInt(prog, "banyaRuns",    banyaSim_.lifetime.runs);
        XmlSetInt(prog, "banyaWins",    banyaSim_.lifetime.wins);
        XmlSetInt(prog, "banyaBest",    banyaSim_.lifetime.bestScore);
        XmlSetInt(prog, "banyaBuff",     banyaBuffTier_);
        XmlSetInt(prog, "banyaCredits",  banyaBonusCredits_);
        XmlSetInt(prog, "casinoBalance", casinoBalance_);
        XmlSetInt(prog, "econDailyDay", econDailyDay_);
        XmlSetInt(prog, "econDailyStreak", econDailyStreak_);
        XmlSetInt(prog, "econRescueDay", econRescueDay_);
        XmlSetInt(prog, "casinoWins",    casinoWins_);
        XmlSetInt(prog, "casinoLosses",  casinoLosses_);
        XmlSetInt(prog, "casinoMaxWin",  casinoMaxWin_);
        XmlSetInt(prog, "casinoSpins",   casinoSessionSpins_);
        SaveSkinInventory(prog);
        auto* fs = GetSubsystem<FileSystem>();
        if (!fs) return;

        auto saveTo = [&](const String& dst) -> bool {
            String dir = GetPath(dst);
            if (!dir.Empty() && !fs->DirExists(dir)) fs->CreateDir(dir);
            String tmp = dst + ".tmp";
            if (!xml->SaveFile(tmp)) return false;
            // На POSIX rename() заменяет dst атомарно. Не удаляем старый
            // файл заранее: при сбое записи пользователь должен сохранить
            // предыдущие рабочие настройки.
            if (fs->Rename(tmp, dst)) return true;
            // Windows MoveFile не заменяет существующий dst. Только после
            // неудачного атомарного пути используем совместимый fallback;
            // если удаление не удалось, старый файл остаётся нетронутым.
            if (fs->FileExists(dst) && fs->Delete(dst) && fs->Rename(tmp, dst)) return true;
            // Крайний fallback для файловых систем без rename-overwrite.
            if (xml->SaveFile(dst)) {
                if (fs->FileExists(tmp)) fs->Delete(tmp);
                return true;
            }
            if (fs->FileExists(tmp)) fs->Delete(tmp);
            return false;
        };

        // Предпочтительно пользовательская директория; при отказе доступа
        // оставляем совместимый fallback рядом с бинарником.
        if (!saveTo(SettingsPath())) saveTo(LegacySettingsPath());
    }

    void ApplyDisplayMode() {
        auto* gfx = GetSubsystem<Graphics>();
        if (!gfx) return;
        static const int kResW[5] = { 0, 3840, 2560, 1920, 1600 };
        static const int kResH[5] = { 0, 2160, 1440, 1080,  900 };
        static const int kMsaa[4] = { 1, 2, 4, 8 };

        int monCount = Max(1, gfx->GetMonitorCount());
        gfxMonitorIdx_ = Clamp(gfxMonitorIdx_, 0, monCount - 1);
        int idx = Clamp(gfxResIdx_, 0, 4);
        int w = kResW[idx], h = kResH[idx];
        IntVector2 desk = gfx->GetDesktopResolution(gfxMonitorIdx_);
        int deskW = desk.x_ > 0 ? desk.x_ : 1920;
        int deskH = desk.y_ > 0 ? desk.y_ : 1080;
        if (idx == 0) {
            w = deskW;
            h = deskH;
            if (gfxDisplayMode_ == 0 && w > 1600) {
                w = Min(1600, (int)(deskW * 0.85f));
                h = Min(900,  (int)(deskH * 0.85f));
            }
        }
        bool full = (gfxDisplayMode_ == 2);
        bool borderless = (gfxDisplayMode_ == 1);
        bool resizable = (gfxDisplayMode_ == 0); // только в оконном режиме, чтобы WM 2-х мониторов не ломал borderless!
        int msaa = kMsaa[Clamp(gfxMsaaIdx_, 0, 3)];

        // Размер не может превышать выбранный монитор. Здесь стояла та же
        // дыра, что и на старте: пресет 4K на 1080p давал окно 3840x2160,
        // и оно ложилось поперёк двух экранов.
        // Рамка ВЫБРАННОГО монитора вместе с его смещением в виртуальных
        // координатах: именно это смещение игнорировалось, и окно считалось
        // от (0,0), то есть от угла первого экрана.
        MonitorLayout::Rect monitorFrame;
        {
            WindowMonitor::Display display;
            const bool haveLayout = WindowMonitor::Query(display);
            if (haveLayout && display.current == gfxMonitorIdx_)
                monitorFrame = display.bounds;
            else {
                const MonitorLayout::Rect bounds = WindowMonitor::DisplayBounds(gfxMonitorIdx_);
                monitorFrame = bounds;
            }
            if (monitorFrame.w <= 0 || monitorFrame.h <= 0)
                monitorFrame = MonitorLayout::Rect{0, 0, deskW, deskH};
            // Рабочая область (без панелей) — для оконного режима.
            if (!full) {
                const MonitorLayout::Rect usable = WindowMonitor::UsableBounds(gfxMonitorIdx_);
                if (usable.w > 0 && usable.h > 0) monitorFrame = usable;
            }
        }
        deskW = monitorFrame.w;
        deskH = monitorFrame.h;
        MonitorLayout::ClampResolutionToMonitor(w, h, monitorFrame);
        if (w <= 0 || h <= 0) { w = deskW; h = deskH; }

        gfx->SetMode(w, h, full, borderless, resizable, false, gfxVsync_, true, msaa, gfxMonitorIdx_, 0);

        // Окно могло остаться на прежнем мониторе (или накрыть оба). Переносим
        // его на выбранный: размер по размеру экрана, позиция — по центру.
        const int target = MonitorLayout::ClampMonitor(gfxMonitorIdx_, monCount);
        if (borderless || full) {
            // Borderless и полный экран обязаны совпадать с монитором ровно,
            // иначе часть кадра уходит на соседний экран.
            WindowMonitor::MoveToMonitor(target, deskW, deskH);
        } else {
            WindowMonitor::MoveToMonitor(target, Min(w, deskW), Min(h, deskH));
        }

        pendingUiRebuild_ = true;
        uiRebuildDelay_ = 0.08f;
        SyncMouseLock();
    }

    void ApplyTextureFiltering() {
        static const int kAniso[3] = { 1, 4, 16 };
        TextureFilterMode fm = FILTER_ANISOTROPIC;
        if (gfxAnisoIdx_ == 0) fm = FILTER_BILINEAR;
        else if (gfxAnisoIdx_ == 1) fm = FILTER_TRILINEAR;

        auto* renderer = GetSubsystem<Renderer>();
        auto* gfx = GetSubsystem<Graphics>();
        int aniso = kAniso[Clamp(gfxAnisoIdx_, 0, 2)];
        if (renderer) {
            renderer->SetTextureFilterMode(fm);
            renderer->SetTextureAnisotropy(aniso);
        }
        if (gfx) gfx->SetDefaultTextureAnisotropy((unsigned)aniso);

        for (unsigned i = 0; i < (unsigned)anisoTextures_.Size(); ++i) {
            if (anisoTextures_[i]) {
                anisoTextures_[i]->SetFilterMode(fm);
                anisoTextures_[i]->SetAnisotropy((unsigned)aniso);
            }
        }
    }

    void ApplyGraphicsSettings() {
        auto* renderer = GetSubsystem<Renderer>();
        if (!renderer) return;

        int q = Clamp(gfxQualityIdx_, 0, 3);
        renderer->SetMaterialQuality(q >= 2 ? QUALITY_HIGH : (q == 1 ? QUALITY_MEDIUM : QUALITY_LOW));
        renderer->SetTextureQuality(MiniTextureQuality());
        renderer->SetSpecularLighting(MatTier::UsesSpecular(q));

        static const int shadowSizes[3] = { 1024, 2048, 4096 };
        renderer->SetDrawShadows(q > 0);
        renderer->SetShadowMapSize((unsigned)shadowSizes[Clamp(gfxShadowIdx_, 0, 2)]);
        renderer->SetShadowQuality(q >= 2 ? SHADOWQUALITY_PCF_24BIT : SHADOWQUALITY_PCF_16BIT);
        renderer->SetShadowSoftness(q >= 3 ? 1.15f : 1.0f);

        renderer->SetHDRRendering(gfxHdr_);

        if (engine_) engine_->SetMaxFps(CasinoAnimation::FpsLimit(gfxFpsIdx_));

        ApplyTextureFiltering();
        SyncPbrLightScale();
        SyncPostProcessParams();

        if (soundSource_) soundSource_->SetGain(sfxVolume_);
        if (musicSource_) musicSource_->SetGain(musicVolume_);
    }

    // Строка рендерера OpenGL. У SDL она берётся вызовом glGetString, но тащить
    // GL-заголовки в MyApp.cpp не хочется (разные платформы, GLES2/GL3), поэтому
    // спрашиваем SDL тем же инстансом, которым пользуется движок.
    String QueryRendererName() {
#if defined(__linux__) && !defined(__ANDROID__)
        if (const char* r = SDL_GetCurrentVideoDriver()) {
            // Используем SDL только для строки драйвера: если контекст ещё не создан,
            // вернёт пусто — тогда сработает безопасный UNKNOWN.
            (void)r;
        }
        if (SDL_WasInit(SDL_INIT_VIDEO)) {
            SDL_Window* w = SDL_GL_GetCurrentWindow();
            if (w) {
                SDL_GLContext ctx = SDL_GL_GetCurrentContext();
                if (ctx) {
                    typedef const unsigned char* (*GetStringFn)(unsigned);
                    // GL_RENDERER = 0x1F01 — единственная константа, которая нужна;
                    // объявляем локально, чтобы не подключать <GL/gl.h>.
                    GetStringFn getStr = (GetStringFn)SDL_GL_GetProcAddress("glGetString");
                    if (getStr) {
                        const unsigned char* raw = getStr(0x1F01);
                        if (raw) return String(reinterpret_cast<const char*>(raw));
                    }
                }
            }
        }
#endif
        return String::EMPTY;
    }

    // Выставить поля из пресета (не трогая индекс пресета, если он задан вручную).
    void ApplyPerfPreset(const Perf::Preset& p) {
        gfxMsaaIdx_ = p.msaaIdx;
        gfxShadowIdx_ = p.shadowIdx;
        gfxGlowIdx_ = p.glowIdx;
        gfxAnisoIdx_ = p.anisoIdx;
        gfxSsao_ = p.ssao;
        gfxHdr_ = p.hdr;
        gfxFxaa_ = p.fxaa;
        gfxSharpen_ = p.sharpen;
        gfxResIdx_ = p.resIdx;
    }

    // Авто-настройка под железо. Вызывается ОДИН раз после создания окна и
    // только если игрок ещё не сохранял настройки (иначе уважаем его выбор).
    void AutoDetectHardware(bool force = false) {
        gpuRendererName_ = QueryRendererName();
        gpuTier_ = Perf::DetectTier(std::string(gpuRendererName_.CString()));
        if (gpuTier_ == Perf::TIER_UNKNOWN && !force) return;
        if (settingsFileHasGfx_ && !force) return;   // выбор игрока важнее
        const Perf::Preset p = Perf::PresetForTier(gpuTier_);
        gfxQualityIdx_ = p.qualityIdx;
        ApplyPerfPreset(p);
        ShowMessage(String("Железо: ") + Perf::TierName(gpuTier_) +
                    " → пресет " + String(p.qualityIdx) + "  [F7/F9]");
    }

    void ApplyQualityPresetDefaults() {
        switch (Clamp(gfxQualityIdx_, 0, 3)) {
        case 0:
            gfxMsaaIdx_ = 0; gfxShadowIdx_ = 0; gfxGlowIdx_ = 0; gfxSsao_ = false;
            gfxHdr_ = false;   gfxFxaa_ = false; gfxSharpen_ = false; gfxAnisoIdx_ = 0;
            break;
        case 1:
            gfxMsaaIdx_ = 0; gfxShadowIdx_ = 1; gfxGlowIdx_ = 1; gfxSsao_ = false;
            gfxHdr_ = true;    gfxFxaa_ = true;  gfxSharpen_ = false; gfxAnisoIdx_ = 1;
            break;
        case 2:
            gfxMsaaIdx_ = 1; gfxShadowIdx_ = 1; gfxGlowIdx_ = 1; gfxSsao_ = false;
            gfxHdr_ = true;    gfxFxaa_ = true;  gfxSharpen_ = true;  gfxAnisoIdx_ = 2;
            break;
        default:
            gfxMsaaIdx_ = 2; gfxShadowIdx_ = 2; gfxGlowIdx_ = 2; gfxSsao_ = true;
            gfxHdr_ = true;    gfxFxaa_ = true;  gfxSharpen_ = true;  gfxAnisoIdx_ = 2;
            break;
        }
    }

    // =========================================================================
    // ГЛАВНОЕ МЕНЮ (4K DPI-масштабируемый кибер-экран)
    // =========================================================================

    void CreateMainMenu() {
        if (mainMenuPanel_) return;
        RefreshUIScale();
        auto* ui = GetSubsystem<UI>();
        auto* root = ui->GetRoot();
        int sw = GetSubsystem<Graphics>()->GetWidth();
        int sh = GetSubsystem<Graphics>()->GetHeight();

        mainMenuPanel_ = root->CreateChild<UIElement>("MainMenuPanel");
        mainMenuPanel_->SetSize(sw, sh);

        BorderImage* bg = mainMenuPanel_->CreateChild<BorderImage>();
        bg->SetSize(sw, sh);
        bg->SetColor(Color(0.010f, 0.018f, 0.042f, 0.76f));
        for (int i = 0; i < 16; ++i) {
            BorderImage* band = mainMenuPanel_->CreateChild<BorderImage>();
            float t = i / 15.0f;
            float edge = fabsf(t - 0.5f) * 2.0f;
            band->SetPosition(int(t * sw), 0);
            band->SetSize(sw / 16 + 2, sh);
            band->SetColor(Color(0.0f, 0.005f, 0.02f, 0.08f + edge * edge * 0.30f));
        }
        BorderImage* topShade = mainMenuPanel_->CreateChild<BorderImage>();
        topShade->SetPosition(0, 0); topShade->SetSize(sw, sh / 6);
        topShade->SetColor(Color(0.0f, 0.0f, 0.01f, 0.36f));
        BorderImage* botShade = mainMenuPanel_->CreateChild<BorderImage>();
        botShade->SetPosition(0, sh - sh / 6); botShade->SetSize(sw, sh / 6);
        botShade->SetColor(Color(0.0f, 0.0f, 0.01f, 0.46f));

        for (int i = 0; i < 28; ++i) {
            BorderImage* p = mainMenuPanel_->CreateChild<BorderImage>();
            int sz = Max(2, S(2.0f + RandMod(3)));
            p->SetSize(sz, sz * 3);
            float hue = (RandMod(100)) / 100.0f;
            Color pc = (hue < 0.5f)
                ? Color(0.35f + hue * 0.6f, 0.78f, 1.0f, 0.55f)
                : Color(1.0f, 0.82f - (hue - 0.5f) * 0.5f, 0.25f, 0.55f);
            p->SetColor(pc);
            menuParticles_.Push(SharedPtr<BorderImage>(p));
            menuParticlePhase_.Push(RandMod(1000) / 1000.0f * 6.283f);
            menuParticleX_.Push(float(RandMod(Max(1, sw))));
            menuParticleSpeed_.Push((9.0f + RandMod(20)) * uiScale_);
        }

        int plateW = S(740), plateH = S(620);
        menuPlate_ = mainMenuPanel_->CreateChild<BorderImage>();
        menuPlate_->SetPosition(sw / 2 - plateW / 2, sh / 2 - S(308));
        menuPlate_->SetSize(plateW, plateH);
        menuPlate_->SetColor(Color(0.018f, 0.042f, 0.088f, 0.64f));

        int bTh = Max(2, S(2.0f));
        struct Edge { int x, y, w, h; };
        Edge edges[4] = {
            { sw/2 - plateW/2 - bTh, sh/2 - S(308) - bTh, plateW + bTh*2, bTh },
            { sw/2 - plateW/2 - bTh, sh/2 - S(308) + plateH, plateW + bTh*2, bTh },
            { sw/2 - plateW/2 - bTh, sh/2 - S(308) - bTh, bTh, plateH + bTh*2 },
            { sw/2 + plateW/2,       sh/2 - S(308) - bTh, bTh, plateH + bTh*2 }
        };
        for (int i = 0; i < 4; ++i) {
            BorderImage* e = mainMenuPanel_->CreateChild<BorderImage>();
            e->SetPosition(edges[i].x, edges[i].y);
            e->SetSize(edges[i].w, edges[i].h);
            e->SetColor(Color(0.25f, 0.82f, 1.0f, 0.42f));
        }

        Text* title = mainMenuPanel_->CreateChild<Text>();
        title->SetFont(font_, SF(64));
        title->SetText("CHIKENGUN 2.5");
        title->SetTextAlignment(HA_CENTER);
        title->SetPosition(sw / 2 - S(420), sh / 2 - S(284));
        title->SetWidth(S(840));
        title->SetColor(Color(1.0f, 0.85f, 0.25f, 1.0f));
        StyleFadingText(title, true);
        menuTitle_ = SharedPtr<Text>(title);

        menuAccentBar_ = mainMenuPanel_->CreateChild<BorderImage>();
        menuAccentBar_->SetPosition(sw / 2 - S(200), sh / 2 - S(206));
        menuAccentBar_->SetSize(S(400), Max(2, S(2.5f)));
        menuAccentBar_->SetColor(Color(1.0f, 0.8f, 0.2f, 0.9f));

        Text* sub = mainMenuPanel_->CreateChild<Text>();
        sub->SetFont(font_, SF(16));
        sub->SetText("ПЕРО СУДЬБЫ  /  Арена · Парная · Казино · Аркады");
        sub->SetTextAlignment(HA_CENTER);
        sub->SetPosition(sw / 2 - S(440), sh / 2 - S(190));
        sub->SetWidth(S(880));
        sub->SetColor(Color(0.48f, 0.86f, 1.0f, 0.95f));
        StyleFadingText(sub);
        menuSub_ = SharedPtr<Text>(sub);

        const char* items[7] = {
            "Полигон",
            "Арена",
            "Баня",
            "Казино",
            "Мини-игры",
            "Настройки",
            "ВЫХОД"
        };
        for (int i = 0; i < 7; ++i) {
            BorderImage* rowBg = mainMenuPanel_->CreateChild<BorderImage>();
            rowBg->SetPosition(sw / 2 - S(300), sh / 2 - S(142) + i * S(44));
            rowBg->SetSize(S(600), S(38));
            rowBg->SetColor(Color(0.05f, 0.14f, 0.24f, i == menuSel_ ? 0.52f : 0.0f));
            rowBg->SetName(String("MenuRow") + String(i));
            menuRows_.Push(rowBg);

            Text* it = mainMenuPanel_->CreateChild<Text>();
            it->SetFont(font_, SF(23));
            it->SetText(items[i]);
            it->SetPosition(sw / 2 - S(290), sh / 2 - S(137) + i * S(44));
            it->SetWidth(S(580));
            StyleFadingText(it);
            mainMenuItems_.Push(SharedPtr<Text>(it));
        }

        Text* hint = mainMenuPanel_->CreateChild<Text>();
        hint->SetFont(font_, SF(14));
        hint->SetText("Выбери режим  •  W/S — выбор  •  Enter — играть");
        hint->SetTextAlignment(HA_CENTER);
        hint->SetPosition(sw / 2 - S(440), sh / 2 + S(210));
        hint->SetWidth(S(880));
        hint->SetColor(Color(0.75f, 0.82f, 0.90f, 0.92f));
        StyleFadingText(hint);
        menuHint_ = SharedPtr<Text>(hint);

        UpdateMainMenuSelection();
    }

    void AnimateMainMenu(float dt) {
        if (!mainMenuPanel_ || !mainMenuPanel_->IsVisible()) return;
        auto* gfx = GetSubsystem<Graphics>();
        int sw = gfx->GetWidth(), sh = gfx->GetHeight();
        menuIntroTimer_ = Min(2.0f, menuIntroTimer_ + dt);
        mainMenuPanel_->SetOpacity(SplashIntro::Smooth(menuIntroTimer_ / 1.0f));
        for (unsigned i = 0; i < (unsigned)mainMenuItems_.Size(); ++i) {
            const float rowIn = SplashIntro::Smooth((menuIntroTimer_ - 0.15f - i * 0.08f) / 0.8f);
            if (mainMenuItems_[i]) mainMenuItems_[i]->SetOpacity(rowIn);
            if (i < (unsigned)menuRows_.Size() && menuRows_[i]) menuRows_[i]->SetOpacity(rowIn);
        }
        if (menuSub_) menuSub_->SetOpacity(SplashIntro::Smooth((menuIntroTimer_ - 0.10f) / 0.9f));
        if (menuHint_) menuHint_->SetOpacity(SplashIntro::Smooth((menuIntroTimer_ - 0.55f) / 0.9f));

        if (!menuBasesSet_) {
            if (menuTitle_)      menuTitleBase_  = menuTitle_->GetPosition();
            if (menuPlate_)      menuPlateBase_  = menuPlate_->GetPosition();
            if (menuAccentBar_)  menuBarBase_    = menuAccentBar_->GetPosition();
            menuBasesSet_ = true;
        }
        if (menuTitle_) {
            float pulse = 0.92f + 0.08f * sinf(timeAcc_ * 0.8f);
            menuTitle_->SetColor(Color(pulse, pulse * 0.84f, pulse * 0.28f, 1.0f));
        }
        if (menuAccentBar_) {
            int w = S(310.0f + 130.0f * (0.5f + 0.5f * sinf(timeAcc_ * 0.7f)));
            menuAccentBar_->SetSize(w, Max(2, S(2.5f)));
            menuAccentBar_->SetColor(Color(1.0f, 0.8f, 0.2f, 0.68f + 0.18f * sinf(timeAcc_ * 0.9f)));
        }
        if (menuSub_) {
            const float glow = 0.84f + 0.08f * sinf(timeAcc_ * 0.7f);
            menuSub_->SetColor(Color(0.48f, 0.86f, 1.0f, glow));
        }
        if (menuHint_) {
            menuHint_->SetColor(Color(0.75f, 0.82f, 0.90f, 0.70f + 0.12f * sinf(timeAcc_ * 0.8f)));
        }
        for (unsigned i = 0; i < (unsigned)menuParticles_.Size(); ++i) {
            BorderImage* p = menuParticles_[i].Get();
            float speed = menuParticleSpeed_[i];
            float phase = menuParticlePhase_[i];
            int py = sh - int(fmodf(timeAcc_ * speed + phase * sh, float(sh + 40))) + 20;
            int px = int(menuParticleX_[i]) + int(sinf(timeAcc_ * 0.7f + phase * 6.283f) * S(14.0f));
            p->SetPosition(px, py);
            float a = 0.55f * (float(py) / float(Max(1, sh))) + 0.1f;
            Color c = p->GetColor(C_TOPLEFT); c.a_ = a; p->SetColor(c);
        }
        auto* input = GetSubsystem<Input>();
        IntVector2 mp = input->GetMousePosition();
        float nx = (float(mp.x_) / Max(1, sw) - 0.5f);
        float ny = (float(mp.y_) / Max(1, sh) - 0.5f);
        if (menuPlate_) {
            menuPlate_->SetPosition(menuPlateBase_.x_ + int(nx * S(10.0f)),
                                    menuPlateBase_.y_ + int(ny * S(6.0f)));
        }
        if (menuTitle_) {
            const int rise = (int)((1.0f - SplashIntro::EaseOut(menuIntroTimer_ / 1.4f)) * S(24));
            menuTitle_->SetPosition(menuTitleBase_.x_ - int(nx * S(7.0f)),
                                    menuTitleBase_.y_ + rise + int(sinf(timeAcc_ * 0.6f) * S(3.0f)));
        }
        if (menuAccentBar_) {
            int w = menuAccentBar_->GetWidth();
            menuAccentBar_->SetPosition(sw / 2 - w / 2 - int(nx * S(4.0f)), menuBarBase_.y_);
        }
    }

    void ShowMainMenu(bool show) {
        inMenu_ = show;
        if (show) {
            photoMode_ = false;
            armoryOpen_ = false;
            perkShopOpen_ = false;
            helpOpen_ = false;
            if (armoryPanel_) armoryPanel_->SetVisible(false);
            if (perkShopPanel_) perkShopPanel_->SetVisible(false);
            if (helpPanel_) helpPanel_->SetVisible(false);
            if (weaponNode_) weaponNode_->SetEnabled(true);
            if (!mainMenuPanel_) CreateMainMenu();
            menuIntroTimer_ = loadingScreenActive_ ? 0.0f : 2.0f;
            mainMenuPanel_->SetOpacity(loadingScreenActive_ ? 0.0f : 1.0f);
            mainMenuPanel_->SetVisible(true);
            SetGameHudVisible(false);
            SyncMouseLock();
            SyncActiveViewport();
        } else {
            if (mainMenuPanel_) mainMenuPanel_->SetVisible(false);
            SetGameHudVisible(!photoMode_);
            SyncMouseLock();
            SyncActiveViewport();
        }
    }

    void SetGameHudVisible(bool vis) {
        if (crosshairCenter_) crosshairCenter_->SetVisible(vis);
        if (crosshairTop_) crosshairTop_->SetVisible(vis);
        if (crosshairBottom_) crosshairBottom_->SetVisible(vis);
        if (crosshairLeft_) crosshairLeft_->SetVisible(vis);
        if (crosshairRight_) crosshairRight_->SetVisible(vis);
        if (ammoText_) ammoText_->SetVisible(vis);
        if (healthText_) healthText_->SetVisible(vis);
        if (scoreText_) scoreText_->SetVisible(vis);
        if (accuracyText_) accuracyText_->SetVisible(vis);
        if (messageText_) messageText_->SetVisible(vis);
        if (weaponNameText_) weaponNameText_->SetVisible(vis);
        if (helpText_) helpText_->SetVisible(vis);
        if (hudPanelBg_) hudPanelBg_->SetVisible(vis);
        if (killFeedText_) killFeedText_->SetVisible(vis);
        if (waveBanner_) waveBanner_->SetVisible(vis);
        if (hudHpBarBg_) hudHpBarBg_->SetVisible(vis);
        if (hudHpBarFill_) hudHpBarFill_->SetVisible(vis);
        if (hudArmorBarBg_) hudArmorBarBg_->SetVisible(vis);
        if (hudArmorBarFill_) hudArmorBarFill_->SetVisible(vis);
        if (hudDashBarBg_) hudDashBarBg_->SetVisible(vis);
        if (hudDashBarFill_) hudDashBarFill_->SetVisible(vis);
        if (statusBuffText_) statusBuffText_->SetVisible(vis);
        if (hudAmmoBarBg_) hudAmmoBarBg_->SetVisible(vis);
        if (hudAmmoBarFill_) hudAmmoBarFill_->SetVisible(vis);
        if (radarBg_) radarBg_->SetVisible(vis);
        if (damageOverlay_) damageOverlay_->SetVisible(vis);
        if (!vis) {
            if (bossBarBg_) bossBarBg_->SetVisible(false);
            if (bossBarFill_) bossBarFill_->SetVisible(false);
            if (bossBarText_) bossBarText_->SetVisible(false);
        }
    }

    void UpdateMainMenuSelection() {
        // Подписи через таблицу строк: ключ + русский текст как фолбэк, чтобы
        // отсутствующая строка никогда не давала пустой пункт меню.
        static const char* labelKeys[7] = {
            "menu.range", "menu.arena", "menu.banya", "menu.casino",
            "menu.arcade", "menu.settings", "menu.quit"
        };
        static const char* labelRu[7] = {
            "Полигон", "Арена", "Баня", "Казино", "Мини-игры", "Настройки", "ВЫХОД"
        };
        String labels[7];
        for (int li = 0; li < 7; ++li) labels[li] = Tr(labelKeys[li], labelRu[li]);
        auto* gfx = GetSubsystem<Graphics>();
        int sw = gfx->GetWidth();
        for (unsigned i = 0; i < (unsigned)mainMenuItems_.Size() && i < 7u; ++i) {
            bool sel = ((int)i == menuSel_);
            mainMenuItems_[i]->SetText((sel ? "›  " : "   ") + String(labels[i]) + (sel ? "  ‹" : ""));
            Color unselCol = (i == 2) ? Color(0.96f, 0.76f, 0.48f, 1.0f)
                           : (i == 3) ? Color(0.96f, 0.84f, 0.36f, 1.0f)
                           : (i == 4) ? Color(0.96f, 0.54f, 0.84f, 1.0f)
                                      : Color(0.58f, 0.66f, 0.76f, 1.0f);
            mainMenuItems_[i]->SetColor(sel ? Color(1.0f, 0.87f, 0.30f, 1.0f) : unselCol);
            if ((int)menuRows_.Size() > (int)i) {
                BorderImage* bi = static_cast<BorderImage*>(menuRows_[i]);
                if (bi) {
                    bi->SetColor((i == 2)
                        ? Color(0.28f, 0.14f, 0.05f, sel ? 0.68f : 0.22f)
                        : (i == 3
                            ? Color(0.06f, 0.22f, 0.14f, sel ? 0.68f : 0.20f)
                            : (i == 4
                                ? Color(0.22f, 0.07f, 0.24f, sel ? 0.68f : 0.20f)
                                : Color(0.06f, 0.16f, 0.28f, sel ? 0.56f : 0.0f))));
                    IntVector2 base = bi->GetPosition();
                    bi->SetPosition(sw / 2 - S(300) + (sel ? S(5) : 0), base.y_);
                }
            }
        }
    }

    // =========================================================================
    // ПАНЕЛЬ НАСТРОЕК 4K ULTRA (15 интерактивных строк)
    // =========================================================================

    void CreateSettingsPanel() {
        if (settingsPanel_) return;
        RefreshUIScale();
        auto* ui = GetSubsystem<UI>();
        auto* root = ui->GetRoot();
        int sw = GetSubsystem<Graphics>()->GetWidth();
        int sh = GetSubsystem<Graphics>()->GetHeight();

        settingsPanel_ = root->CreateChild<UIElement>("SettingsPanel");
        settingsPanel_->SetSize(sw, sh);

        BorderImage* bg = settingsPanel_->CreateChild<BorderImage>();
        bg->SetSize(sw, sh);
        bg->SetColor(Color(0.008f, 0.016f, 0.036f, 0.93f));

        BorderImage* card = settingsPanel_->CreateChild<BorderImage>();
        int cw = S(840), ch = S(640);
        card->SetPosition(sw / 2 - cw / 2, sh / 2 - ch / 2);
        card->SetSize(cw, ch);
        card->SetColor(Color(0.016f, 0.032f, 0.064f, 0.84f));

        Text* title = settingsPanel_->CreateChild<Text>();
        title->SetFont(font_, SF(34));
        title->SetText("НАСТРОЙКИ ГРАФИКИ 4K ULTRA И ЗВУКА");
        title->SetTextAlignment(HA_CENTER);
        title->SetPosition(sw / 2 - S(400), sh / 2 - S(300));
        title->SetWidth(S(800));
        title->SetColor(Color(1.0f, 0.86f, 0.25f, 1.0f));
        StyleCrispText(title, true);

        settingsItems_.Clear();
        for (int i = 0; i < SETTINGS_ROW_COUNT; ++i) {
            Text* row = settingsPanel_->CreateChild<Text>();
            row->SetFont(font_, SF(18));
            row->SetPosition(sw / 2 - S(365), sh / 2 - S(238) + i * S(32));
            row->SetFixedWidth(S(730));
            StyleCrispText(row);
            settingsItems_.Push(SharedPtr<Text>(row));
        }

        Text* hint = settingsPanel_->CreateChild<Text>();
        hint->SetFont(font_, SF(15));
        hint->SetText("W/S или мышь — строка   •   A/D или клик — изменить   •   ENTER / ESC — сохранить и вернуться");
        hint->SetTextAlignment(HA_CENTER);
        hint->SetPosition(sw / 2 - S(450), sh / 2 + S(278));
        hint->SetWidth(S(900));
        hint->SetColor(Color(0.68f, 0.84f, 0.96f, 0.92f));
        StyleCrispText(hint);

        UpdateSettingsDisplay();
    }

    void ShowSettings(bool show) {
        inSettings_ = show;
        if (show) {
            if (!settingsPanel_) CreateSettingsPanel();
            settingsPanel_->SetVisible(true);
            UpdateSettingsDisplay();
        } else {
            if (settingsPanel_) settingsPanel_->SetVisible(false);
            MarkSettingsDirty();
            PlayUISound();
        }
        SyncMouseLock();
    }

    void UpdateSettingsDisplay() {
        static const char* qualNames[4]   = { "НИЗКИЙ", "СРЕДНИЙ", "ВЫСОКИЙ PBR", "4K ULTRA PBR" };
        static const char* resNames[5]    = { "АВТО (монитор)", "3840×2160 (4K UHD)", "2560×1440 (2K QHD)", "1920×1080 (Full HD)", "1600×900 (HD+)" };
        static const char* modeNames[3]   = { "ОКОННЫЙ", "БЕЗ РАМКИ (Borderless)", "ПОЛНЫЙ ЭКРАН" };
        static const char* msaaNames[4]   = { "ВЫКЛ (1x)", "2x MSAA", "4x MSAA", "8x MSAA" };
        static const char* shadowNames[3] = { "1024 px", "2048 px", "4096 px (4K PCF)" };
        static const char* filterNames[3] = { "Билинейная", "Трилинейная", "Анизотропная 16x" };
        static const char* fpsNames[4]    = { "60 FPS", "120 FPS", "БЕЗ ЛИМИТА", "240 FPS" };
        static const char* sensNames[3]   = { "Низкая", "Обычная", "Высокая" };

        // Часть имён — через таблицу строк (ключ есть в Data/StringsEnRu.json),
        // часть остаётся русской строкой: Tr() вернёт фолбэк, если ключа нет.
        String namesStorage[SETTINGS_ROW_COUNT] = {
            Tr("settings.graphics",   "Пресет графики"),
            Tr("settings.resolution", "Разрешение рендера"),
            Tr("settings.mode",       "Режим экрана"),
            Tr("settings.monitor",    "Монитор экрана"),
            Tr("settings.msaa",       "Сглаживание MSAA + FXAA"),
            Tr("settings.shadows",    "Карты теней (4 каскада)"),
            Tr("settings.ssao",       "SSAO4K (затенение углов)"),
            // Раньше эта строка обещала bloom, но он выключен всегда (в своё
            // время «сжёг» комнату казино), и настройка влияла только на
            // тонмаппинг — то есть название врало. Теперь честно.
            Tr("settings.tonemap",  "Тонмаппинг: HDR / SDR"),
            Tr("settings.sharpen",  "Резкость CAS 4K Contrast"),
            Tr("settings.filter",   "Фильтрация 4K текстур"),
            Tr("settings.fps",      "Лимит кадров / VSync"),
            Tr("settings.fov",      "Поле зрения камеры (FOV)"),
            Tr("settings.mouse",    "Чувствительность мыши"),
            Tr("settings.volume",   "Громкость эффектов / музыки"),
            Tr("menu.language",     "Язык интерфейса (Language)"),
            // ── Переназначение управления (src/KeyBinds.h) ──
            Tr("settings.bind.forward", "Управление: Вперёд"),
            Tr("settings.bind.back",    "Управление: Назад"),
            Tr("settings.bind.left",    "Управление: Влево"),
            Tr("settings.bind.right",   "Управление: Вправо"),
            Tr("settings.bind.jump",    "Управление: Прыжок"),
            Tr("settings.bind.reload",  "Управление: Перезарядка"),
            Tr("settings.done",         "Готово")
        };
        const String* names = namesStorage;
        static_assert(SETTINGS_ROW_COUNT == 22, "имена строк ниже должны совпадать со счётчиком");
        static constexpr int kLanguageRow = 14;    // строка выбора языка
        static constexpr int kFirstBindRow = 15;   // с какой строки начинаются привязки

        auto* gfx = GetSubsystem<Graphics>();
        int monCount = gfx ? Max(1, gfx->GetMonitorCount()) : 1;
        int curMon = Clamp(gfxMonitorIdx_, 0, monCount - 1);
        IntVector2 desk = gfx ? gfx->GetDesktopResolution(curMon) : IntVector2(1920, 1080);
        String monVal = "Монитор " + String(curMon + 1) + "/" + String(monCount) +
                        " (" + String(desk.x_ > 0 ? desk.x_ : 1920) + "×" + String(desk.y_ > 0 ? desk.y_ : 1080) + ")";
        // Показываем реальный размер окна рядом с монитором: если окно шире
        // экрана, игрок увидит это сразу, а не будет искать «растянутость».
        if (gfx) {
            const int ww = gfx->GetWidth(), wh = gfx->GetHeight();
            if (ww > desk.x_ + 2 && desk.x_ > 0)
                monVal += "  ⚠ ОКНО ШИРЕ ЭКРАНА " + String(ww) + "×" + String(wh);
        }

        String vals[SETTINGS_ROW_COUNT];
        vals[0]  = qualNames[Clamp(gfxQualityIdx_, 0, 3)];
        vals[1]  = resNames[Clamp(gfxResIdx_, 0, 4)];
        vals[2]  = modeNames[Clamp(gfxDisplayMode_, 0, 2)];
        vals[3]  = monVal;
        vals[4]  = String(msaaNames[Clamp(gfxMsaaIdx_, 0, 3)]) + (gfxFxaa_ ? " + FXAA3" : "");
        vals[5]  = shadowNames[Clamp(gfxShadowIdx_, 0, 2)];
        vals[6]  = gfxSsao_ ? "ВКЛ (8 сэмплов)" : "ВЫКЛ";
        // Bloom в игре не используется как переключатель вида: в казино он
        // обязан быть выключен (иначе «не та комната»), а в арене им управляет
        // пресет качества. Поэтому строка честно про тонмаппинг.
        vals[7]  = (gfxGlowIdx_ > 0) ? String("HDR (ACES Filmic)") : String("SDR (без bloom)");
        vals[8]  = gfxSharpen_ ? "ВКЛ (Чёткость 4K)" : "ВЫКЛ";
        vals[9]  = filterNames[Clamp(gfxAnisoIdx_, 0, 2)];
        vals[10] = String(fpsNames[Clamp(gfxFpsIdx_, 0, 3)]) + (gfxVsync_ ? " | VSync ВКЛ" : " | VSync ВЫКЛ");
        vals[11] = String((int)fovBase_) + "°";
        vals[12] = sensNames[Clamp(mouseSensIdx_, 0, 2)];
        vals[13] = "SFX " + String((int)(sfxVolume_ * 100.0f + 0.5f)) + "%  /  МУЗ " + String((int)(musicVolume_ * 100.0f + 0.5f)) + "%";
        vals[kLanguageRow] = Loc::LangName((Loc::Lang)Clamp(locLanguage_, 0, (int)Loc::LANG_COUNT - 1));
        // Строки привязок: клавиша + предупреждение о конфликте рядом, чтобы
        // игрок не узнал о нём только в бою.
        for (int i = 0; i < Binds::ACT_ACTION_COUNT; ++i) {
            const int canonical = *Binds::Field(keyBinds_, i);
            String bind = Binds::KeyName(canonical);
            const int clash = Binds::ConflictWith(keyBinds_, i, canonical);
            if (clash >= 0) bind += String("  ⚠ занята: ") + Binds::ActionName(clash);
            if (awaitingKeyBind_ && settingsSel_ == kFirstBindRow + i) bind = "НАЖМИТЕ КЛАВИШУ…";
            vals[kFirstBindRow + i] = bind;
        }
        const String readyText = "‹ СОХРАНИТЬ И ВЫЙТИ В МЕНЮ";
        // Строка с ошибкой назначения клавиши: игрок должен видеть причину
        // («ESC занят меню», «клавиша уже занята») прямо на панели.
        vals[SETTINGS_ROW_COUNT - 1] = keyBindMessage_.Empty()
            ? readyText
            : String("⚠ ") + keyBindMessage_ + "  |  " + readyText;

        for (unsigned i = 0; i < (unsigned)settingsItems_.Size() && i < (unsigned)SETTINGS_ROW_COUNT; ++i) {
            bool sel = ((int)i == settingsSel_);
            if ((int)i == SETTINGS_ROW_COUNT - 1)
                settingsItems_[i]->SetText((sel ? "›  " : "   ") + vals[i]);
            else
                settingsItems_[i]->SetText((sel ? "›  " : "   ") + String(names[i]) + ":   " + vals[i]);
            settingsItems_[i]->SetColor(sel ? Color(1.0f, 0.88f, 0.24f, 1.0f) : Color(0.84f, 0.88f, 0.94f, 1.0f));
        }
    }

    void ChangeSetting(int delta) {
        bool displayChanged = false;
        // Строка языка: переключение вперёд/назад по кругу, сразу с записью
        // выбора (сам текст перерисуется при следующем UpdateSettingsDisplay).
        if (settingsSel_ == 14 /* строка языка */) {
            const int count = (int)Loc::LANG_COUNT;
            locLanguage_ = ((locLanguage_ + (delta >= 0 ? 1 : count - 1)) % count + count) % count;
            locLang_ = (Loc::Lang)locLanguage_;
            MarkSettingsDirty();
            RefreshLocalizedStaticTexts();
            PlayUISound();
            return;
        }
        auto* gfx = GetSubsystem<Graphics>();
        int monCount = gfx ? Max(1, gfx->GetMonitorCount()) : 1;
        switch (settingsSel_) {
        case 0:
            gfxQualityIdx_ = Clamp(gfxQualityIdx_ + delta, 0, 3);
            ApplyQualityPresetDefaults();
            break;
        case 1:
            gfxResIdx_ = (gfxResIdx_ + delta + 5) % 5;
            displayChanged = true;
            break;
        case 2:
            gfxDisplayMode_ = (gfxDisplayMode_ + delta + 3) % 3;
            displayChanged = true;
            break;
        case 3:
            gfxMonitorIdx_ = (gfxMonitorIdx_ + delta + monCount) % monCount;
            displayChanged = true;
            break;
        case 4:
            gfxMsaaIdx_ = Clamp(gfxMsaaIdx_ + delta, 0, 3);
            gfxFxaa_ = (gfxMsaaIdx_ >= 1);
            displayChanged = true;
            break;
        case 5: gfxShadowIdx_ = Clamp(gfxShadowIdx_ + delta, 0, 2); break;
        case 6: gfxSsao_ = !gfxSsao_; break;
        case 7:
            gfxGlowIdx_ = Clamp(gfxGlowIdx_ + delta, 0, 2);
            gfxHdr_ = (gfxGlowIdx_ > 0);
            break;
        case 8: gfxSharpen_ = !gfxSharpen_; break;
        case 9: gfxAnisoIdx_ = Clamp(gfxAnisoIdx_ + delta, 0, 2); break;
        case 10:
            gfxFpsIdx_ = (gfxFpsIdx_ + delta + 4) % 4;
            if (delta < 0 && gfxFpsIdx_ == 2) gfxVsync_ = !gfxVsync_;
            break;
        case 11: fovBase_ = (float)Clamp((int)fovBase_ + delta * 5, 75, 105); break;
        case 12: mouseSensIdx_ = Clamp(mouseSensIdx_ + delta, 0, 2); break;
        case 13:
            sfxVolume_   = Clamp(sfxVolume_   + delta * 0.1f, 0.0f, 1.0f);
            musicVolume_ = Clamp(musicVolume_ + delta * 0.05f, 0.0f, 1.0f);
            break;
        default: return;
        }
        PlayUISound();
        if (displayChanged) ApplyDisplayMode();
        ApplyGraphicsSettings();
        UpdateSettingsDisplay();
    }

    // =========================================================================
    // РЕЖИМЫ ИГРЫ
    // =========================================================================

    void ClearEnemies() {
        ClearTransientEffects();
        for (unsigned i = 0; i < (unsigned)enemies_.Size(); ++i) {
            RemoveColliderLite(enemies_[i].colliderIdx_);
            if (enemies_[i].node_) enemies_[i].node_->Remove();
        }
        enemies_.Clear();
        for (unsigned i = 0; i < (unsigned)enemyProjectiles_.Size(); ++i)
            if (enemyProjectiles_[i].node_) enemyProjectiles_[i].node_->Remove();
        enemyProjectiles_.Clear();
        for (unsigned i = 0; i < (unsigned)playerPlasmaBolts_.Size(); ++i)
            if (playerPlasmaBolts_[i].node_) playerPlasmaBolts_[i].node_->Remove();
        playerPlasmaBolts_.Clear();
        for (unsigned i = 0; i < (unsigned)thrownGrenades_.Size(); ++i)
            if (thrownGrenades_[i].node_) thrownGrenades_[i].node_->Remove();
        thrownGrenades_.Clear();
        for (unsigned i = 0; i < (unsigned)turrets_.Size(); ++i)
            if (turrets_[i].node_) turrets_[i].node_->Remove();
        turrets_.Clear();
        for (unsigned i = 0; i < (unsigned)orbitalStrikes_.Size(); ++i) {
            if (orbitalStrikes_[i].beamNode_) orbitalStrikes_[i].beamNode_->Remove();
            if (orbitalStrikes_[i].ringNode_) orbitalStrikes_[i].ringNode_->Remove();
        }
        orbitalStrikes_.Clear();
        grappleActive_ = false;
        if (grappleBeamNode_) grappleBeamNode_->SetEnabled(false);
    }

    void StartGameMode(GameMode mode) {
        gameMode_ = mode;
        photoMode_ = false;
        perkShopOpen_ = false;
        if (perkShopPanel_) perkShopPanel_->SetVisible(false);
        if (weaponNode_) weaponNode_->SetEnabled(true);
        player_.score_ = 0;
        player_.kills_ = 0;
        player_.headshots_ = 0;
        player_.shotsFired_ = 0;
        player_.shotsHit_ = 0;
        float bonusHp  = (banyaBuffTier_ >= 2) ? 50.0f : (banyaBuffTier_ == 1 ? 25.0f : 0.0f);
        float bonusArm = (banyaBuffTier_ >= 2) ? 50.0f : (banyaBuffTier_ == 1 ? 25.0f : 0.0f);
        player_.maxHealth_ = 100.0f + bonusHp;
        player_.health_ = player_.maxHealth_;
        player_.armor_ = Min(player_.maxArmor_, 50.0f + bonusArm);
        credits_ = 100 + banyaBonusCredits_;
        banyaBonusCredits_ = 0;
        perkHpLvl_ = 0;
        perkRofLvl_ = 0;
        perkDmgLvl_ = 0;
        perkSpdLvl_ = 0;
        overdriveTimer_ = 0.0f;
        dashCooldown_ = 0.0f;
        dashTimer_ = 0.0f;
        grenadeCooldown_ = 0.0f;
        turretCooldown_ = 0.0f;
        grappleCooldown_ = 0.0f;
        orbitalCharge_ = (banyaBuffTier_ >= 2) ? 70.0f : 35.0f; // Ковш Смотрящего даёт +35% заряда Орбиты!
        activeMutator_ = Cyber::MUT_STANDARD;
        multiKillCount_ = 0;
        multiKillTimer_ = 0.0f;
        slowMoTimer_ = 0.0f;
        barrelsDetonatedRun_ = 0;
        airborneFromPad_ = false;
        bestCombo_ = 0;
        comboCount_ = 0;
        comboTimer_ = 0.0f;
        waveRespawnTimer_ = 0.0f;
        rangeRespawnTimer_ = 0.0f;
        damageFlashTimer_ = 0.0f;
        hitMarkerTimer_ = 0.0f;
        hitKillTimer_ = 0.0f;
        gameOver_ = false;
        arenaTime_ = 0.0f;
        killFeed_.Clear();
        if (killFeedText_) killFeedText_->SetText("");
        waveBannerTimer_ = 0.0f;
        if (waveBanner_) waveBanner_->SetEnabled(false);
        ClearEnemies();

        // Мгновенный респавн взрывных бочек при старте раунда
        for (unsigned bi = 0; bi < (unsigned)barrels_.Size(); ++bi) {
            ExplosiveBarrel& b = barrels_[bi];
            if (b.exploded_) {
                b.exploded_ = false;
                b.hp_ = 42.0f;
                b.respawn_ = 0.0f;
                if (b.node_) b.node_->SetEnabled(true);
                b.colliderIdx_ = AddBoxCollider(b.home_, Vector3(0.56f, 0.88f, 0.56f), Collision::BARREL, b.node_.Get());
            } else {
                b.hp_ = 42.0f;
            }
        }

        for (int i = 0; i < WEAPON_COUNT; ++i) ammoInit_[i] = false;
        EquipWeapon(currentWeapon_, true);
        ResetPickups();

        UpdateHealthDisplay();
        UpdateDashAndBuffHUD();

        if (mode == MODE_ARENA) {
            waveNum_ = 0;
            SpawnWave();
            ShowMessage("РЕЖИМ: КИБЕР-АРЕНА 4K  •  ALT — рывок, V — удар крылом, F — полигон");
        } else {
            waveNum_ = 0;
            ResetRangeTargets();
            ShowMessage("РЕЖИМ: ПОЛИГОН 4K  •  Стреляй в яблочко мишеней и бочки!  F — арена");
        }
        UpdateScoreDisplay();
        ShowMainMenu(false);
        TriggerMissionDeploy(mode);

        // Первый запуск: 12 стволов, 8 гаджетов, 6 мини-игр и казино сваливаются
        // сразу, поэтому вместо пустого экрана показываем справку по управлению
        // один раз. helpShownOnce_ сохраняется вместе с настройками.
        if (!helpShownOnce_ && !firstRunIntro_) {
            firstRunIntro_ = true;
            helpShownOnce_ = true;
            MarkSettingsDirty();
            ToggleHelp();
            ShowMessage("Первый запуск: WASD — движение, ЛКМ — огонь, F1 — вся справка");
        }
    }

    // Полная пересборка мишеней тира (без накопления узлов и коллайдеров)
    void ResetRangeTargets() {
        for (unsigned i = 0; i < (unsigned)targets_.Size(); ++i) {
            RemoveColliderLite(targets_[i].colliderIdx_);
            if (targets_[i].node_) targets_[i].node_->Remove();
        }
        targets_.Clear();
        movingTargetsLite_.Clear();
        CreateTargets();
    }

    // =========================================================================
    // ВРАГИ-РОБОТЫ: спавн, ИИ, урон
    // =========================================================================

    void EnsureRobotMaterials() {
        if (robotBodyMat_) return;
        robotBodyMat_ = MakePBR(Color(0.58f, 0.62f, 0.68f), 0.28f, 0.85f);
    }

    // Материалы глаз кэшируются по типу робота (HDR Glow для свечения в BloomHDR!)
    void EnsureEyeMaterials() {
        if (eyeMatMelee_) return;
        eyeMatMelee_    = MakeHDRGlow(Color(1.0f, 0.25f, 0.15f), 2.4f);
        eyeMatCharger_  = MakeHDRGlow(Color(1.0f, 0.55f, 0.08f), 2.6f);
        eyeMatShooter_  = MakeHDRGlow(Color(0.88f, 0.30f, 1.0f), 2.6f);
        eyeMatBoss_     = MakeHDRGlow(Color(1.0f, 0.85f, 0.15f), 3.2f);
        eyeMatKamikaze_ = MakeHDRGlow(Color(1.0f, 0.28f, 0.05f), 3.4f);
        eyeMatDrone_    = MakeHDRGlow(Color(0.20f, 0.95f, 1.0f), 3.0f);
    }

    void SpawnEnemyRobot(const Vector3& pos, EnemyType type) {
        EnsureRobotMaterials();
        EnsureEyeMaterials();
        Node* rob = scene_->CreateChild("Enemy", LOCAL);
        Vector3 initPos = (type == E_DRONE) ? Vector3(pos.x_, 3.2f, pos.z_) : pos;
        rob->SetPosition(initPos);
        rob->SetVar("enemy", true); rob->AddTag("Enemy");

        // Курица вместо робота: тело/голова/крылья/хвост/лапы из примитивов.
        // Материалы перьев выбираются по типу внутри BuildChicken.
        BuildChicken(rob, type);

        // Масштаб модели: босс крупнее, камикадзе юркий, дрон-валькирия поджарая
        float scale = (type == E_BOSS)     ? 1.75f
                    : (type == E_KAMIKAZE) ? 0.80f
                    : (type == E_DRONE)    ? 0.90f
                    : (type == E_SHOOTER)  ? 0.92f : 1.0f;
        rob->SetScale(Vector3::ONE * scale);

        // Появление: «плюх» портала + кудахтанье (раньше куры появлялись бесшумно из воздуха)
        if (!spawnRingMat_) spawnRingMat_ = MakeTinted(nullptr, nullptr, Color(120, 235, 255));
        CreateShockwave(pos, spawnRingMat_.Get(), 0.45f);
        PlayCluck(initPos, 0.5f);

        // Lite-коллайдер робота: Collision::ENEMY, ptr = узел (рейкасты пуль и LOS проходят через него)
        int colIdx = AddBoxCollider(initPos + Vector3(0, 0.85f * scale, 0),
                                    Vector3(0.58f, 0.85f, 0.62f) * scale, Collision::ENEMY, rob);

        EnemyData e;
        e.node_ = rob;
        e.colliderIdx_ = colIdx;
        e.type_ = type;
        switch (type) {
            case E_CHARGER:
                e.health_ = Balance::EnemyHp(Balance::EK_CHARGER, waveNum_); e.speed_ = 3.4f;  e.scoreValue_ = 200;
                e.patrolRadius_ = 3.0f; break;
            case E_SHOOTER:
                e.health_ = Balance::EnemyHp(Balance::EK_SHOOTER, waveNum_); e.speed_ = 1.5f;  e.scoreValue_ = 220;
                e.patrolRadius_ = 7.0f; break;
            case E_KAMIKAZE:
                e.health_ = Balance::EnemyHp(Balance::EK_KAMIKAZE, waveNum_); e.speed_ = 4.45f; e.scoreValue_ = 240;
                e.patrolRadius_ = 2.0f; break;
            case E_DRONE:
                e.health_ = Balance::EnemyHp(Balance::EK_DRONE, waveNum_); e.speed_ = 2.65f; e.scoreValue_ = 260;
                e.patrolRadius_ = 8.0f; break;
            case E_BOSS:
                e.health_ = Balance::EnemyHp(Balance::EK_BOSS, waveNum_); e.speed_ = 2.25f; e.scoreValue_ = 900;
                e.patrolRadius_ = 6.0f; break;
            default: // E_MELEE — «штурмовик», идёт в плотную
                e.health_ = Balance::EnemyHp(Balance::EK_MELEE, waveNum_); // волны постепенно жирнее
                e.speed_  = 1.9f; e.scoreValue_ = 150;
                e.patrolRadius_ = 4.0f; break;
        }
        e.maxHealth_ = e.health_;
        e.alive_ = true;
        e.patrolCenter_ = pos;
        e.phase_ = (float)(RandMod(628)) / 100.0f;
        e.attackTimer_ = 0.5f + (float)(RandMod(100)) / 100.0f; // разносим атаки по фазе
        e.strafePhase_ = (float)(RandMod(628)) / 100.0f;
        e.burstShots_ = 0.0f;
        e.burstTimer_ = 0.0f;
        e.recoilKick_ = 0.0f;
        e.headNode_ = rob->GetChild("Head", true);
        e.wingLNode_ = rob->GetChild("WingL", true);
        e.wingRNode_ = rob->GetChild("WingR", true);
        e.legLNode_ = rob->GetChild("HipL", true);
        e.legRNode_ = rob->GetChild("HipR", true);
        e.tailNode_ = rob->GetChild("Tail", true);
        e.animPhase_ = (float)(RandMod(628)) / 100.0f;   // рассинхронизируем походку
        e.cluckTimer_ = 2.0f + (float)(RandMod(600)) / 100.0f;
        enemies_.Push(e);
    }

    // Выбор типа робота для спавна с учётом номера волны
    EnemyType PickEnemyType(int slot, int total) {
        (void)total;
        if (waveNum_ >= 5 && slot == 0 && (waveNum_ % 5 == 0)) return E_BOSS;      // босс каждые 5 волн
        if (waveNum_ >= 3) {
            int roll = RandMod(100);
            if (roll < 18) return E_DRONE;
            if (roll < 36) return E_KAMIKAZE;
            if (roll < 58) return E_SHOOTER;
            if (roll < 80) return E_CHARGER;
            return E_MELEE;
        }
        if (waveNum_ >= 2) {
            int roll = RandMod(100);
            if (roll < 18) return E_KAMIKAZE;
            if (roll < 42) return E_SHOOTER;
            if (roll < 68) return E_CHARGER;
        }
        return E_MELEE;
    }

    // ── Экономика: виртуальные кредиты ─────────────────────────────────────
    static int EconToday() { return (int)(time(nullptr) / 86400); }

    void ApplyDailyBonus() {
        int streak = 0;
        const int today = EconToday();
        const int amount = Economy::DailyBonus(econDailyDay_, today, econDailyStreak_, streak);
        if (amount <= 0) return;
        casinoBalance_ = Economy::Credit(casinoBalance_, amount);
        econDailyDay_ = today;
        econDailyStreak_ = streak;
        MarkSettingsDirty();
        ShowMessage("Ежедневный бонус +" + String(amount) + " ¤  •  серия " + String(streak) + " дн.");
    }

    // Начисляет награду за убийство с учётом потолка раунда.
    void AwardKill(int scoreValue, bool headshot, bool boss) {
        Economy::KillInput ki;
        ki.scoreValue = scoreValue;
        ki.headshot = headshot;
        ki.boss = boss;
        ki.combo = Max(1, comboCount_);
        ki.wave = Max(1, waveNum_);
        const int want = Economy::KillReward(ki);
        const int got = Economy::CappedReward(econRoundEarned_, want, ki.wave);
        if (got <= 0) return;
        econRoundEarned_ += got;
        casinoBalance_ = Economy::Credit(casinoBalance_, got);
        if (boss) ShowMessage("БОСС повержен  +" + String(got) + " ¤");
    }

    // Помощь при банкротстве: кнопка казино. Возвращает false, если сейчас недоступна.
    bool ClaimRescue() {
        const int today = EconToday();
        const int amount = Economy::RescueAmount(casinoBalance_, econRescueDay_, today);
        if (amount <= 0) {
            ShowMessage("Помощь: только при балансе ниже " + String(Economy::kRescueThreshold) +
                        " ¤ и раз в сутки");
            return false;
        }
        casinoBalance_ = Economy::Credit(casinoBalance_, amount);
        econRescueDay_ = today;
        MarkSettingsDirty();
        return true;
    }

    void SpawnWave() {
        // Зачистка предыдущей волны: бонус и новый лимит наград.
        if (waveNum_ >= 1) {
            const int bonus = Economy::WaveClearBonus(waveNum_);
            casinoBalance_ = Economy::Credit(casinoBalance_, bonus);
            ShowMessage("ВОЛНА " + String(waveNum_) + " ЗАЧИЩЕНА  +" + String(bonus) + " ¤");
        }
        econRoundEarned_ = 0;
        ++waveNum_;
        activeMutator_ = Cyber::PickWaveMutator(waveNum_, RandMod(97));
        const Cyber::MutatorInfo& mut = Cyber::GetMutatorInfo(activeMutator_);
        if (waveNum_ > 1) {
            credits_ += 45;
            PushKillFeed("+45¤ БОНУС ЗА ЗАЧИСТКУ ВОЛНЫ!");
        }
        if (waveNum_ >= 5)  UnlockAchievement(4, "ШТУРМОВИК АРЕНЫ (достичь 5-й волны)");
        if (waveNum_ >= 10) UnlockAchievement(9, "ЛЕГЕНДА КУРЯТНИКА (выжить до 10-й волны)");

        // Новая волна = снабжение: без этого, как только кончаются патроны,
        // арена становится непроходимой (переключение оружия больше не читерит).
        for (int w = 0; w < WEAPON_COUNT; ++w) {
            if (!ammoInit_[w]) continue;
            reserveAmmo_[w] = WEAPON_DEFS[w].reserveMax;
        }
        reserveAmmo_[currentWeapon_] = WEAPON_DEFS[currentWeapon_].reserveMax;
        weapon_.reserveAmmo_ = reserveAmmo_[currentWeapon_];
        UpdateAmmoDisplay();

        const bool bossWave = (waveNum_ % 5 == 0) && waveNum_ >= 5;
        int count = Min(3 + waveNum_, 10);
        const float half = GameConstants::ARENA_SIZE * GameConstants::TILE_SIZE / 2.0f - 6.0f;
        const float outerSpawnRadius = Min(104.0f, half - 8.0f);
        const float innerSpawnRadius = Min(24.0f, outerSpawnRadius * 0.42f);
        Vector3 playerPos = cameraNode_ ? cameraNode_->GetPosition() : Vector3::ZERO;
        int spawned = 0;
        for (int i = 0; i < count; ++i) {
            // Ищем свободную точку: раньше робот мог появиться внутри колонны или ящика
            // и застрять там навсегда (волна не могла закончиться).
            Vector3 pos;
            bool ok = false;
            for (int attempt = 0; attempt < 24 && !ok; ++attempt) {
                float ang = (float)(RandMod(360)) * 0.0174533f;
                float r = innerSpawnRadius + (float)(RandMod(1000)) / 1000.0f * (outerSpawnRadius - innerSpawnRadius);
                pos = Vector3(cosf(ang) * r, 0.06f, sinf(ang) * r);
                pos.x_ = Clamp(pos.x_, -half, half);
                pos.z_ = Clamp(pos.z_, -half, half);
                Vector3 flat = pos - playerPos; flat.y_ = 0.0f;
                ok = flat.Length() > 7.0f && IsPointFree(pos, 0.8f);
            }
            if (!ok) continue;
            EnemyType t = PickEnemyType(i, count);
            SpawnEnemyRobot(pos, t);
            ++spawned;
        }
        String msg = "ВОЛНА " + String(waveNum_) + "! Кур: " + String(spawned);
        if (bossWave) msg += "  [БОСС!]";
        ShowMessage(msg);

        // Баннер + звук старта волны (босс-волна — отдельный цвет и рёв)
        if (waveStartSound_ && soundSource_) {
            soundSource_->SetGain(SfxGain(bossWave ? 0.9f : 0.65f));
            soundSource_->Play(waveStartSound_);
        }
        if (bossWave && bossRoarSound_) PlaySfx3D(Vector3(0, 2, 0), bossRoarSound_, 1.0f);
        ShowWaveBanner(bossWave ? ("ВОЛНА " + String(waveNum_) + " — МЕГА-ИНДЮК! [" + String(mut.name) + "]")
                                : ("ВОЛНА " + String(waveNum_) + "  •  " + String(mut.name)),
                       bossWave ? Color(1.0f, 0.35f, 0.25f) : Color(1.0f, 0.85f, 0.25f));
        PushKillFeed("ВОЛНА " + String(waveNum_) + " (" + String(mut.name) + ") — кур: " + String(spawned) + (bossWave ? " + БОСС" : ""));
        UpdateScoreDisplay();
    }

    // Проверка прямой видимости между двумя точками (препятствия: слой 1 — статика, 2 — роботы)
    bool HasLineOfSight(const Vector3& from, const Vector3& to) {
        Vector3 dir = to - from;
        float dist = dir.Length();
        if (dist < 0.01f) return true;
        dir /= dist;
        float outDist; Vector3 outPoint;
        // Битовая маска: (1<<0) статика | (1<<4) движущиеся мишени — роботы не перекрывают LOS друг другу
        return !RaycastLite(from, dir, dist - 0.3f, Collision::STATIC_MASK | Collision::MOVING_TARGET_MASK, outDist, outPoint);
    }

    void SpawnEnemyProjectile(const Vector3& origin, const Vector3& targetCamPos, float damage) {
        Vector3 dir = targetCamPos - origin;
        float len = dir.Length();
        if (len < 0.5f) return;
        dir /= len;
        // Разброс тем сильнее, чем дальше цель
        float spread = 0.02f + len * 0.004f;
        dir.x_ += ((float)(RandMod(1000) - 500) / 500.0f) * spread;
        dir.y_ += ((float)(RandMod(1000) - 500) / 500.0f) * spread * 0.5f;
        dir.Normalize();

        Node* pr = scene_->CreateChild("EnemyShot", LOCAL);
        pr->SetPosition(origin);
        StaticModel* sm = pr->CreateComponent<StaticModel>();
        sm->SetModel(sphereModel_ ? sphereModel_ : boxModel_);
        if (!enemyShotMat_) enemyShotMat_ = MakeTinted(nullptr, nullptr, Color(255, 80, 255));
        sm->SetMaterial(enemyShotMat_.Get());
        sm->SetCastShadows(false);
        if (eggMat_) sm->SetMaterial(eggMat_.Get());          // стрелок плюётся яйцом
        pr->SetScale(Vector3(0.16f, 0.21f, 0.16f));
        pr->SetRotation(Quaternion((float)(RandMod(360)), Vector3(1, 0, 0)));

        ProjectileData pd;
        pd.node_ = pr;
        pd.vel_ = dir * 26.0f; // скорость заметно ниже пули — игрок успевает увернуться
        pd.ttl_ = 3.0f;
        pd.damage_ = damage;
        if ((unsigned)enemyProjectiles_.Size() >= MAX_ENEMY_PROJECTILES) {
            if (enemyProjectiles_[0].node_) enemyProjectiles_[0].node_->Remove();
            enemyProjectiles_.Erase(0);
        }
        enemyProjectiles_.Push(pd);

        // Звук выстрела робота: играем 3D-источником. Раньше здесь вызывался PlayHitSound(),
        // т.е. игрок слышал «попадание», хотя в него только что выстрелили.
        if (explosionSource3D_ && shootSounds_[W_PISTOL]) {
            explosionSource3D_->GetNode()->SetWorldPosition(origin);
            explosionSource3D_->SetGain(SfxGain(0.55f));
            explosionSource3D_->Play(shootSounds_[W_PISTOL]);
        }
    }

    // Полёт снарядов роботов: движение, попадание по игроку (дистанционная проверка), пролёты мимо
    void UpdateEnemyProjectiles(float dt) {
        if (!cameraNode_) return;
        Vector3 camPos = cameraNode_->GetPosition();
        for (unsigned i = enemyProjectiles_.Size(); i-- > 0; ) {
            ProjectileData& p = enemyProjectiles_[i];
            p.ttl_ -= dt;
            bool dead = (p.ttl_ <= 0.0f);
            if (!dead && p.node_) {
                Vector3 pos = p.node_->GetPosition();
                Vector3 step = p.vel_ * dt;
                Vector3 next = pos + step;
                // Попадание по игроку: сфера радиуса ~0.7 вокруг камеры
                Vector3 toCam = camPos - next;
                if (toCam.LengthSquared() < 0.5f) {
                    if (!gameOver_) DamagePlayer(p.damage_, next);
                    CreateHitSpark(next);
                    dead = true;
                } else {
                    // Столкновение со статикой/мишенями: короткий Lite-рейкаст по направлению полёта
                    float stepLen = step.Length();
                    if (stepLen > 0.001f) {
                        float outDist; Vector3 outPoint;
                        if (RaycastLite(pos, step / stepLen, stepLen, Collision::STATIC_MASK | Collision::TARGET_MASK | Collision::MOVING_TARGET_MASK, outDist, outPoint)) {
                            CreateHitSpark(outPoint);
                            dead = true;
                        }
                    }
                    if (!dead) p.node_->SetPosition(next);
                }
            }
            if (dead) {
                if (p.node_) {
                    PlaySfx3D(p.node_->GetPosition(), eggSplatSound_, 0.5f);   // «шлёп» разбитого яйца
                    p.node_->Remove();
                }
                enemyProjectiles_.Erase(i);
            }
        }
    }

    // =========================================================================
    // ПИКАПЫ 4K ULTRA: Аптечка (+30 HP), Патроны (+2 маг.), Броня (+50), Овердрайв (2x)
    // =========================================================================

    void CreatePickups() {
        if (!pickupHealMat_)      pickupHealMat_      = MakeHDRGlow(Color(0.25f, 1.0f, 0.45f), 2.1f);
        if (!pickupAmmoMat_)      pickupAmmoMat_      = MakeHDRGlow(Color(1.0f, 0.84f, 0.28f), 2.1f);
        if (!pickupArmorMat_)     pickupArmorMat_     = MakeHDRGlow(Color(0.20f, 0.86f, 1.0f), 2.3f);
        if (!pickupOverdriveMat_) pickupOverdriveMat_ = MakeHDRGlow(Color(0.95f, 0.30f, 1.0f), 2.8f);

        struct SpotDef { Vector3 pos; int type; };
        const SpotDef spots[] = {
            // 4 у центральной платформы: 2 аптечки + 2 патроны
            { Vector3( 13.0f, 1.0f,   0.0f), 0 },
            { Vector3(-13.0f, 1.0f,   0.0f), 0 },
            { Vector3(  0.0f, 1.0f,  13.0f), 1 },
            { Vector3(  0.0f, 1.0f, -13.0f), 1 },
            // 4 в диагональных секторах: 2 титановые брони + 2 патроны/аптечка
            { Vector3( 34.0f, 1.0f,  34.0f), 2 },
            { Vector3(-34.0f, 1.0f, -34.0f), 2 },
            { Vector3(-34.0f, 1.0f,  34.0f), 0 },
            { Vector3( 34.0f, 1.0f, -34.0f), 1 },
            // 2 мощных сферы КИБЕР-ОВЕРДРАЙВА (2x урон) у северного и южного энергоузлов
            { Vector3(  0.0f, 1.25f,  29.0f), 3 },
            { Vector3(  0.0f, 1.25f, -29.0f), 3 }
        };

        SharedPtr<Material> crossMat = MakeHDRGlow(Color(1.0f, 0.22f, 0.26f), 2.0f);
        SharedPtr<Material> caseMat  = hdCrate_ ? SharedPtr<Material>(hdCrate_->Clone()) : MakePBR(Color(0.36f, 0.28f, 0.22f), 0.7f, 0.1f);
        SharedPtr<Material> plateMat = hdMetal_ ? SharedPtr<Material>(hdMetal_->Clone()) : MakePBR(Color(0.68f, 0.76f, 0.85f), 0.22f, 0.92f);
        Model* sph = sphereModel_ ? sphereModel_ : boxModel_;

        for (unsigned i = 0; i < sizeof(spots) / sizeof(spots[0]); ++i) {
            Node* n = scene_->CreateChild("Pickup", LOCAL);
            n->SetPosition(spots[i].pos);
            n->SetScale(Vector3::ONE * 0.42f);
            int tp = spots[i].type;
            Material* haloMat = pickupHealMat_.Get();

            if (tp == 0) {
                // Аптечка-яйцо с HDR крестом
                AddPart(n, Vector3(0, 0, 0), Vector3(0.88f, 1.05f, 0.88f), pickupHealMat_.Get(), sph);
                AddPart(n, Vector3(0, 0.05f, 0.42f), Vector3(0.48f, 0.16f, 0.12f), crossMat.Get());
                AddPart(n, Vector3(0, 0.05f, 0.43f), Vector3(0.16f, 0.48f, 0.12f), crossMat.Get());
                haloMat = pickupHealMat_.Get();
            } else if (tp == 1) {
                // Ящик с боеприпасами
                AddPart(n, Vector3(0, 0, 0), Vector3(0.82f, 0.62f, 0.82f), caseMat.Get());
                AddPart(n, Vector3(0, 0.05f, 0), Vector3(0.88f, 0.14f, 0.88f), pickupAmmoMat_.Get());
                for (int b = 0; b < 3; ++b)
                    AddPart(n, Vector3((float)(b - 1) * 0.2f, 0.38f, 0.0f), Vector3(0.14f, 0.32f, 0.14f),
                            pickupAmmoMat_.Get(), cylModel_);
                haloMat = pickupAmmoMat_.Get();
            } else if (tp == 2) {
                // Титановый бронежилет (+50 брони)
                AddPart(n, Vector3(0, 0.05f, 0), Vector3(0.86f, 0.96f, 0.34f), plateMat.Get());
                AddPart(n, Vector3(-0.34f, 0.48f, 0), Vector3(0.24f, 0.22f, 0.36f), plateMat.Get());
                AddPart(n, Vector3( 0.34f, 0.48f, 0), Vector3(0.24f, 0.22f, 0.36f), plateMat.Get());
                AddPart(n, Vector3(0, 0.08f, 0.18f), Vector3(0.36f, 0.36f, 0.10f), pickupArmorMat_.Get(), sph);
                haloMat = pickupArmorMat_.Get();
            } else {
                // Сфера КИБЕР-ОВЕРДРАЙВА (2x урон + ускоренная перезарядка)
                AddPart(n, Vector3(0, 0.10f, 0), Vector3(0.76f, 0.76f, 0.76f), pickupOverdriveMat_.Get(), sph);
                AddPart(n, Vector3(0, 0.10f, 0), Vector3(1.18f, 0.10f, 1.18f), pickupArmorMat_.Get(), cylModel_);
                AddPart(n, Vector3(0, 0.10f, 0), Vector3(0.10f, 1.18f, 1.18f), pickupOverdriveMat_.Get(), cylModel_);
                haloMat = pickupOverdriveMat_.Get();
            }

            Node* halo = AddPart(n, Vector3(0, -0.58f, 0), Vector3(1.65f, 0.06f, 1.65f), haloMat, cylModel_);
            if (halo) halo->SetScale(Vector3(1.65f, 0.06f, 1.65f));

            PickupData p;
            p.node_ = n;
            p.home_ = spots[i].pos;
            p.type_ = tp;
            p.respawn_ = 0.0f;
            pickups_.Push(p);
        }
    }

    void ResetPickups() {
        for (unsigned i = 0; i < (unsigned)pickups_.Size(); ++i) {
            PickupData& p = pickups_[i];
            p.respawn_ = 0.0f;
            if (p.node_) {
                p.node_->SetEnabled(true);
                p.node_->SetPosition(p.home_);
                p.node_->SetScale(Vector3::ONE * 0.42f);
            }
        }
    }

    void UpdatePickups(float dt) {
        if (!cameraNode_) return;
        Vector3 camPos = cameraNode_->GetPosition();
        const float r2 = GameConstants::PICKUP_RADIUS * GameConstants::PICKUP_RADIUS;

        for (unsigned i = 0; i < (unsigned)pickups_.Size(); ++i) {
            PickupData& p = pickups_[i];
            Node* n = p.node_.Get();
            if (!n) continue;

            if (p.respawn_ > 0.0f) {
                p.respawn_ -= dt;
                if (p.respawn_ <= 0.0f) {
                    n->SetEnabled(true);
                    n->SetScale(Vector3::ONE * 0.42f);
                }
                continue;
            }

            n->SetRotation(Quaternion(timeAcc_ * (p.type_ == 3 ? 115.0f : 72.0f) + (float)i * 37.0f, Vector3::UP));
            n->SetPosition(p.home_ + Vector3(0.0f, sinf(timeAcc_ * 2.2f + (float)i) * 0.16f, 0.0f));

            if ((camPos - n->GetPosition()).LengthSquared() > r2) continue;

            if (p.type_ == 0) {
                if (player_.health_ >= player_.maxHealth_) continue;
                float gain = 30.0f;
                player_.health_ = Min(player_.maxHealth_, player_.health_ + gain);
                UpdateHealthDisplay();
                ShowMessage("АПТЕЧКА +30 HP");
                PushKillFeed("аптечка  +30 HP");
                PlayUISound();
                p.respawn_ = GameConstants::PICKUP_RESPAWN;
            } else if (p.type_ == 1) {
                const WeaponDef& def = WEAPON_DEFS[currentWeapon_];
                int cur = reserveAmmo_[currentWeapon_];
                if (cur >= def.reserveMax) continue;
                int next = Min(def.reserveMax, cur + def.magSize * 2);
                reserveAmmo_[currentWeapon_] = next;
                weapon_.reserveAmmo_ = next;
                UpdateAmmoDisplay();
                ShowMessage("БОЕПРИПАСЫ +" + String(next - cur));
                PushKillFeed("патроны  +" + String(next - cur));
                PlayUISound();
                p.respawn_ = GameConstants::PICKUP_RESPAWN;
            } else if (p.type_ == 2) {
                if (player_.armor_ >= player_.maxArmor_) continue;
                player_.armor_ = Min(player_.maxArmor_, player_.armor_ + 50.0f);
                UpdateHealthDisplay();
                ShowMessage("ТИТАНОВАЯ БРОНЯ +50");
                PushKillFeed("броня  +50 SHIELD");
                if (soundSource_ && armorPickupSound_) { soundSource_->SetGain(SfxGain(0.85f)); soundSource_->Play(armorPickupSound_); }
                else PlayUISound();
                p.respawn_ = 22.0f;
            } else {
                overdriveTimer_ = 12.0f;
                UpdateDashAndBuffHUD();
                ShowMessage("◆ КИБЕР-ОВЕРДРАЙВ: 2× УРОН И БЫСТРАЯ ПЕРЕЗАРЯДКА (12 сек)!");
                PushKillFeed("◆ КИБЕР-ОВЕРДРАЙВ 2X АКТИВЕН!");
                if (soundSource_ && overdriveSound_) { soundSource_->SetGain(SfxGain(0.9f)); soundSource_->Play(overdriveSound_); }
                else PlayUISound();
                p.respawn_ = 32.0f;
            }
            n->SetEnabled(false);
        }
    }

    // Движение «летучих» мишеней тира без Bullet: простая интеграция + отскок от границ
    void UpdateMovingTargetsLite(float dt) {
        const float half = GameConstants::ARENA_SIZE * GameConstants::TILE_SIZE / 2.0f - 3.0f;
        for (unsigned i = 0; i < (unsigned)movingTargetsLite_.Size(); ++i) {
            MovingTargetLite& mt = movingTargetsLite_[i];
            // Уничтоженная мишень остаётся жить как отсоединённый узел (SharedPtr держит её),
            // поэтому проверяем ещё и сцену — иначе запись висит вечно.
            if (!mt.node_ || !mt.node_->GetScene()) continue;
            Vector3 p = mt.node_->GetPosition();
            p += mt.vel_ * dt;
            if (fabsf(p.x_) > half) { mt.vel_.x_ = -mt.vel_.x_; p.x_ = Clamp(p.x_, -half, half); }
            if (fabsf(p.z_) > half) { mt.vel_.z_ = -mt.vel_.z_; p.z_ = Clamp(p.z_, -half, half); }
            mt.node_->SetPosition(p);
            MoveColliderLite(mt.colliderIdx_, p);
        }
    }

    // Мини-физика осколков: гравитация, отскок от пола y=0.05, затухание
    void UpdateDebrisLite(float dt) {
        for (unsigned i = debrisLite_.Size(); i-- > 0; ) {
            DebrisData& d = debrisLite_[i];
            if (!d.node_ || !d.node_->GetScene()) { debrisLite_.Erase(i); continue; }
            d.ttl_ -= dt;
            if (d.ttl_ <= 0.0f) { d.node_->Remove(); debrisLite_.Erase(i); continue; }
            d.vel_.y_ -= GameConstants::GRAVITY * dt;
            d.pos_ += d.vel_ * dt;
            if (d.pos_.y_ < 0.05f) {
                d.pos_.y_ = 0.05f;
                d.vel_.y_ = -d.vel_.y_ * 0.35f;       // restitution
                d.vel_.x_ *= 0.7f; d.vel_.z_ *= 0.7f; // трение о пол
            }
            d.node_->SetPosition(d.pos_);
            d.node_->SetRotation(Quaternion(d.spin_.x_ * dt * 57.3f, Vector3(1,0,0)) *
                                 Quaternion(d.spin_.y_ * dt * 57.3f, Vector3(0,1,0)));
        }
    }

    void UpdateEnemies(float dt) {
        Vector3 camPos = cameraNode_ ? cameraNode_->GetPosition() : Vector3::ZERO;
        // Сначала убираем «мёртвые» записи из массива (чистка памяти)
        for (unsigned i = enemies_.Size(); i-- > 0; ) {
            if (!enemies_[i].alive_) { RemoveColliderLite(enemies_[i].colliderIdx_); enemies_.Erase(i); }
        }
        for (unsigned i = 0; i < (unsigned)enemies_.Size(); ++i) {
            EnemyData& e = enemies_[i];
            if (!e.alive_) continue;
            Node* n = e.node_.Get();
            if (!n) { e.alive_ = false; continue; }

            Vector3 p = n->GetPosition();
            Vector3 toCam = camPos - p; toCam.y_ = 0.0f;
            float dist = toCam.Length();
            Vector3 toDir = dist > 0.01f ? toCam / dist : Vector3::FORWARD;

            Vector3 move = Vector3::ZERO;
            e.attackTimer_ -= dt;
            e.strafePhase_ += dt * 2.2f;
            // Оглушение: враг не атакует, очередь стрелка обрывается.
            e.stagger_ = Max(0.0f, e.stagger_ - dt);
            const bool staggered = e.stagger_ > 0.0f;
            if (staggered) e.burstShots_ = 0.0f;
            if (e.cryoSlowTimer_ > 0.0f) e.cryoSlowTimer_ = Max(0.0f, e.cryoSlowTimer_ - dt);
            const float mutSpd = Cyber::GetMutatorInfo(activeMutator_).speedMul;
            const float cryoMul = e.cryoSlowTimer_ > 0.0f ? e.cryoSlowMul_ : 1.0f;
            const float effSpd = e.speed_ * mutSpd * cryoMul * (e.enraged_ ? 1.32f : 1.0f);

            switch (e.type_) {
            case E_SHOOTER: {
                // Держит дистанцию ~10-14 м, стреляет очередями только с прямой видимостью
                bool los = HasLineOfSight(p + Vector3(0, 0.9f, 0), camPos);
                if (dist > 13.0f)      move = toDir * effSpd;
                else if (dist < 8.0f)  move = -toDir * effSpd;
                else                   move = Vector3(-toDir.z_, 0, toDir.x_) * effSpd * 0.6f * sinf(e.strafePhase_);
                // Очередь из 3 выстрелов каждые ~2.5 сек
                if (e.burstShots_ > 0.0f) {
                    e.burstTimer_ -= dt;
                    if (e.burstTimer_ <= 0.0f) {
                        e.burstShots_ -= 1.0f;
                        e.burstTimer_ = 0.18f;
                        e.recoilKick_ = 0.18f;
                        SpawnEnemyProjectile(p + Vector3(0, 1.1f, 0) + toDir * 0.6f, camPos, 8.0f);
                    }
                } else if (los && e.attackTimer_ <= 0.0f && dist < 22.0f && !staggered) {
                    e.attackTimer_ = 2.2f + (float)(RandMod(80)) / 100.0f;
                    e.burstShots_ = 3.0f;
                    e.burstTimer_ = 0.0f;
                }
                break;
            }
            case E_CHARGER: {
                // Быстро рвётся в упор, петляет; контактный удар 20 урона, кулдаун 1.5 сек
                Vector3 strafe(-toDir.z_, 0, toDir.x_);
                move = (toDir + strafe * 0.35f * sinf(e.strafePhase_)) * effSpd;
                if (dist < 1.6f && e.attackTimer_ <= 0.0f && !staggered) {
                    e.attackTimer_ = 1.5f;
                    e.recoilKick_ = 0.25f;
                    DamagePlayer(20.0f);
                    AddCameraShake(0.2f);
                    CreateHitSpark((p + camPos) * 0.5f);
                }
                break;
            }
            case E_BOSS: {
                // При падении HP ниже 50% Мега-Индюк впадает в ЯРОСТЬ (рёв, ударная волна, веерный залп!)
                if (!e.enraged_ && e.health_ <= e.maxHealth_ * 0.5f) {
                    e.enraged_ = true;
                    n->SetScale(n->GetScale() * 1.12f);
                    CreateShockwave(p + Vector3(0, 0.5f, 0), nullptr, 0.7f);
                    if (bossRoarSound_) PlaySfx3D(p, bossRoarSound_, 1.0f);
                    ShowWaveBanner("[!] МЕГА-ИНДЮК ВПАЛ В ЯРОСТЬ!", Color(1.0f, 0.22f, 0.22f));
                    PushKillFeed("[!] БОСС В ЯРОСТИ: СКОРОСТЬ И ТРОЙНОЙ ЗАЛП!");
                }
                move = toDir * effSpd;
                if (dist < 2.2f && e.attackTimer_ <= 0.0f && !staggered) {
                    e.attackTimer_ = e.enraged_ ? 0.9f : 1.2f;
                    e.recoilKick_ = 0.3f;
                    DamagePlayer(e.enraged_ ? 36.0f : 30.0f);
                    AddCameraShake(0.3f);
                    CreateHitSpark((p + camPos) * 0.5f);
                } else if (e.attackTimer_ <= 0.0f && dist > 5.5f && !staggered && (RandMod(100)) < (e.enraged_ ? 55 : 30)) {
                    e.attackTimer_ = e.enraged_ ? 1.65f : 2.5f;
                    Vector3 side(-toDir.z_, 0.0f, toDir.x_);
                    SpawnEnemyProjectile(p + Vector3(0, 1.6f, 0) + toDir, camPos, 12.0f);
                    if (e.enraged_) {
                        SpawnEnemyProjectile(p + Vector3(0, 1.6f, 0) + toDir, camPos + side * 2.6f, 11.0f);
                        SpawnEnemyProjectile(p + Vector3(0, 1.6f, 0) + toDir, camPos - side * 2.6f, 11.0f);
                    }
                }
                break;
            }
            case E_KAMIKAZE: {
                // Цыплёнок-камикадзе: несётся зигзагом с тикающей C4; вблизи взрывается сам!
                Vector3 strafe(-toDir.z_, 0, toDir.x_);
                move = (toDir + strafe * 0.50f * sinf(e.strafePhase_ * 1.9f)) * effSpd;
                e.burstTimer_ -= dt;
                float beepPeriod = Clamp(dist * 0.045f, 0.11f, 0.55f);
                if (dist < 16.0f && e.burstTimer_ <= 0.0f) {
                    e.burstTimer_ = beepPeriod;
                    if (kamikazeBeepSound_) PlaySfx3D(p, kamikazeBeepSound_, 0.55f);
                }
                if (dist < 1.85f && !staggered) {
                    e.alive_ = false;
                    Vector3 boomPos = p + Vector3(0, 0.7f, 0);
                    n->Remove();
                    CreateExplosionEffect(boomPos);
                    CreateShockwave(boomPos, nullptr, 0.65f);
                    if (barrelBoomSound_) PlaySfx3D(boomPos, barrelBoomSound_, 0.95f);
                    ApplyExplosionDamage(boomPos, 75.0f);
                    AddCameraShake(0.24f);
                    PushKillFeed("[!] ПОДРЫВ ЦЫПЛЁНКА-КАМИКАДЗЕ!");
                    continue;
                }
                break;
            }
            case E_DRONE: {
                // Реактивная куро-валькирия: парит над укрытиями (y ~ 3.2..4.1 м) и ведёт огонь сверху!
                Vector3 strafe(-toDir.z_, 0, toDir.x_);
                if (dist > 15.0f)      move = toDir * effSpd;
                else if (dist < 8.5f)  move = -toDir * effSpd * 0.8f;
                else                   move = strafe * effSpd * 0.9f * cosf(e.strafePhase_ * 0.7f);
                if (e.attackTimer_ <= 0.0f && dist < 26.0f && !staggered) {
                    e.attackTimer_ = 1.95f + (float)(RandMod(70)) / 100.0f;
                    e.recoilKick_ = 0.16f;
                    SpawnEnemyProjectile(p + Vector3(0, 0.9f, 0) + toDir * 0.5f, camPos, 10.0f);
                }
                break;
            }
            default: { // E_MELEE — петляет волной при сближении + обход препятствий + выпад клювом
                Vector3 probePos = p + Vector3(0, 0.6f, 0);
                bool blocked = false;
                if (dist > 1.5f) {
                    float outDist; Vector3 outPoint; Vector3 outNormal;
                    if (RaycastLite(probePos, toDir, 2.2f, Collision::STATIC_MASK | Collision::MOVING_TARGET_MASK, outDist, outPoint, nullptr, nullptr, &outNormal)) {
                        blocked = true;
                        // Скольжение вдоль нормали препятствия + лёгкий «инстинкт стаи»
                        Vector3 slide = outNormal.CrossProduct(Vector3::UP);
                        slide.y_ = 0;
                        if (slide.LengthSquared() > 0.001f)
                            move = slide.Normalized() * effSpd * (sinf(e.strafePhase_) > 0 ? 1.0f : -1.0f);
                    }
                }
                if (!blocked) {
                    Vector3 strafe(-toDir.z_, 0.0f, toDir.x_);
                    float weave = (dist > 2.4f) ? 0.36f * sinf(e.strafePhase_ * 0.9f) : 0.0f;
                    move = (toDir + strafe * weave) * effSpd;
                }
                if (dist < 1.45f && e.attackTimer_ <= 0.0f && !staggered) {
                    e.attackTimer_ = 1.0f;
                    e.recoilKick_ = 0.2f;
                    e.lungeTimer_ = 0.26f;
                    DamagePlayer(10.0f);
                    AddCameraShake(0.12f);
                }
                break;
            }
            }

            // Оглушённый стоит на месте; откид (м/с) добавляется поверх и гаснет экспонентой.
            if (staggered) move = Vector3::ZERO;
            {
                const float kl = e.knock_.Length();
                if (kl > 1e-4f) {
                    move += e.knock_;
                    const float nl = Combat::DecayKnock(kl, dt);
                    e.knock_ *= (nl / kl);
                } else {
                    e.knock_ = Vector3::ZERO;
                }
            }

            // Расталкивание роботов, чтобы они не слипались в одну точку
            for (unsigned j = 0; j < (unsigned)enemies_.Size(); ++j) {
                if (j == i || !enemies_[j].alive_) continue;
                Node* other = enemies_[j].node_.Get();
                if (!other) continue;
                Vector3 d = p - other->GetPosition();
                d.y_ = 0.0f;
                float dd = d.Length();
                if (dd > 0.01f && dd < 1.5f) move += d / dd * (1.5f - dd) * 2.5f;
            }

            // Интеграция движения с ограничением по арене.
            // Для летающей E_DRONE обходим наземные ящики на высоте полёта!
            Vector3 np = (e.type_ == E_DRONE) ? (p + move * dt) : PushOutOfObstacles(p + move * dt, 0.55f, 0.55f);
            const float half = GameConstants::ARENA_SIZE * GameConstants::TILE_SIZE / 2.0f - 2.0f;
            np.x_ = Clamp(np.x_, -half, half);
            np.z_ = Clamp(np.z_, -half, half);
            float bob = 0.04f * sinf(timeAcc_ * 3.0f + e.phase_);
            // Визуальный «откат» при выстреле/ударе: приседание модели
            if (e.recoilKick_ > 0.0f) e.recoilKick_ = Max(0.0f, e.recoilKick_ - dt);
            float kick = e.recoilKick_ * 0.6f;
            float baseY = (e.type_ == E_DRONE) ? (3.25f + 0.55f * sinf(timeAcc_ * 2.3f + e.phase_)) : (0.06f + bob);
            Vector3 newPos(np.x_, baseY - kick, np.z_);
            n->SetPosition(newPos);
            float bodyScale = Max(0.1f, n->GetScale().y_);
            ResizeColliderLite(e.colliderIdx_, Vector3(0.58f, 0.85f, 0.62f) * bodyScale);
            MoveColliderLite(e.colliderIdx_, newPos + Vector3(0, 0.85f * bodyScale, 0)); // центр тела курицы

            if (dist > 0.5f) {
                float yawDeg = atan2f(toCam.x_, toCam.z_) * 57.29578f;
                n->SetRotation(Quaternion(yawDeg, Vector3::UP));
            }

            // Курицы кудахчут в простое — арена не «мёртвая»
            e.cluckTimer_ -= dt;
            if (e.cluckTimer_ <= 0.0f) {
                e.cluckTimer_ = 6.0f + (float)(RandMod(600)) / 100.0f;
                PlayCluck(p, 0.30f);
            }

            // === Куриная анимация: походка, выпад клювом, взмахи крыльями ===
            if (e.lungeTimer_ > 0.0f) e.lungeTimer_ = Max(0.0f, e.lungeTimer_ - dt);
            {
                float speedNow = Vector3(move.x_, 0.0f, move.z_).Length();
                e.animPhase_ += dt * (3.2f + speedNow * 3.4f);
                float walk = sinf(e.animPhase_);
                float lungeAmt = e.lungeTimer_ > 0.0f ? sinf((e.lungeTimer_ / 0.26f) * 3.1415926f) : 0.0f;
                if (Node* head = e.headNode_.Get()) {
                    head->SetPosition(Vector3(0.0f, CH_HEAD_Y + 0.05f * walk - 0.08f * lungeAmt,
                                              CH_HEAD_Z + 0.05f * fabsf(walk) + 0.32f * lungeAmt));
                    head->SetRotation(Quaternion(7.0f * walk + 26.0f * lungeAmt, Vector3(1, 0, 0)));
                }
                if (Node* l = e.legLNode_.Get()) l->SetRotation(Quaternion( 30.0f * walk, Vector3(1, 0, 0)));
                if (Node* r = e.legRNode_.Get()) r->SetRotation(Quaternion(-30.0f * walk, Vector3(1, 0, 0)));
                // Крылья: мелкая дрожь на месте, широкий взмах на бегу/рывке
                float flap = 6.0f + 30.0f * Max(0.0f, walk) * (speedNow > 0.8f ? 1.0f : 0.3f) + 25.0f * lungeAmt;
                if (Node* wl = e.wingLNode_.Get()) wl->SetRotation(Quaternion( 18.0f + flap, Vector3(0, 0, 1)));
                if (Node* wr = e.wingRNode_.Get()) wr->SetRotation(Quaternion(-18.0f - flap, Vector3(0, 0, 1)));
                if (Node* tail = e.tailNode_.Get())
                    tail->SetRotation(Quaternion(8.0f * sinf(e.animPhase_ * 0.45f), Vector3(0, 1, 0)));
            }
        }
    }

    void UpdateCorpses(float dt) {
        for (unsigned i = corpses_.Size(); i-- > 0; ) {
            EnemyCorpse& c = corpses_[i];
            Node* n = c.node_.Get();
            if (!n || !n->GetScene()) { corpses_.Erase(i); continue; }
            c.age_ += dt;
            if (c.age_ >= c.maxAge_) {
                n->Remove();
                corpses_.Erase(i);
                continue;
            }
            float fallT = Clamp(c.age_ / 0.42f, 0.0f, 1.0f);
            float ease = 1.0f - (1.0f - fallT) * (1.0f - fallT);
            float sinkT = c.age_ > (c.maxAge_ - 0.70f)
                ? Clamp((c.age_ - (c.maxAge_ - 0.70f)) / 0.70f, 0.0f, 1.0f) : 0.0f;
            Vector3 p = n->GetPosition();
            float y = Lerp(c.startY_, 0.24f, ease) - sinkT * 0.95f;
            n->SetPosition(Vector3(p.x_, y, p.z_));
            n->SetRotation(Quaternion(c.fallSide_ * 88.0f * ease, Vector3(0, 0, 1)) *
                           Quaternion(22.0f * c.fallSide_ * ease, Vector3(1, 0, 0)));
        }
    }

    // Вес врага для реакции на попадание (CombatCore.h).
    static int EnemyWeight(EnemyType t) {
        switch (t) {
        case E_BOSS:    return Combat::WEIGHT_HEAVY;
        case E_MELEE:
        case E_CHARGER: return Combat::WEIGHT_MEDIUM;
        default:        return Combat::WEIGHT_LIGHT;
        }
    }
    // Множитель откида по текущему стволу: тяжёлое сбивает, дробь и миниган — нет.
    float WeaponKnockMul() const {
        switch (currentWeapon_) {
        case W_SNIPER:
        case W_LAUNCHER: return 1.5f;
        case W_RAILGUN:  return 1.2f;
        case W_SHOTGUN:  return 0.8f;   // 8 дробин: каждая толкает, суммарно хватает
        case W_MINIGUN:  return 0.6f;
        default:         return 1.0f;
        }
    }

    // hitDir — направление от источника удара к цели (откид идёт по нему).
    void DamageEnemy(EnemyData& e, float damage, bool isHeadshot = false, const Vector3& hitDir = Vector3::ZERO) {
        if (!e.alive_) return;
        e.health_ -= damage;
        if (e.health_ > 0.0f) {
            // Оглушение и откид: живой враг на мгновение теряет темп и отлетает от стрелка.
            const Combat::HitReaction hr = Combat::ComputeHitReaction(
                damage, e.maxHealth_, isHeadshot, EnemyWeight(e.type_), WeaponKnockMul(), false);
            e.stagger_ = Combat::ExtendStagger(e.stagger_, hr.stagger);
            Vector3 flat(hitDir.x_, 0.0f, hitDir.z_);
            if (flat.LengthSquared() > 1e-6f) {
                e.knock_ += flat.Normalized() * hr.knock;
                const float kl = e.knock_.Length();
                if (kl > 4.5f) e.knock_ *= (4.5f / kl);
            }
        }
        Node* n = e.node_.Get();
        if (n) {
            CreateHitSpark(n->GetPosition() + Vector3(0, 0.5f, 0));
            // Пух: 2 пёрышка из точки попадания — сразу видно, что попал по курице
            if (featherMat_) {
                for (int k = 0; k < 2; ++k) {
                    Node* f = scene_->CreateChild("HitFeather", LOCAL);
                    f->SetPosition(n->GetPosition() + Vector3(0, 0.9f, 0));
                    f->SetScale(Vector3(0.05f, 0.02f, 0.18f));
                    StaticModel* fsm = f->CreateComponent<StaticModel>();
                    fsm->SetModel(boxModel_);
                    fsm->SetMaterial(featherMat_.Get());
                    fsm->SetCastShadows(false);
                    float a = (float)(RandMod(628)) / 100.0f;
                    DebrisData fd;
                    fd.node_ = f;
                    fd.pos_ = n->GetPosition() + Vector3(0, 0.9f, 0);
                    fd.vel_ = Vector3(cosf(a) * 1.6f, 1.6f + (float)(RandMod(100)) / 100.0f, sinf(a) * 1.6f);
                    fd.spin_ = Vector3((float)(RandMod(400) - 200), (float)(RandMod(400) - 200), 0.0f) * 0.02f;
                    fd.ttl_ = 1.8f;
                    AddDebris(fd);
                }
            }
            PlayHitSound();
            // Визуальный «откид» без физики: короткий наклон модели робота
            e.recoilKick_ = 0.35f;
        }
        if (e.health_ <= 0.0f) {
            e.alive_ = false;
            Vector3 deathPos = n ? n->GetPosition() : Vector3::ZERO;
            EnemyType killedType = e.type_;
            int scoreVal = e.scoreValue_;
            AwardKill(scoreVal, isHeadshot, killedType == E_BOSS);
            if (n) {
                CreateExplosionEffect(deathPos);
                CreateFeatherBurst(deathPos, killedType);   // курица «взрывается» перьями
                PlaySfx3D(deathPos, killedType == E_BOSS ? bossRoarSound_ : squawkSound_, 0.85f);
                CreateDebrisBurst(deathPos);
                PlayExplosionAt(deathPos);
                RemoveColliderLite(e.colliderIdx_);
                e.colliderIdx_ = -1;
                if (killedType == E_KAMIKAZE) {
                    n->Remove();
                } else {
                    if ((unsigned)corpses_.Size() >= 24u) {
                        if (corpses_[0].node_) corpses_[0].node_->Remove();
                        corpses_.Erase(0);
                    }
                    EnemyCorpse cp;
                    cp.node_ = SharedPtr<Node>(n);
                    cp.age_ = 0.0f;
                    cp.maxAge_ = 3.5f;
                    cp.fallSide_ = (RandMod(2) == 0) ? 1.0f : -1.0f;
                    cp.startY_ = deathPos.y_;
                    corpses_.Push(cp);
                }
            }

            const Cyber::MutatorInfo& mut = Cyber::GetMutatorInfo(activeMutator_);

            // Камикадзе или мутатор ПИРО-ШТОРМ запускают взрывную волну по соседним курам!
            if (killedType == E_KAMIKAZE || mut.volatileDeaths) {
                float blastR = (killedType == E_KAMIKAZE) ? 6.0f : 4.2f;
                float blastD = (killedType == E_KAMIKAZE) ? 115.0f : 55.0f;
                CreateShockwave(deathPos + Vector3(0, 0.5f, 0), nullptr, 0.62f);
                if (barrelBoomSound_ && killedType == E_KAMIKAZE) PlaySfx3D(deathPos, barrelBoomSound_, 0.88f);
                for (unsigned oi = 0; oi < (unsigned)enemies_.Size(); ++oi) {
                    if (!enemies_[oi].alive_ || !enemies_[oi].node_) continue;
                    float dd = (enemies_[oi].node_->GetPosition() - deathPos).Length();
                    if (dd < blastR) DamageEnemy(enemies_[oi], blastD * (1.0f - dd / blastR), false,
                                                 enemies_[oi].node_->GetPosition() - deathPos);
                }
            }

            int baseCred = (killedType == E_BOSS) ? 120 : (killedType == E_DRONE || killedType == E_KAMIKAZE ? 35 : 22);
            int creditGain = (int)lroundf((float)baseCred * mut.creditMul);
            credits_ += creditGain;
            orbitalCharge_ = Cyber::AddOrbitalCharge(orbitalCharge_, killedType == E_BOSS, isHeadshot);

            // Бонус за убийство в воздухе с джамп-платформы!
            if (!onGround_ && airborneFromPad_) {
                player_.score_ += 100;
                credits_ += 20;
                PushKillFeed("^ АЭРО-ФРАГ С ДЖАМП-ПАДА! +100");
                UnlockAchievement(3, "НЕБЕСНЫЙ ПЕТУХ (убийство в полёте с джамп-пада)");
            }

            AddScoreWithCombo(scoreVal);
            player_.kills_++;
            if (player_.kills_ == 1) UnlockAchievement(0, "ПЕРВОЕ ПЕРО (первая цель уничтожена)");
            if (killedType == E_BOSS) {
                slowMoTimer_ = Max(slowMoTimer_, 0.38f);
                UnlockAchievement(6, "УБИЙЦА МЕГА-ИНДЮКА (одолеть босса арены)");
            }

            // Система быстрых серий (Multi-Kill Announcer)
            multiKillCount_ = (multiKillTimer_ > 0.0f) ? (multiKillCount_ + 1) : 1;
            multiKillTimer_ = 3.2f;
            if (multiKillCount_ == 2)      PushKillFeed("◆ ДВОЙНОЙ ФРАГ!");
            else if (multiKillCount_ == 3) PushKillFeed("◆◆ ТРОЙНОЙ ШАШЛЫК!");
            else if (multiKillCount_ == 4) PushKillFeed("[!] УЛЬТРА-ОЩИП x4!");
            else if (multiKillCount_ >= 5) {
                PushKillFeed("[X] КУРИНЫЙ АПОКАЛИПСИС x" + String(multiKillCount_) + "!");
                slowMoTimer_ = Max(slowMoTimer_, 0.30f);
            }

            UpdateScoreDisplay();
            ShowMessage((killedType == E_BOSS ? "БОСС-ИНДЮК ПАЛ! +" : "КУРИЦА ОЩИПАНА! +") +
                        String(scoreVal) + " (+" + String(creditGain) + "¤)" +
                        (comboCount_ > 1 ? (" [COMBO x" + String(comboCount_) + "]") : ""));
            PushKillFeed((killedType == E_BOSS ? "ИНДЮК ПАЛ +" : "курица ощипана +") +
                         String(scoreVal) +
                         (comboCount_ > 1 ? ("  x" + String(comboCount_)) : ""));
        }
    }

    // =========================================================================
    // ЧАСТИЦЫ: перья, осколки и искры
    // =========================================================================

    // Взрыв перьев: 12 плоских «пёрышек» на лёгкой физике осколков (UpdateDebrisLite).
    void CreateFeatherBurst(const Vector3& pos, EnemyType type) {
        Material* mat = featherMat_ ? featherMat_.Get() : fallbackMat_;
        for (int i = 0; i < 12; ++i) {
            Node* f = scene_->CreateChild("Feather", LOCAL);
            f->SetPosition(pos + Vector3(0, 0.9f, 0));
            f->SetScale(Vector3(0.05f, 0.02f, 0.20f));   // тонкое плоское пёрышко
            StaticModel* sm = f->CreateComponent<StaticModel>();
            sm->SetModel(boxModel_);
            switch (type) { // перья в цвет породы
                case E_CHARGER:  sm->SetMaterial(chickBrown_    ? chickBrown_.Get()    : mat); break;
                case E_SHOOTER:  sm->SetMaterial(chickBlack_    ? chickBlack_.Get()    : mat); break;
                case E_BOSS:     sm->SetMaterial(chickBoss_     ? chickBoss_.Get()     : mat); break;
                case E_KAMIKAZE: sm->SetMaterial(chickKamikaze_ ? chickKamikaze_.Get() : mat); break;
                case E_DRONE:    sm->SetMaterial(chickDrone_    ? chickDrone_.Get()    : mat); break;
                default:         sm->SetMaterial(mat); break;
            }
            sm->SetCastShadows(false);
            float a = (float)(RandMod(628)) / 100.0f;
            float up = 2.0f + (float)(RandMod(35)) / 10.0f;
            DebrisData d;
            d.node_ = f;
            d.pos_ = pos + Vector3(0, 0.9f, 0);
            d.vel_ = Vector3(cosf(a) * 2.6f, up, sinf(a) * 2.6f);
            d.spin_ = Vector3((float)(RandMod(600) - 300), (float)(RandMod(600) - 300),
                              (float)(RandMod(600) - 300)) * 0.03f;
            d.ttl_ = 3.5f;
            AddDebris(d);
        }
    }

    void CreateDebrisBurst(const Vector3& pos) {
        // Lite-осколки: интеграция положения/скорости в UpdateDebrisLite, без Bullet
        for (int i = 0; i < 8; ++i) {
            Node* frag = scene_->CreateChild("Frag", LOCAL);
            frag->SetPosition(pos);
            frag->SetScale(Vector3(0.08f, 0.08f, 0.08f));
            StaticModel* sm = frag->CreateComponent<StaticModel>();
            sm->SetModel(boxModel_);
            sm->SetMaterial(robotBodyMat_ ? robotBodyMat_.Get() : metalMaterial_);
            sm->SetCastShadows(false);
            float a = (float)(RandMod(628)) / 100.0f;
            float up = 3.0f + (float)(RandMod(40)) / 10.0f;
            DebrisData d;
            d.node_ = frag;
            d.pos_ = pos;
            d.vel_ = Vector3(cosf(a) * 4.0f, up, sinf(a) * 4.0f);
            d.spin_ = Vector3((float)(RandMod(400) - 200), (float)(RandMod(400) - 200), (float)(RandMod(400) - 200)) * 0.02f;
            d.ttl_ = 4.0f;
            AddDebris(d);
        }

        if (haveParticles_ && sparkEffect_) {
            Node* sparks = scene_->CreateChild("DebrisSparks");
            sparks->SetPosition(pos);
            ParticleEmitter* pe = sparks->CreateComponent<ParticleEmitter>();
            pe->SetEffect(sparkEffect_);
            pe->SetNumParticles(200);
            pe->SetEmitting(true);
            QueuePendingRemove(sparks, 1.5f);
        }
    }

    void CreateHitSpark(const Vector3& pos) {
        if (!haveParticles_ || !sparkEffect_) return;
        Node* sparkNode = scene_->CreateChild("HitSpark");
        sparkNode->SetPosition(pos);
        ParticleEmitter* emitter = sparkNode->CreateComponent<ParticleEmitter>();
        emitter->SetEffect(sparkEffect_);
        emitter->SetNumParticles(100);
        emitter->SetEmitting(true);
        QueuePendingRemove(sparkNode, 1.0f);
    }

    // =========================================================================
    // КОМБО / ОЧКИ
    // =========================================================================

    void AddScoreWithCombo(int base) {
        comboCount_++;
        comboTimer_ = 4.0f;
        bestCombo_ = Max(bestCombo_, comboCount_);
        int gained = (int)(base * (1.0f + 0.5f * (float)(comboCount_ - 1)));
        player_.score_ += gained;
        // Рекорд обновляем в памяти; на диск пишем только в GAME OVER/настройках.
        // Раньше settings.ini перезаписывался на КАЖДОМ убийстве (I/O в игровом цикле).
        if (player_.score_ > highScore_) highScore_ = player_.score_;
    }

    // =========================================================================
    // НАТИВНОЕ 3D 4K VIP-КАЗИНО [J]: «ЗОЛОТАЯ РУЛЕТКА» + «КИБЕР-СЛОТЫ 777» (100% РОФЛ)
    // =========================================================================

    Casino::RouletteRound rouletteRound_;
    SharedPtr<BorderImage> bettingLayout_;
    SharedPtr<BorderImage> bettingCells_[49], bettingUndo_, bettingClear_, bettingAdd_;
    SharedPtr<Text> bettingSummary_, bettingLabels_[49];
    SharedPtr<BorderImage> bettingChips_[49][3];
    SharedPtr<Text> bettingChipAmounts_[49];
    Color bettingBaseColors_[49];
    bool winningBetZones_[49] = {};
    // 2D-поле ставок по умолчанию СКРЫТО: игрок ставит кликом по 3D-столу.
    // Раньше панель занимала центр экрана и закрывала сам стол — отсюда
    // «табличка закрывает геймплей». F — показать/скрыть.
    bool bettingLayoutVisible_ = false;

    struct CasinoFlight {
        SharedPtr<BorderImage> sprite;
        Vector2 from, to;
        CasinoAnimation::Timeline clock;
        bool active = false;
    };
    CasinoFlight casinoFlights_[24];
    unsigned casinoFlightCursor_ = 0;
    SharedPtr<Text> casinoOutcomeText_;
    CasinoAnimation::Timeline casinoOutcomeClock_;

    // ── Фазовая анимация слота (см. src/CasinoAnim2.h) ──────────────────────
    // Игрок должен понимать, что происходит, без чтения мелкого текста:
    // anticipation → spinning → стопы по одному → near-miss → выигрыш → счётчик.
    int   casinoSlotPhase_ = CasinoAnim2::PH_IDLE;
    float casinoSlotPhaseT_ = 0.0f;      // время внутри фазы
    float casinoSlotTotalT_ = 0.0f;      // время с начала спина
    int   casinoShownSymbols_[3] = { -1, -1, -1 };  // что реально видно в окне
    bool  casinoNearMiss_ = false;
    int   casinoMatchMask_ = 0;          // 1=два совпали, 3=тройка
    float casinoLineFlash_ = 0.0f;       // 0..1 вспышка выигрышной линии
    float casinoCountT_ = 0.0f;          // прогресс счётчика выигрыша
    int   casinoCountShown_ = -2147483647;
    SharedPtr<Text> casinoSlotPayTable_;          // постоянная таблица выплат 777
    bool  casinoMatchReel_[3] = { false, false, false };  // какие барабаны совпали
    SharedPtr<Node> casinoWinLineNode_;           // золотая линия через окно
    SharedPtr<Material> casinoWinLineMat_;
    SharedPtr<Node> casinoDrumWinGlow_[3];        // нимб над совпавшим барабаном
    SharedPtr<Material> casinoDrumWinGlowMat_[3];
    int casinoOutcome_ = 0, casinoOutcomeNet_ = 0, casinoOutcomeShown_ = -2147483647;
    bool casinoOutcomeActive_ = false, casinoOutcomeJackpot_ = false;
    struct CardMotion {
        WeakPtr<Node> node;
        Vector3 target;
        CasinoAnimation::Timeline clock;
        float delay = 0;
        bool flip = false;
    };
    Vector<CardMotion> casinoCardMotions_;
    int shownPlayerCards_ = 0, shownDealerCards_ = 0;
    bool shownDealerHidden_ = false;

    Vector2 CasinoUIPosition(UIElement* element) {
        if (!element) return Vector2::ZERO;
        const auto p = element->GetScreenPosition();
        return Vector2(float(p.x_ + element->GetWidth()/2), float(p.y_ + element->GetHeight()/2));
    }

    void FlyCasinoChip(const Vector2& from, const Vector2& to, bool win) {
        auto& f = casinoFlights_[casinoFlightCursor_++ % 24];
        if (!f.sprite) return;
        f.from = from; f.to = to; f.active = true; f.clock.Reset(win ? 0.65 : 0.45);
        f.sprite->SetImageRect(IntRect(win ? 256 : 64, 0, win ? 320 : 128, 64));
        f.sprite->SetOpacity(1.0f); f.sprite->SetVisible(true);
        f.sprite->SetPosition((int)from.x_-S(14), (int)from.y_-S(14));
    }

    // Кто с кем совпал. Нужно, чтобы подсветить РОВНО выигравшие барабаны,
    // а не все три подряд: игрок должен видеть источник выигрыша.
    void ComputeSlotMatch(int a, int b, int c) {
        const bool ab = (a == b), ac = (a == c), bc = (b == c);
        casinoMatchReel_[0] = (ab && ac) || ab || ac;
        casinoMatchReel_[1] = (ab && ac) || ab || bc;
        casinoMatchReel_[2] = (ab && ac) || ac || bc;
        if (!(ab || ac || bc)) { casinoMatchReel_[0] = casinoMatchReel_[1] = casinoMatchReel_[2] = false; }
    }

    void CasinoOutcome(int stake, int payout, bool jackpot = false) {
        casinoOutcome_ = CasinoAnimation::Outcome(stake, payout);
        casinoOutcomeNet_ = payout-stake; casinoOutcomeShown_ = -2147483647;
        casinoOutcomeJackpot_ = jackpot && casinoOutcome_ > 0;
        casinoOutcomeClock_.Reset(casinoOutcomeJackpot_ ? 2.8 : 1.8);
        casinoOutcomeActive_ = true;
        // Любой исход (слот/рулетка/блекджек) идёт через фазу REVEAL → COUNTUP:
        // сначала «что выпало», потом тикающая сумма. Читается одинаково везде.
        casinoSlotPhase_ = CasinoAnim2::PH_REVEAL;
        casinoSlotPhaseT_ = 0.0f;
        casinoCountT_ = 0.0f;
        casinoCountShown_ = -2147483647;
        if (casinoOutcomeText_) {
            casinoOutcomeText_->SetVisible(true);
            casinoOutcomeText_->SetColor(casinoOutcome_ > 0 ? Color(0.6f,0.95f,0.7f) :
                casinoOutcome_ < 0 ? Color(0.95f,0.48f,0.43f) : Color(0.8f,0.85f,0.9f));
        }
        const auto start = CasinoUIPosition(casinoWheelText_);
        const auto end = CasinoUIPosition(casinoBalanceText_);
        const int count = casinoOutcomeJackpot_ ? 24 : (casinoOutcome_ > 0 ? 10 : 5);
        for (int i=0; i<count; ++i)
            FlyCasinoChip(start + Vector2(float((i%6-3)*S(15)), float((i/6)*S(12))),
                casinoOutcome_ >= 0 ? end : start+Vector2(float((i-2)*S(22)), -float(S(90))), casinoOutcome_ >= 0);
    }

    void UpdateCasinoAnimations(float dt) {
        for (int z=0; z<49; ++z) if (bettingCells_[z]) {
            float glow = casinoOutcomeActive_ && winningBetZones_[z] ?
                (0.3f + 0.15f*sinf(casinoOutcomeClock_.Progress()*12.56637f))*(1-casinoOutcomeClock_.Progress()) : 0.0f;
            // Паритет с 3D-столом: та же клетка вспыхивает в 2D-панели,
            // когда на стол приземляется фишка. Раньше 2D и 3D жили
            // отдельными жизнями, и связь «ставка → клетка» терялась.
            const float pulse = casinoTableCellPulse_[z];
            if (pulse > glow) glow = pulse * 0.55f;
            bettingCells_[z]->SetColor(bettingBaseColors_[z].Lerp(Color(0.85f,0.68f,0.27f),glow));
        }
        for (auto& f : casinoFlights_) {
            if (!f.active || !f.sprite) continue;
            f.clock.Step(dt);
            const float t = f.clock.Progress(), e = CasinoAnimation::Ease(t);
            Vector2 p = f.from + (f.to-f.from)*e;
            p.y_ -= sinf(t*3.14159265f)*S(65);
            f.sprite->SetPosition((int)p.x_-S(14), (int)p.y_-S(14));
            f.sprite->SetOpacity(Min(1.0f, (1-t)*5));
            if (f.clock.Done()) { f.active=false; f.sprite->SetVisible(false); }
        }
        for (unsigned i=casinoCardMotions_.Size(); i-- > 0;) {
            auto& m = casinoCardMotions_[i];
            if (!m.node) { casinoCardMotions_.Erase(i); continue; }
            m.clock.Step(dt);
            float t = Clamp((float(m.clock.elapsed)-m.delay)/0.45f, 0.0f, 1.0f);
            const float e = CasinoAnimation::Ease(t);
            m.node->SetPosition((m.flip ? m.target : Vector3(3.65f, 1.12f, 0.6f).Lerp(m.target,e))+Vector3(0,sinf(t*3.14159265f)*0.12f,0));
            if (m.flip) {
                m.node->SetRotation(Quaternion(180.0f*(1-e),0,0));
                if (Node* face = m.node->GetChild("TableLabel")) face->SetEnabled(t >= 0.5f);
            }
            if (m.clock.Done()) { m.node->SetPosition(m.target); m.node->SetRotation(Quaternion::IDENTITY); casinoCardMotions_.Erase(i); }
        }
        // Счётчик выигрыша: цифры «догоняют» результат по ease-out кривой.
        // Раньше сумма появлялась одним скачком и её никто не успевал прочитать.
        if (casinoSlotPhase_ == CasinoAnim2::PH_REVEAL || casinoSlotPhase_ == CasinoAnim2::PH_COUNTUP) {
            const float dur = casinoOutcomeJackpot_ ? CasinoAnim2::Timing::kCountUpJackpot
                                                    : CasinoAnim2::Timing::kCountUpWin;
            casinoCountT_ = Min(1.0f, casinoCountT_ + dt / Max(0.05f, dur));
            if (casinoSlotPhase_ == CasinoAnim2::PH_REVEAL &&
                casinoSlotPhaseT_ >= CasinoAnim2::Timing::kReveal) {
                casinoSlotPhase_ = CasinoAnim2::PH_COUNTUP;
                casinoSlotPhaseT_ = 0.0f;
            }
            const int shown = CasinoAnim2::CountUpValue(casinoOutcomeNet_, casinoCountT_);
            if (shown != casinoCountShown_) {
                casinoCountShown_ = shown;
                if (casinoOutcomeText_) {
                    String head = casinoOutcomeJackpot_ ? "ДЖЕКПОТ!" :
                                  casinoOutcome_ > 0 ? "ВЫИГРЫШ" :
                                  casinoOutcome_ < 0 ? "ПРОИГРЫШ" : "ВОЗВРАТ";
                    casinoOutcomeText_->SetText(head + "\n" + (shown > 0 ? "+" : "") + String(shown) + " ¤");
                }
                PlayCasinoSound(casinoChipSound_, 0.35f);   // тикающий щелчок счётчика
            }
            // Держим итог на экране kRevealHold после конца отсчёта, затем убираем.
            if (casinoCountT_ >= 1.0f && casinoSlotPhase_ == CasinoAnim2::PH_COUNTUP &&
                casinoSlotPhaseT_ >= dur + CasinoAnim2::Timing::kRevealHold) {
                casinoSlotPhase_ = CasinoAnim2::PH_IDLE;
                casinoSlotPhaseT_ = 0.0f;
                casinoOutcomeActive_ = false;
                casinoOutcomeClock_.Reset(0.0f);
                if (casinoOutcomeText_) casinoOutcomeText_->SetVisible(false);
            }
        }

        const bool countUpOwns = (casinoSlotPhase_ == CasinoAnim2::PH_REVEAL ||
                                  casinoSlotPhase_ == CasinoAnim2::PH_COUNTUP);
        if (casinoOutcomeActive_ && casinoOutcomeText_ && !countUpOwns) {
            casinoOutcomeClock_.Step(dt);
            const float t = casinoOutcomeClock_.Progress();
            int display = (int)(casinoOutcomeNet_*CasinoAnimation::Ease(Min(1.0f,t*3)));
            if (display != casinoOutcomeShown_) {
                casinoOutcomeShown_ = display;
                casinoOutcomeText_->SetText(String(casinoOutcomeJackpot_ ? "ДЖЕКПОТ" : casinoOutcome_ > 0 ? "ПОБЕДА" : casinoOutcome_ < 0 ? "ПРОИГРЫШ" : "ВОЗВРАТ") +
                    "\n" + (display > 0 ? "+" : "") + String(display) + " ¤");
            }
            casinoOutcomeText_->SetPosition(0,S(112)-int(sinf(Min(1.0f,t*4)*3.14159265f)*S(12)));
            casinoOutcomeText_->SetOpacity(Min(1.0f,(1-t)*5));
            if (casinoOutcomeClock_.Done()) { casinoOutcomeActive_=false; casinoOutcomeText_->SetVisible(false); }
        }
    }

    // ── Бросок фишки на 3D-стол ─────────────────────────────────────────────
    // Крупье «кидает» фишку: она летит из-за стола по дуге, крутится и
    // приземляется на свою клетку. Это та анимация, которая отличает
    // казино от таблицы: без неё ставка происходит «в никуда».
    Vector3 TableZoneWorldPos(int zone) const {
        // Раскладка — ОДНА на весь проект (CasinoTable.h): 3D-клетки, клик и
        // бросок фишки не могут разъехаться, как было с двумя копиями.
        const CasinoTable::Point c = CasinoTable::ZoneCenter(zone);
        return Vector3(c.x, CasinoTable::ZoneChipY(zone), c.z);
    }

    void ThrowCasinoChip3D(const Casino::Bet& bet) {
        if (casinoFlyingChips_.Empty()) return;
        // Находим зону, на которую сделана ставка, — туда и летит фишка.
        int zone = -1;
        for (int z = 0; z < 49; ++z) {
            const auto target = Casino::BetForTableZone(z, 1);
            if (target.type == bet.type && (bet.type < Casino::BET_NUMBER || target.number == bet.number)) {
                zone = z;
                break;
            }
        }
        if (zone < 0) return;
        // Вспышка на клетке: игрок видит, куда именно легла фишка, даже если
        // смотрит на колесо, а не на стол.
        if (zone < 49) {
            casinoTableCellPulse_[zone] = 1.0f;
            // Стопка на клетке появляется, когда фишка ДОЛЕТИТ, а не в момент
            // клика: иначе фишка «телепортируется» и бросок не читается.
            casinoTableCellDelay_[zone] = 0.42f;
        }

        // Ищем свободную фишку в пуле (их 12 — больше на столе не нужно).
        for (unsigned i = 0; i < (unsigned)casinoFlyingChips_.Size(); ++i) {
            if (i >= (unsigned)casinoFlyingChipState_.Size()) break;
            FlyingChip& fc = casinoFlyingChipState_[i];
            if (fc.active_) continue;
            fc.active_ = true;
            fc.t_ = 0.0f;
            // Кидаем от крупье — он за столом у дилера (+X), рядом с
            // колесом, чуть выше сукна. Настоящий крупье кидает фишку
            // от себя, а не «из воздуха» посреди стола.
            fc.from_ = Vector3(CasinoTable::kWheelX - 0.55f, 1.22f,
                               CasinoTable::kWheelZ + 0.62f);
            fc.to_ = TableZoneWorldPos(zone);
            fc.spinDeg_ = 0.0f;
            if (casinoFlyingChips_[i]) {
                casinoFlyingChips_[i]->SetEnabled(true);
                casinoFlyingChips_[i]->SetPosition(fc.from_);
            }
            return;
        }
    }

    // Сколько фишек стоит на каждой клетке — по реальным ставкам раунда.
    void RebuildTableChipCounts() {
        for (int z = 0; z < 49; ++z) casinoTableChipCount_[z] = 0;
        const auto& chips = rouletteRound_.chips;
        for (const auto& bet : chips) {
            // Ставка «на число» садится точно на свою клетку, внешние — на
            // свою общую. Складываем суммы, как настоящий крупье.
            for (int z = 0; z < 49; ++z) {
                const auto t = Casino::BetForTableZone(z, 1);
                if (t.type == bet.type && (bet.type < Casino::BET_NUMBER || t.number == bet.number)) {
                    casinoTableChipCount_[z] += bet.amount;
                    break;
                }
            }
        }
    }

    // Выплата: фишки летят с банка крупье на выигравшие клетки.
    void ThrowPayoutChips3D() {
        int thrown = 0;
        for (int z = 0; z < 49 && thrown < 8; ++z) {
            if (!winningBetZones_[z]) continue;
            // На каждую выигравшую клетку — до двух фишек, веером.
            const int n = Min(2, 1 + casinoLastPayout_ / 500);
            for (int k = 0; k < n && thrown < 8; ++k) {
                for (unsigned i = 0; i < (unsigned)casinoFlyingChips_.Size(); ++i) {
                    FlyingChip& fc = casinoFlyingChipState_[i];
                    if (fc.active_) continue;
                    Node* node = casinoFlyingChips_[i];
                    if (!node) continue;
                    fc.active_ = true;
                    fc.t_ = -0.10f * (float)(thrown % 4);   // веером, а не залпом
                    // Банк крупье — на его стороне стола, у подиума колеса.
                    fc.from_ = Vector3(CasinoTable::kWheelX - 0.75f, 1.20f,
                                       CasinoTable::kWheelZ + 0.30f);
                    const CasinoTable::Point c = CasinoTable::ZoneCenter(z);
                    fc.to_ = Vector3(c.x + 0.02f * (float)(k - 1),
                                     CasinoTable::ZoneChipY(z) + 0.02f * (float)k,
                                     c.z + 0.02f * (float)k);
                    fc.spinDeg_ = (float)(RandMod(360));
                    node->SetEnabled(true);
                    node->SetPosition(fc.from_);
                    ++thrown;
                    break;
                }
            }
        }
    }

    // Крупье сгребает фишки в банк после раунда: фишка приподнимается,
    // сжимается и гаснет. Без этого стол «залипал» с прошлой ставкой.
    void ClearCasinoTableChips() {
        for (int z = 0; z < 49; ++z) {
            casinoTableChipCount_[z] = 0;
            casinoTableCellDelay_[z] = 0.0f;
            casinoTableCellPulse_[z] = 0.0f;
        }
        for (unsigned i = 0; i < (unsigned)casinoTableChips_.Size(); ++i) {
            Node* n = casinoTableChips_[i];
            if (!n) continue;
            if (n->IsEnabled()) n->SetEnabled(false);
            const CasinoTable::Point c = CasinoTable::ZoneCenter((int)i);
            n->SetPosition(Vector3(c.x, CasinoTable::kChipY, c.z));
            n->SetScale(Vector3::ONE);
        }
        for (unsigned i = 0; i < (unsigned)casinoFlyingChips_.Size(); ++i) {
            if (i < (unsigned)casinoFlyingChipState_.Size())
                casinoFlyingChipState_[i].active_ = false;
            if (casinoFlyingChips_[i] && casinoFlyingChips_[i]->IsEnabled())
                casinoFlyingChips_[i]->SetEnabled(false);
        }
        casinoSweepT_ = 1.0f;
    }

    void UpdateChipSweep(float dt) {
        if (casinoSweepT_ >= 1.0f) return;
        casinoSweepT_ = Min(1.0f, casinoSweepT_ + dt / 0.55f);
        const float e = CasinoAnimation::Ease(casinoSweepT_);
        for (int z = 0; z < 49 && z < (int)casinoTableChips_.Size(); ++z) {
            Node* n = casinoTableChips_[z];
            if (!n || !n->IsEnabled()) continue;
            const CasinoTable::Point c = CasinoTable::ZoneCenter(z);
            // Фишка уезжает к банку крупье (сторона дилера, +X) и чуть вверх.
            const float bankX = CasinoTable::kWheelX - 0.75f;
            const float bankZ = CasinoTable::kWheelZ + 0.30f;
            n->SetPosition(Vector3(c.x + (bankX - c.x) * e * 0.35f,
                                   CasinoTable::kChipY + 0.22f * e,
                                   c.z + (bankZ - c.z) * e * 0.35f));
            const float sc = 1.0f - 0.75f * e;
            n->SetScale(Vector3(sc, sc, sc));
            if (casinoSweepT_ >= 1.0f) n->SetEnabled(false);
        }
    }

    void UpdateTableChips(float dt) {
        if (casinoTableChips_.Empty()) return;
        // Пока крупье сгребает фишки в банк, позиции держит UpdateChipSweep.
        // Иначе они каждый кадр «прыгали» бы обратно на клетки.
        if (casinoSweepT_ < 1.0f) return;
        for (int z = 0; z < 49; ++z) {
            if (casinoTableCellPulse_[z] > 0.0f)
                casinoTableCellPulse_[z] = Max(0.0f, casinoTableCellPulse_[z] - dt * 1.6f);
        }
        for (int z = 0; z < 49 && z < (int)casinoTableChips_.Size(); ++z) {
            Node* n = casinoTableChips_[z];
            if (!n) continue;
            if (casinoTableCellDelay_[z] > 0.0f) {
                casinoTableCellDelay_[z] = Max(0.0f, casinoTableCellDelay_[z] - dt);
                if (casinoTableCellDelay_[z] > 0.0f) {
                    if (n->IsEnabled()) n->SetEnabled(false);
                    continue;
                }
            }
            const int amount = casinoTableChipCount_[z];
            if (amount <= 0) { if (n->IsEnabled()) n->SetEnabled(false); continue; }
            // Высота стопки растёт с суммой: 1 фишка на каждые 25, но не
            // выше пяти, чтобы стопки не протыкали камеру.
            const int discs = Clamp(amount / 25 + 1, 1, 5);
            if (!n->IsEnabled()) n->SetEnabled(true);
            // Лёгкое «дыхание» — стол живой, но не мигает. Сразу после
            // ставки фишка «подпрыгивает» и возвращается.
            const float pulse = casinoTableCellPulse_[z];
            const float breathe = 1.0f + 0.06f * sinf(timeAcc_ * 2.2f + (float)z)
                                + pulse * 0.35f;
            // Стопка: каждый «диск» — 0.024 м по высоте, поэтому масштаб по Y
            // даёт высоту стопки, а не растягивает саму фишку.
            n->SetScale(Vector3(1.0f, (float)discs * breathe, 1.0f));
            const CasinoTable::Point c = CasinoTable::ZoneCenter(z);
            n->SetPosition(Vector3(c.x, CasinoTable::kChipY, c.z));
        }
    }

    void UpdateFlyingChips(float dt) {
        if (casinoFlyingChipState_.Empty()) return;
        for (unsigned i = 0; i < (unsigned)casinoFlyingChipState_.Size() &&
                             i < (unsigned)casinoFlyingChips_.Size(); ++i) {
            FlyingChip& fc = casinoFlyingChipState_[i];
            Node* n = casinoFlyingChips_[i];
            if (!fc.active_ || !n) continue;
            fc.t_ += dt;
            // Отрицательный t_ — это пауза перед броском (веер выплат).
            // В паузе фишка не видна, иначе она висела бы в воздухе.
            if (fc.t_ < 0.0f) { if (n->IsEnabled()) n->SetEnabled(false); continue; }
            const float T = 0.42f;                    // длительность полёта
            const float u = Clamp(fc.t_ / T, 0.0f, 1.0f);
            // Дуга: по X/Z линейно, по Y — парабола. Фишка «подлетает» и
            // падает, а не скользит по столу.
            Vector3 p = fc.from_.Lerp(fc.to_, u);
            p.y_ += 0.42f * sinf(u * 3.14159265f);
            n->SetPosition(p);
            // Вращение вокруг вертикали: фишка должна «довернуться» на месте.
            fc.spinDeg_ += dt * 720.0f;
            n->SetRotation(Quaternion(0.0f, fc.spinDeg_, 0.0f));
            if (u >= 1.0f) {
                fc.active_ = false;
                // Не оставляем летящую фишку лежать поверх стопки: стопку
                // рисует депозитный узел клетки, иначе они z-файтятся.
                n->SetPosition(Vector3(fc.to_.x_, fc.to_.y_, fc.to_.z_));
                n->SetRotation(Quaternion(0.0f, fc.spinDeg_ - fmodf(fc.spinDeg_, 360.0f), 0.0f));
                n->SetEnabled(false);
            }
        }
    }

    void AddRouletteChip(const Casino::Bet& bet) {
        if (casinoSlotsMode_ || blackjackMode_ || casinoSpinTimer_ > 0.0f || casinoCineHold_) return;
        // Внешние ставки и отмену обновляют стол через UpdateCasinoVisuals.
        if (!rouletteRound_.Add(bet, casinoBalance_)) {
            PlayEmptyClickSound();
            if (casinoResultText_) casinoResultText_->SetText("Недостаточно фишек или лимит стола");
        }
        else {
            PlayCasinoSound(casinoChipSound_, 0.65f);
            // Бросок фишки на НАСТОЯЩИЙ 3D-стол — параллельно с 2D-иконкой.
            // Раньше фишка появлялась только в 2D-панели, а на столе ничего
            // не происходило: отсюда «на 3D столе это не фишки».
            ThrowCasinoChip3D(bet);
            for (int z=0; z<49; ++z) {
                auto target = Casino::BetForTableZone(z, 1);
                if (target.type == bet.type && (bet.type < Casino::BET_NUMBER || target.number == bet.number) && bettingLayout_ && bettingLayout_->IsVisible()) {
                    FlyCasinoChip(CasinoUIPosition(casinoChipButton_), CasinoUIPosition(bettingCells_[z]), true); break;
                }
            }
        }
        UpdateCasinoVisuals();
    }

    void CreateBettingLayout() {
        const int width = Min(GetSubsystem<Graphics>()->GetWidth() - S(32), S(1060));
        bettingLayout_ = casinoPanel_->CreateChild<BorderImage>();
        // Поле ставок — компактная накладка СБОКУ, а не в центре: игрок
        // ставит кликом по 3D-столу, а панель нужна для точных ставок.
        bettingLayout_->SetPosition((GetSubsystem<Graphics>()->GetWidth()-width)/2, S(70));
        bettingLayout_->SetSize(width, S(268));
        bettingLayout_->SetColor(Color(0.025f, 0.14f, 0.095f, 0.98f));
        bettingSummary_ = bettingLayout_->CreateChild<Text>();
        bettingSummary_->SetFont(font_, SF(14));
        bettingSummary_->SetPosition(S(10), S(8));
        const int cw = (width - S(28)) / 14, ch = S(30), top = S(38);
        auto cell = [&](int x, int y, int w, int h, const String& label, Color color, SharedPtr<Text>* out) {
            auto* bg = bettingLayout_->CreateChild<BorderImage>();
            bg->SetPosition(x, y); bg->SetSize(w - S(2), h - S(2)); bg->SetColor(color);
            auto* t = bg->CreateChild<Text>(); t->SetFont(font_, SF(12));
            t->SetAlignment(HA_CENTER, VA_CENTER); t->SetTextAlignment(HA_CENTER); t->SetText(label);
            if (out) *out = t;
            return bg;
        };
        // Раскладка 2D-поля ПОВТОРЯЕТ раскладку стола (CasinoTable.h):
        // 12 столбцов по 3 числа, зеро у дилера, внешние полосы — к игроку.
        // Раньше панель рисовала свою сетку 3 x 12, и клетка «1» оказывалась
        // в другом месте, чем на сукне.
        for (int z = 0; z < 49; ++z) {
            int x=0, y=0, w=1, h=1;
            // Ось панели: столбец 0 — дилер (1-2-3 и зеро), 13 — игрок.
            if (z == 0) {
                x = 0; y = 1; h = 3;                      // зеро у дилера
            } else if (z <= 36) {
                const int i = z - 1;
                x = 1 + (i / 3);                          // 1-3 → 1 ... 34-36 → 12
                y = 1 + (i % 3);                          // ряд поперёк
            } else if (z <= 42) {
                const int i = z - 37;                     // пары у игрока
                x = 13; y = 1 + i;                        // 6 клеток в столбик
            } else if (z <= 45) {
                x = 13; y = 1 + (z - 43); w = 1;          // три дюжины
            } else {
                x = 13; y = 1 + (z - 46); w = 1;          // три колонки
            }
            // Панель компактная: 14 столбцов x 7 строк, чтобы 49 клеток
            // читались и не растягивали накладку на пол-экрана.
            x = Clamp(x, 0, 13);
            y = Clamp(y, 0, 6);
            Color c(0.035f,0.22f,0.14f);
            if ((z > 0 && z <= 36) || z == 37 || z == 38)
                c = (Casino::IsRed(z) && z <= 36) || z == 37 ? Color(0.48f,0.045f,0.055f) : Color(0.035f,0.04f,0.04f);
            bettingBaseColors_[z] = c;
            bettingCells_[z] = cell(S(14)+x*cw, top+y*ch, w*cw, h*ch,
                Casino::GetTableZones()[z].label, c, &bettingLabels_[z]);
            bettingLabels_[z]->SetAlignment(HA_LEFT, VA_CENTER);
            bettingLabels_[z]->SetPosition(S(4), 0);
            auto* atlas = GetSubsystem<ResourceCache>()->GetResource<Texture2D>("Textures/UI/CasinoChips.png");
            for (int layer=0; layer<3; ++layer) {
                auto* chip = bettingCells_[z]->CreateChild<BorderImage>();
                chip->SetTexture(atlas);
                chip->SetImageRect(IntRect(0, 0, 64, 64));
                chip->SetSize(S(36), S(36));
                chip->SetPosition(bettingCells_[z]->GetWidth()-S(39), (bettingCells_[z]->GetHeight()-S(36))/2 + S(2-layer*2));
                chip->SetVisible(false);
                bettingChips_[z][layer] = chip;
            }
            auto* amount = bettingChips_[z][2]->CreateChild<Text>();
            amount->SetFont(font_, SF(9));
            amount->SetAlignment(HA_CENTER, VA_CENTER);
            bettingChipAmounts_[z] = amount;
        }
        bettingAdd_ = cell(S(14), top+7*ch+S(6), cw*7, S(34), "Поставить", Color(0.2f,0.3f,0.23f), nullptr);
        bettingUndo_ = cell(S(14)+cw*7, top+7*ch+S(6), cw*3, S(34), "Отмена", Color(0.2f,0.25f,0.24f), nullptr);
        bettingClear_ = cell(S(14)+cw*10, top+7*ch+S(6), cw*4, S(34), "Очистить", Color(0.3f,0.18f,0.16f), nullptr);
    }

    void ResetCasinoUIPointers() {
        for (auto& f : casinoFlights_) { f.sprite = nullptr; f.active=false; }
        casinoOutcomeText_ = nullptr; casinoOutcomeActive_ = false;
        casinoSlotPayTable_ = nullptr;
        bettingLayout_ = nullptr; bettingSummary_ = nullptr;
        bettingUndo_ = nullptr; bettingClear_ = nullptr; bettingAdd_ = nullptr;
        for (int i=0; i<49; ++i) {
            bettingCells_[i] = nullptr; bettingLabels_[i] = nullptr; bettingChipAmounts_[i] = nullptr;
            for (auto& chip : bettingChips_[i]) chip = nullptr;
        }
        casinoPanel_ = nullptr;
        casinoDisclaimerBox_ = nullptr;
        casinoWheelCard_ = nullptr;
        casinoSpinButton_ = nullptr;
        casinoBetButton_ = nullptr;
        casinoChipButton_ = nullptr;
        casinoNumberButton_ = nullptr;
        casinoTopupButton_ = nullptr;
        casinoCloseButton_ = nullptr;
        casinoModeButton_ = nullptr;
        casinoQuickRedBtn_ = nullptr;
        casinoQuickBlackBtn_ = nullptr;
        casinoQuickZeroBtn_ = nullptr;
        casinoQuickDoubleBtn_ = nullptr;
        casinoInfoBtn_ = nullptr;
        casinoDisclaimerBtn_ = nullptr;
        casinoNumMinusBtn_ = nullptr;
        casinoNumPlusBtn_ = nullptr;
        casinoChipMinusBtn_ = nullptr;
        casinoChipPlusBtn_ = nullptr;
        casinoTitleText_ = nullptr;
        casinoRoflBannerText_ = nullptr;
        casinoBalanceText_ = nullptr;
        casinoStatusText_ = nullptr;
        casinoWheelText_ = nullptr;
        casinoBetText_ = nullptr;
        casinoResultText_ = nullptr;
        casinoCineBadge_ = nullptr;
        casinoCineBadgeText_ = nullptr;
        casinoCineBadgeSub_ = nullptr;
        casinoStatsText_ = nullptr;
        casinoHistoryText_ = nullptr;
    }

    void PlayCasinoSound(Sound* s, float gain = 0.85f) {
        if (soundSource_ && s) {
            soundSource_->SetGain(sfxVolume_ * gain);
            soundSource_->Play(s);
        }
    }

    bool blackjackMode_ = false, blackjackActive_ = false;
    Casino::Card blackjackDeck_[52], blackjackPlayer_[12], blackjackDealer_[12];
    int blackjackNext_ = 0, blackjackP_ = 0, blackjackD_ = 0, blackjackBet_ = 0;
    SharedPtr<Node> blackjackCards_;
    SharedPtr<Node> tableChip_;
    float miniOrbit_ = 0.0f;

    // Pick the nearest visible triangle, never an object behind a wall.
    Node* PickMiniObject(Scene* scene, Node* camera, const IntVector2& mouse) {
        auto* gfx = GetSubsystem<Graphics>();
        if (!scene || !camera || !gfx || gfx->GetWidth() <= 0 || gfx->GetHeight() <= 0) return nullptr;
        Vector<RayQueryResult> hits;
        Ray ray = camera->GetComponent<Camera>()->GetScreenRay(
            float(mouse.x_) / gfx->GetWidth(), float(mouse.y_) / gfx->GetHeight());
        RayOctreeQuery query(hits, ray, RAY_TRIANGLE, 30.0f, DrawableTypes::Geometry, 1u);
        scene->GetComponent<Octree>()->RaycastSingle(query);
        return hits.Empty() ? nullptr : hits[0].node_;
    }

    void TableLabel(Node* parent, const String& label, const Vector3& position, float size, const Color& color = Color::WHITE) {
        Node* n = parent->CreateChild("TableLabel");
        n->SetPosition(position);
        n->SetRotation(Quaternion(90, 0, 0));
        auto* text = n->CreateComponent<Text3D>();
        text->SetViewMask(2u); // Visible to camera, excluded from interaction rays.
        text->SetFont(font_, 32);
        text->SetText(label);
        text->SetColor(color);
        text->SetAlignment(HA_CENTER, VA_CENTER);
        n->SetScale(size);
    }

    void RefreshBlackjack() {
        if (!blackjackCards_) return;
        casinoCardMotions_.Clear();
        blackjackCards_->RemoveAllChildren();
        static const char* suits[] = {"♠", "♥", "♦", "♣"};
        for (int side = 0; side < 2; ++side) {
            int count = side ? blackjackD_ : blackjackP_;
            for (int i = 0; i < count; ++i) {
                bool hidden = side && i == 1 && blackjackActive_;
                const auto& card = side ? blackjackDealer_[i] : blackjackPlayer_[i];
                Node* n = blackjackCards_->CreateChild("Card");
                n->SetPosition(Vector3(3.30f - 0.11f + i * 0.22f, 1.006f + i * 0.002f,
                                       0.0f + (side ? 0.35f : -0.35f)));
                const int oldCount = side ? shownDealerCards_ : shownPlayerCards_;
                const bool reveal = side && i==1 && shownDealerHidden_ && !hidden;
                if (i >= oldCount || reveal) {
                    CardMotion motion; motion.node = n; motion.target = n->GetPosition();
                    motion.delay = float(Max(0,i-oldCount))*0.10f; motion.flip = reveal;
                    motion.clock.Reset(motion.delay+0.45f);
                    casinoCardMotions_.Push(motion);
                    n->SetPosition(Vector3(3.65f,1.12f,0.6f));
                }
                Node* body = n->CreateChild("Paper");
                body->SetScale(Vector3(0.21f, 0.008f, 0.32f));
                auto* sm = body->CreateComponent<StaticModel>();
                sm->SetModel(boxModel_);
                sm->SetMaterial(MakePBR(hidden ? Color(35, 50, 100) : Color(245, 240, 225), 0.65f, 0.0f));
                sm->SetCastShadows(true);
                String rank = card.rank >= 2 && card.rank <= 10 ? String(card.rank) : String(Casino::CardLabel(card.rank));
                TableLabel(n, hidden ? "?" : rank + suits[card.suit], Vector3(0, 0.008f, 0), 0.23f, hidden ? Color::WHITE : ((card.suit == 1 || card.suit == 2) ? Color(180, 25, 30) : Color(20, 22, 28)));
                if (reveal) {
                    n->SetPosition(Vector3(2.65f + i*0.22f, 1.01f+i*0.002f, 0.35f));
                    n->SetRotation(Quaternion(180,0,0));
                    if (Node* face = n->GetChild("TableLabel")) face->SetEnabled(false);
                }
            }
        }
        shownPlayerCards_ = blackjackP_; shownDealerCards_ = blackjackD_;
        shownDealerHidden_ = blackjackActive_;
        UpdateCasinoVisuals();
    }

    void SettleBlackjack() {
        if (!blackjackActive_) return;
        while (Casino::HandValue(blackjackPlayer_, blackjackP_) <= 21 &&
               Casino::DealerMustHit(blackjackDealer_, blackjackD_) && blackjackD_ < 12)
            blackjackDealer_[blackjackD_++] = blackjackDeck_[blackjackNext_++];
        blackjackActive_ = false;
        int payout = Casino::BlackjackPayout(blackjackBet_, blackjackPlayer_, blackjackP_, blackjackDealer_, blackjackD_);
        casinoBalance_ += payout;
        if (payout > blackjackBet_) ++casinoWins_;
        else if (payout < blackjackBet_) ++casinoLosses_;
        casinoLastPayout_ = payout;
        casinoResultFlash_ = 2.6f;
        CasinoOutcome(blackjackBet_, payout, Casino::IsBlackjack(blackjackPlayer_, blackjackP_));
        PlayCasinoSound(payout > blackjackBet_ ? casinoJackpotSound_ : casinoChipSound_, 0.65f);
        MarkSettingsDirty();
        RefreshBlackjack();
    }

    void BlackjackAction(int action) {
        if (!blackjackActive_) {
            if (action != 0 || casinoBalance_ < casinoBet_.amount) return;
            casinoOutcomeActive_ = false;
            casinoResultFlash_ = 0.0f;
            if (casinoOutcomeText_) casinoOutcomeText_->SetVisible(false);
            for (auto& win : winningBetZones_) win = false;
            blackjackBet_ = casinoBet_.amount;
            casinoBalance_ -= blackjackBet_;
            ++casinoSessionSpins_;
            Casino::MakeDeck(blackjackDeck_);
            Casino::ShuffleDeck(blackjackDeck_, 52, casinoRng_);
            shownPlayerCards_ = shownDealerCards_ = 0; shownDealerHidden_ = false;
            blackjackNext_ = 0; blackjackP_ = blackjackD_ = 0;
            for (int i = 0; i < 2; ++i) {
                blackjackPlayer_[blackjackP_++] = blackjackDeck_[blackjackNext_++];
                blackjackDealer_[blackjackD_++] = blackjackDeck_[blackjackNext_++];
            }
            blackjackActive_ = true;
            if (Casino::IsBlackjack(blackjackPlayer_, blackjackP_) || Casino::IsBlackjack(blackjackDealer_, blackjackD_)) { SettleBlackjack(); return; }
        } else {
            if (action == 2) { SettleBlackjack(); return; }
            if (action == 3) {
                if (blackjackP_ != 2 || casinoBalance_ < blackjackBet_) return;
                casinoBalance_ -= blackjackBet_; blackjackBet_ *= 2;
            }
            if (blackjackP_ < 12) blackjackPlayer_[blackjackP_++] = blackjackDeck_[blackjackNext_++];
            if (action == 3 || blackjackP_ == 12 || Casino::HandValue(blackjackPlayer_, blackjackP_) >= 21) { SettleBlackjack(); return; }
        }
        PlayCasinoSound(casinoChipSound_, 0.8f);
        RefreshBlackjack();
    }

    // ===== ОПТИМИЗАЦИЯ КАЗИНО =====
    // Профиль зала, измеренный по сцене:
    //   геометрия  — 118 вызовов, ~90k треугольников (дискретке бесплатно);
    //   свет       — направленный + люстра (point) + spot + до 2 неонов;
    //   пост       — кинематика 2 прохода + FXAA 1, bloom ВЫКЛЮЧЕН всегда.
    //
    // Отсюда единственная безопасная оптимизация: убрать работу, которой
    // НЕ ВИДНО. Она одна и сделана — point-тень люстры (6 рендеров сцены
    // за кадр, тень под столом на сукне не читается).
    //
    // Всё остальное — смена вида, а не оптимизация. Я пробовал ступени
    // качества, которые режут кинематику/FXAA/неон: игрок ответил «ниче не
    // поменялось, верни ту комнату». Поэтому ступень осталась только
    // диагностикой для телеметрии, а рендер закреплён как был.
    // Модели, колесо, фишки и разметка не трогаются НИКОГДА.
    int ResolveCasinoTier() {
        if (casinoTierResolved_) return casinoTier_;
        auto* gfx = GetSubsystem<Graphics>();
        const int w = gfx ? gfx->GetWidth() : 1920;
        const int h = gfx ? gfx->GetHeight() : 1080;
        // gpuTier_ приходит из Perf:: автодетекта: 0 встройка .. 3 топ.
        const int gpu = (gpuTier_ == Perf::TIER_UNKNOWN) ? 1 : Clamp(gpuTier_ - 1, 0, 3);
        casinoTier_ = CasinoPerf::PickTier(gpu, w, h);
        casinoTierResolved_ = true;
        return casinoTier_;
    }

    // Применить ступень к уже созданной сцене: пост-обработка, свет, тени.
    // Вызывается при создании сцены и при каждой смене ступени.
    void ApplyCasinoTier() {
        // СТУПЕНЬ КАЧЕСТВА БОЛЬШЕ НЕ МЕНЯЕТ РЕНДЕР. Это осознанное решение
        // после ответа «ниче не поменялось, верни ту комнату»: любая правка
        // пост-обработки и света — это изменение вида, а не оптимизация.
        // Единственное, что осталось от оптимизации и не видно глазу —
        // выключенная point-тень люстры (6 рендеров сцены за кадр) и
        // замер профиля для телеметрии F3.
        //
        // Ступень по-прежнему вычисляется: она нужна для диагностики и для
        // того, чтобы показать игроку, во что упирается кадр.
        (void)casinoRenderPath_;
        (void)casinoCamNode_;
    }

    // Подстройка по замеру: один шаг за раз, не чаще, чем раз в 6 секунд.
    // Гистерезис обязателен — иначе конфетти джекпота снижает качество,
    // через секунду оно возвращается, и игрок видит «мерцание картинки».
    void UpdateCasinoPerf(float dt) {
        // Замер кадра для телеметрии. Он больше НЕ меняет картинку: раньше
        // здесь автоподстройка снимала кинематику и FXAA, и это ломало вид.
        // Теперь измерение — только информация: игрок видит в F3, что кадр
        // тяжёлый, и сам решает (F9 — общий пресет, он честно меняет всё).
        if (!casinoOpen_) { casinoPerfAccum_ = 0.0f; casinoPerfFrames_ = 0; return; }
        casinoStableSec_ += dt;
        casinoPerfAccum_ += dt;
        ++casinoPerfFrames_;
        if (casinoPerfAccum_ < 1.0f) return;
        casinoSlowMs_ = (casinoPerfAccum_ / (float)Max(1, casinoPerfFrames_)) * 1000.0f;
        casinoPerfAccum_ = 0.0f;
        casinoPerfFrames_ = 0;
    }

    // Учёт объекта зала для диагностики батчинга.
    int CasinoMatId(void* mat) {
        for (int i = 0; i < casinoMatIdCount_; ++i)
            if (casinoMatIds_[i] == mat) return i;
        if (casinoMatIdCount_ >= 32) return 31;
        casinoMatIds_[casinoMatIdCount_] = mat;
        return casinoMatIdCount_++;
    }

    void RegisterCasinoBatchItem(const char* name, Model* model, void* mat,
                                 const Vector3& pos, const Vector3& scale,
                                 const Quaternion& rot, bool shadow) {
        if (casinoBatchCount_ >= kCasinoBatchMax) return;
        CasinoBatch::Item& it = casinoBatchItems_[casinoBatchCount_];
        std::memset(&it, 0, sizeof(it));
        it.name = name;
        it.mesh = (model == cylModel_) ? 1 : (model == sphereModel_ ? 2 : 0);
        it.material = CasinoMatId(mat);
        // Тинт берём из MatDiffColor, если материал его задаёт: именно по
        // нему группируем, чтобы колонны не стали одного цвета.
        Color tint(1.0f, 1.0f, 1.0f, 1.0f);
        if (auto* m = static_cast<Material*>(mat)) {
            const Variant v = m->GetShaderParameter("MatDiffColor");
            if (v.GetType() == VAR_VECTOR4) {
                const Vector4 c = v.GetVector4();
                tint = Color(c.x_, c.y_, c.z_, 1.0f);
            }
        }
        it.tintR = tint.r_; it.tintG = tint.g_; it.tintB = tint.b_;
        it.xform.px = pos.x_; it.xform.py = pos.y_; it.xform.pz = pos.z_;
        it.xform.sx = scale.x_; it.xform.sy = scale.y_; it.xform.sz = scale.z_;
        // Плоские объекты (сукно, ковёр, разметка) повёрнуты вокруг X на 90°
        // или лежат плашмя — их не сливаем этой простой формулой.
        const float yaw = rot.YawAngle();
        const float pitch = rot.PitchAngle();
        const float roll = rot.RollAngle();
        it.xform.yawDeg = yaw;
        it.xform.standard = (Abs(pitch) < 0.5f && Abs(roll) < 0.5f);
        it.castsShadow = shadow;
        // Динамика: всё, что анимируется. Список намеренно явный — лучше не
        // слить лишнее, чем запечь то, что движется.
        static const char* kDynamic[] = {
            "Wheel", "Ball", "Chip", "Dolly", "Card", "Chand", "Slot",
            "Rooster", "Coin", "Fx", "Marquee", "Lamp", "Jackpot", "Flying"
        };
        it.dynamic = false;
        for (const char* token : kDynamic) {
            if (name && String(name).Contains(token, false)) { it.dynamic = true; break; }
        }
        ++casinoBatchCount_;
    }

    // Посчитать, сколько вызовов даст слияние статики. Результат идёт в
    // телеметрию F3: видно, что зал не «тяжёлый по геометрии» и
    // оптимизировать надо пост-обработку, а не объекты.
    void AnalyzeCasinoBatch() {
        if (casinoBatchCount_ <= 0) return;
        const CasinoBatch::Plan plan =
            CasinoBatch::BuildPlan(casinoBatchItems_, casinoBatchCount_);
        casinoBatchCalls_ = casinoBatchCount_;
        casinoBatchSaved_ = casinoBatchCount_ - plan.drawCallsAfter;
    }

    void CreateCasinoScene3D() {
        if (casinoScene_) return;
        auto* cache = GetSubsystem<ResourceCache>();

        casinoScene_ = SharedPtr<Scene>(new Scene(context_));
        casinoScene_->CreateComponent<Octree>();

        // 1. Роскошная тёмно-золотая дымка VIP-зала
        Node* zoneNode = casinoScene_->CreateChild("CasinoZone");
        casinoZone_ = SharedPtr<Zone>(zoneNode->CreateComponent<Zone>());
        casinoZone_->SetBoundingBox(BoundingBox(-40.0f, 40.0f));
        casinoZone_->SetAmbientColor(Color(0.28f, 0.24f, 0.29f, 0.80f));
        casinoZone_->SetFogColor(Color(0.05f, 0.03f, 0.07f));
        // РЕГРЕССИЯ PR #44: зал вырос до 22 x 18, камера отъехала на 6 м, и
        // старый туман 8.5..24 начинал съедать ДАЛЬНИЙ КОНЕЦ стола (9.4 м от
        // камеры) — стол выглядел «замыленным». Отодвигаем туман за стол.
        casinoZone_->SetFogStart(8.5f);
        casinoZone_->SetFogEnd(24.0f);

        // 2. Камера VIP-зала (плавный перелёт между 3D Рулеткой и 3D Автоматом 777)
        casinoCamNode_ = SharedPtr<Node>(casinoScene_->CreateChild("CasinoCamera"));
        casinoCamNode_->SetPosition(Vector3(0.14f, 2.34f, -2.85f));
        casinoCamNode_->LookAt(Vector3(-0.08f, 1.04f, 0.12f));
        Camera* cam = casinoCamNode_->CreateComponent<Camera>();
        casinoCineFov_ = 0.0f;
        cam->SetFov(50.0f);
        cam->SetNearClip(0.06f);
        cam->SetFarClip(80.0f);

        casinoViewport_ = SharedPtr<Viewport>(new Viewport(context_, casinoScene_, cam));
        if (cache) {
            if (XMLFile* hwDepth = cache->GetResource<XMLFile>("RenderPaths/ForwardHWDepth.xml")) {
                SharedPtr<RenderPath> rp(new RenderPath());
                if (rp->Load(hwDepth)) casinoViewport_->SetRenderPath(rp);
            }
            casinoRenderPath_ = casinoViewport_->GetRenderPath();
            if (casinoRenderPath_) {
                if (XMLFile* bloomXml = cache->GetResource<XMLFile>("PostProcess/BloomHDR.xml"))
                    casinoRenderPath_->Append(bloomXml);
                if (XMLFile* cinemaXml = cache->GetResource<XMLFile>("PostProcess/Cinema4K.xml"))
                    casinoRenderPath_->Append(cinemaXml);
                if (XMLFile* fxaaXml = cache->GetResource<XMLFile>("PostProcess/FXAA3.xml"))
                    casinoRenderPath_->Append(fxaaXml);
                // ВАЖНО (регрессия, которую я сам внёс и откатил): bloom в
                // казино ВСЕГДА выключен. Так было в версии, которой игрок
                // восхищался; я «включил его по ступени качества» — и получил
                // «ниче не поменялось». 16 полных проходов ради свечения
                // латуни того не стоят. Флаг остался в CasinoPerf::UseBloom
                // и закреплён тестом на false.
                // РОВНО КАК В ВЕРСИИ, КОТОРУЮ ИГРОК ХВАЛИЛ. Раньше здесь
                // стояли ступени качества казино — и это меняло картинку:
                // на встройке пропадала кинематика и включался/выключался
                // FXAA. Ответ игрока: «ниче не поменялось». Ступени больше
                // не влияют на рендер: они только считают диагностику.
                ResolveCasinoTier();
                casinoRenderPath_->SetEnabled("BloomHDR", false);
                casinoRenderPath_->SetEnabled("Cinema4K", gfxQualityIdx_ > 0);
                casinoRenderPath_->SetEnabled("FXAA3", gfxFxaa_);
                casinoRenderPath_->SetShaderParameter("BloomHDRThreshold", Variant(0.92f));
                casinoRenderPath_->SetShaderParameter("BloomHDRMix", Variant(Vector2(1.0f, 0.34f)));
                casinoRenderPath_->SetShaderParameter("CinemaExposure", Variant(1.10f));
                casinoRenderPath_->SetShaderParameter("CinemaSaturation", Variant(1.16f));
                casinoRenderPath_->SetShaderParameter("SharpenStrength", Variant(gfxSharpen_ ? 0.45f : 0.0f));
                casinoRenderPath_->SetShaderParameter("VignetteStrength", Variant(0.22f));
            }
        }

        // Полный набор настроек ступени (тени, обрезка, пост-обработка).
        ApplyCasinoTier();
        // Посчитать профиль зала для телеметрии F3.
        AnalyzeCasinoBatch();

        // 3. Кинематографическое PBR-освещение VIP-зала
        float pbr = (gfxQualityIdx_ >= 2) ? 6.5f : 1.18f;
        {
            Node* fillN = casinoScene_->CreateChild("CasinoFillLight");
            fillN->SetDirection(Vector3(0.20f, -0.84f, 0.50f).Normalized());
            Light* fill = fillN->CreateComponent<Light>();
            fill->SetLightType(LIGHT_DIRECTIONAL);
            fill->SetColor(Color(0.96f, 0.90f, 0.82f));
            fill->SetBrightness(0.42f * pbr);
            fill->SetSpecularIntensity(0.85f);
            fill->SetCastShadows(false);

            Node* chandLN = casinoScene_->CreateChild("CasinoChandelierLight");
            chandLN->SetPosition(Vector3(0.0f, 3.35f, 0.05f));
            casinoChandelierLight_ = SharedPtr<Light>(chandLN->CreateComponent<Light>());
            casinoChandelierLight_->SetLightType(LIGHT_POINT);
            casinoChandelierLight_->SetColor(Color(1.0f, 0.82f, 0.46f));
            casinoChandelierLight_->SetRange(14.5f);
            casinoChandelierLight_->SetBrightness(2.15f * pbr);
            casinoChandelierLight_->SetRadius(0.35f);
            // ТЕНИ ОТ ЛЮСТРЫ ВЫКЛЮЧЕНЫ НАВСЕГДА — это была главная утечка
            // кадра. В forward-рендере Urho3D тень от LIGHT_POINT считается
            // ШЕСТЬЮ shadow map (по кубу), то есть сцена рисуется шесть
            // дополнительных раз за кадр ради мягкой тени под столом,
            // которую на сукне почти не видно (там своё затенение от
            // направленного света). Стоило это до 6x времени кадра,
            // а давало — ничего. Проверяется тестом test_casino_perf.cpp
            // (UsePointShadows == false на ВСЕХ ступенях).
            casinoChandelierLight_->SetCastShadows(false);

            Node* spotLN = casinoScene_->CreateChild("CasinoWheelSpot");
            spotLN->SetPosition(Vector3(CasinoTable::kWheelX + 0.10f, 3.75f, CasinoTable::kWheelZ - 0.25f));
            spotLN->LookAt(Vector3(CasinoTable::kWheelX, CasinoTable::kWheelY, CasinoTable::kWheelZ));
            casinoWheelSpot_ = SharedPtr<Light>(spotLN->CreateComponent<Light>());
            casinoSpotLight_ = casinoWheelSpot_;
            casinoWheelSpot_->SetLightType(LIGHT_SPOT);
            casinoWheelSpot_->SetColor(Color(1.0f, 0.94f, 0.78f));
            casinoWheelSpot_->SetRange(11.0f);
            casinoWheelSpot_->SetFov(56.0f);
            casinoWheelSpot_->SetBrightness(2.35f * pbr);
            casinoWheelSpot_->SetSpecularIntensity(1.35f);
            // Тень от spot-а колеса — по общему пресету, как было ВСЕГДА.
            // Ступень казино её больше не трогает: игрок сказал «ниче не
            // поменялось», и я не имею права менять то, что уже нравилось.
            // Экономию даёт только выключение point-тени люстры (ниже) —
            // она невидима, а стоит шесть рендеров сцены.
            casinoWheelSpot_->SetCastShadows(gfxQualityIdx_ >= 2);

            Node* neonLN = casinoScene_->CreateChild("CasinoNeonL");
            neonLN->SetPosition(Vector3(-4.2f, 2.35f, -0.5f));
            casinoNeonLightL_ = SharedPtr<Light>(neonLN->CreateComponent<Light>());
            casinoNeonLightL_->SetLightType(LIGHT_POINT);
            casinoNeonLightL_->SetColor(Color(0.24f, 0.96f, 0.86f));
            casinoNeonLightL_->SetRange(10.0f);
            casinoNeonLightL_->SetBrightness(0.22f * pbr);
            casinoNeonLightL_->SetCastShadows(false);
            // Бюджет встройки: два неона зала = два лишних прохода по экрану,
            // а их цвет дублирует подсветку витрин. Оставляем на среднем и выше.
            if (!Feel::KeepNeonLights(gpuTier_)) casinoNeonLightL_->SetEnabled(false);

            Node* neonRN = casinoScene_->CreateChild("CasinoNeonR");
            neonRN->SetPosition(Vector3(4.2f, 2.35f, 0.6f));
            casinoNeonLightR_ = SharedPtr<Light>(neonRN->CreateComponent<Light>());
            casinoNeonLightR_->SetLightType(LIGHT_POINT);
            casinoNeonLightR_->SetColor(Color(1.0f, 0.24f, 0.48f));
            casinoNeonLightR_->SetRange(10.0f);
            casinoNeonLightR_->SetBrightness(0.20f * pbr);
            casinoNeonLightR_->SetCastShadows(false);
            if (!Feel::KeepNeonLights(gpuTier_)) casinoNeonLightR_->SetEnabled(false);
        }

        // 4. 4K PBR материалы VIP-казино
        Material* marbleMat   = hdCasinoMarble_   ? hdCasinoMarble_   : (hdFloor_ ? hdFloor_ : fallbackMat_);
        Material* feltMat     = hdCasinoFelt_     ? hdCasinoFelt_     : (hdBanyaBirch_ ? hdBanyaBirch_ : fallbackMat_);
        Material* goldMat     = hdCasinoGold_     ? hdCasinoGold_     : (hdBanyaCopper_ ? hdBanyaCopper_ : metalMaterial_);
        Material* mahogMat    = hdCasinoMahogany_ ? hdCasinoMahogany_ : (hdBanyaLog_ ? hdBanyaLog_ : fallbackMat_);
        Material* roosterBase = hdBanyaRooster_   ? hdBanyaRooster_   : (hdFeather_ ? hdFeather_ : fallbackMat_);
        Material* chromeMat   = hdMetal_          ? hdMetal_          : metalMaterial_;

        // ── Стол: бархат по канону ────────────────────────────────────────
        // ВАЖНО, ЧЕМ Я ИСПОРТИЛ КАРТИНКУ В PR #44. В PBR-шейдере Urho3D:
        //     roughness = map.r + cRoughness;  metalness = map.g + cMetallic;
        //     roughness *= roughness;
        // то есть Roughness/Metallic ПРИБАВЛЯЮТСЯ к карте, а не заменяют её.
        // Я выставил Metallic 0.82 для латуни → metalness ушёл в 1, а в
        // шейдере при metalness=1 диффуз обнуляется (diffColor -= diff*metal).
        // Борт стал чёрным, «как в v1». Roughness 0.98 на сукне дал 1.0 и
        // убил весь блик бархата.
        // Вывод: у материалов с картой трогаем ТОЛЬКО цвет, а карта пусть
        // рулит шероховатостью и металлом — она для этого и нарисована.
        SharedPtr<Material> feltInlayMat = hdCasinoFelt_ ? SharedPtr<Material>(hdCasinoFelt_->Clone())
                                                        : MakePBR(Color(18, 84, 58), 0.88f, 0.0f);
        if (hdCasinoFelt_) {
            // Тайлинг — единственное, что реально НУЖНО было задать: бокс
            // 8.2 x 3.4 тайлится в единицах, одной плитки 4K на него мало.
            // (В прошлый заход я ещё и забыл VOffset — по вертикали текстура
            // схлопывалась в одну строку пикселей.)
            feltInlayMat->SetShaderParameter("UOffset", Variant(Vector4(3.0f, 0, 0, 0)));
            feltInlayMat->SetShaderParameter("VOffset", Variant(Vector4(0, 2.0f, 0, 0)));
            // Лёгкий тёплый тинт, чтобы сукно играло под люстрой. Без затемнения.
            feltInlayMat->SetShaderParameter("MatDiffColor", Vector4(0.94f, 1.00f, 0.96f, 1.0f));
            feltInlayMat->SetShaderParameter("MatSpecColor", Vector4(0.35f, 0.55f, 0.42f, 28.0f));
        }
        // Старая латунь: тёплая и читаемая. Шероховатость/металл — из карты
        // CasinoGold (она нарисована как металл), правим только оттенок.
        SharedPtr<Material> brassMat = hdCasinoGold_ ? SharedPtr<Material>(hdCasinoGold_->Clone())
                                                     : MakePBR(Color(150, 120, 62), 0.42f, 0.72f);
        if (hdCasinoGold_) {
            brassMat->SetShaderParameter("UOffset", Variant(Vector4(2.0f, 0, 0, 0)));
            brassMat->SetShaderParameter("VOffset", Variant(Vector4(0, 2.0f, 0, 0)));
            brassMat->SetShaderParameter("MatDiffColor", Vector4(1.00f, 0.93f, 0.76f, 1.0f));
            brassMat->SetShaderParameter("MatSpecColor", Vector4(0.36f, 0.27f, 0.21f, 40.0f));
        }
        SharedPtr<Material> redSectorMat   = MakePBR(Color(172, 20, 26),  0.58f, 0.0f, Color(0.06f, 0.01f, 0.01f));
        // Разметка — печать по сукну: полуматовая, с лёгким ворсом.
        // 0.88 было «мёртвым» (без единого блика, как бумага); возвращаем
        // лёгкий отклик, но не пластик 0.16 из v1.
        SharedPtr<Material> blackSectorMat = MakePBR(Color(24, 24, 30),   0.58f, 0.0f);
        SharedPtr<Material> zeroSectorMat  = MakePBR(Color(17, 138, 70),  0.56f, 0.0f, Color(0.02f, 0.16f, 0.07f));
        SharedPtr<Material> ivoryBallMat   = MakePBR(Color(248, 250, 255),0.32f, 0.0f);
        SharedPtr<Material> tuxMat         = MakePBR(Color(22, 22, 28),   0.62f, 0.04f);
        SharedPtr<Material> shirtMat       = MakePBR(Color(246, 244, 238),0.74f, 0.02f);
        SharedPtr<Material> bowtieMat      = MakePBR(Color(215, 24, 34),  0.34f, 0.05f);
        SharedPtr<Material> visorMat       = MakeBanyaAlphaMat(Color(0.08f, 0.78f, 0.42f, 0.68f));
        SharedPtr<Material> beakMat        = MakePBR(Color(250, 178, 36), 0.26f, 0.08f);
        SharedPtr<Material> combMat        = MakePBR(Color(232, 28, 32),  0.34f, 0.04f);
        SharedPtr<Material> eyeMat         = MakePBR(Color(14, 12, 16),   0.12f, 0.15f);
        SharedPtr<Material> neonGoldMat    = MakeHDRGlow(Color(2.9f, 2.05f, 0.55f, 1.0f));
        // Золото — НАСТОЯЩИЙ PBR-материал с 4K текстурой (CasinoGold):
        // диффуз, нормали и rough/metal. Раньше здесь стоял MakePBR без
        // текстуры — отсюда ровное «жёлтое колесо» без бликов и царапин.
        // Лак — тот же приём через махогон, только затемнённый копией.
        SharedPtr<Material> wheelGoldMat = hdCasinoGold_ ? SharedPtr<Material>(hdCasinoGold_->Clone())
                                                        : MakePBR(Color(212, 168, 74), 0.24f, 0.92f);
        if (hdCasinoGold_) {
            // Текстура золота тёплая парадная; для обода чуть притушим,
            // чтобы чаша не «кричала» на весь зал.
            wheelGoldMat->SetShaderParameter("MatDiffColor", Vector4(0.86f, 0.80f, 0.62f, 1.0f));
        }
        SharedPtr<Material> wheelGoldDimMat = hdCasinoGold_ ? SharedPtr<Material>(hdCasinoGold_->Clone())
                                                            : MakePBR(Color(150, 116, 52), 0.34f, 0.86f);
        if (hdCasinoGold_) {
            wheelGoldDimMat->SetShaderParameter("MatDiffColor", Vector4(0.58f, 0.53f, 0.42f, 1.0f));
        }
        // Чёрный рояльный лак: махогон с очень тёмным диффузом + своя
        // roughness. Текстура даёт блики по дереву, а не «пластиковый» шар.
        SharedPtr<Material> wheelLacquerMat = hdCasinoMahogany_ ? SharedPtr<Material>(hdCasinoMahogany_->Clone())
                                                                : MakePBR(Color(14, 15, 18), 0.07f, 0.06f);
        if (hdCasinoMahogany_) {
            wheelLacquerMat->SetShaderParameter("MatDiffColor", Vector4(0.16f, 0.15f, 0.16f, 1.0f));
            // Roughness в PBR-шейдере ПРИБАВЛЯЕТСЯ к карте. Абсолютные 0.12
            // пересвечивали лак до пластика — вычитаем, чтобы лак оставался
            // глубоким, но с читаемым бликом, как на референсе.
            if (wheelLacquerMat->GetShaderParameter("Roughness").GetType() == VAR_FLOAT ||
                wheelLacquerMat->GetShaderParameter("Roughness").GetType() == VAR_NONE)
                wheelLacquerMat->SetShaderParameter("Roughness", -0.14f);
        }
        SharedPtr<Material> neonCyanMat    = MakeHDRGlow(Color(0.45f, 2.6f, 2.3f, 1.0f));
        SharedPtr<Material> neonRubyMat    = MakeHDRGlow(Color(3.1f, 0.35f, 0.55f, 1.0f));
        SharedPtr<Material> neonEmeraldMat = MakeHDRGlow(Color(0.35f, 2.75f, 1.15f, 1.0f));
        SharedPtr<Material> drumBaseMat    = MakePBR(Color(246, 242, 230),0.26f, 0.05f);
        SharedPtr<Material> glassFaceMat   = MakeBanyaAlphaMat(Color(0.75f, 0.90f, 1.0f, 0.16f));

        casinoRoosterMoodMat_ = roosterBase->Clone();
        casinoNeonSignMat_    = neonGoldMat;

        auto addObj = [&](Node* parent, const char* name, const Vector3& pos, const Vector3& scale,
                          Model* m, Material* mat, const Quaternion& rot = Quaternion::IDENTITY, bool shadow = true) -> Node* {
            Node* p = (parent ? parent : casinoScene_.Get())->CreateChild(name);
            p->SetPosition(pos);
            p->SetRotation(rot);
            p->SetScale(scale);
            StaticModel* sm = p->CreateComponent<StaticModel>();
            sm->SetModel(m ? m : boxModel_);
            sm->SetMaterial(mat ? mat : fallbackMat_);
            sm->SetCastShadows(shadow);
            // Учёт для диагностики батчинга (AnalyzeCasinoBatch). Это НЕ
            // оптимизация в рантайме, а измерение: сколько вызовов рисует
            // зал и сколько из них сольются, если склеить статику.
            RegisterCasinoBatchItem(name, m, mat, pos, scale, rot, shadow);
            return p;
        };

        // 5. Архитектура VIP-зала: мраморный пол Nero Portoro, подиум, стены красного дерева, золотые колонны
        addObj(nullptr, "CasinoFloorMarble", Vector3(0.0f, -0.10f, 0.0f), Vector3(18.0f, 0.20f, 18.0f), boxModel_, marbleMat, Quaternion::IDENTITY, false);
        // Ковёр под столом обязан быть больше стола: стол вырос до 7.4 x 3.4,
        // старый ковёр 6.4 x 4.6 оказался бы уже стола и торчал из-под ножек.
        // Ковёр — свой клон сукна с тайлингом под его размер, иначе одна
        // 4K-плитка растягивается на 9.6 x 6.6 м и выглядит как размазня.
        SharedPtr<Material> carpetMat = hdCasinoFelt_ ? SharedPtr<Material>(hdCasinoFelt_->Clone())
                                                      : SharedPtr<Material>(feltMat ? feltMat->Clone() : nullptr);
        if (carpetMat) {
            carpetMat->SetShaderParameter("UOffset", Variant(Vector4(4.0f, 0, 0, 0)));
            carpetMat->SetShaderParameter("VOffset", Variant(Vector4(0, 3.0f, 0, 0)));
            carpetMat->SetShaderParameter("MatDiffColor", Vector4(0.80f, 0.92f, 0.86f, 1.0f));
            carpetMat->SetShaderParameter("MatSpecColor", Vector4(0.30f, 0.45f, 0.36f, 24.0f));
            tintedMatStore_.Push(carpetMat);
        }
        addObj(nullptr, "CasinoCarpetBorder",Vector3(-0.10f, 0.008f, 0.15f), Vector3(6.6f, 0.02f, 4.6f),  boxModel_, brassMat,   Quaternion::IDENTITY, false);
        addObj(nullptr, "CasinoCarpetFelt",  Vector3(-0.10f, 0.014f, 0.15f), Vector3(6.3f, 0.02f, 4.3f),  boxModel_, carpetMat ? carpetMat.Get() : feltMat,   Quaternion::IDENTITY, false);

        // Стены и золотой плинтус
        // Зал расширен под новый стол (8.2 x 3.4 + борта): стены 22 x 16,
        // потолок выше, иначе камера зала упирается в потолок, а стол — в стену.
        addObj(nullptr, "CasinoBackWall",    Vector3(0.0f, 2.4f, 5.2f),  Vector3(17.5f, 5.0f, 0.28f), boxModel_, mahogMat, Quaternion::IDENTITY, false);
        addObj(nullptr, "CasinoLeftWall",    Vector3(-6.4f,2.4f, 0.2f),  Vector3(0.28f, 5.0f, 14.0f), boxModel_, mahogMat, Quaternion::IDENTITY, false);
        addObj(nullptr, "CasinoRightWall",   Vector3(6.4f, 2.4f, 0.2f),  Vector3(0.28f, 5.0f, 14.0f), boxModel_, mahogMat, Quaternion::IDENTITY, false);
        addObj(nullptr, "CasinoCeiling",     Vector3(0.0f, 4.85f,0.2f),  Vector3(17.5f, 0.24f,14.0f), boxModel_, marbleMat,Quaternion::IDENTITY, false);
        addObj(nullptr, "CasinoBackTrim",    Vector3(0.0f, 0.18f, 5.02f),Vector3(17.0f, 0.36f, 0.12f), boxModel_, goldMat,  Quaternion::IDENTITY, false);

        // 8 золотых каннелированных колонн по периметру зала + неоновые полосы
        for (int ci = 0; ci < 4; ++ci) {
            float cz = -2.0f + (float)ci * 2.25f;
            for (int side = -1; side <= 1; side += 2) {
                float cx = (float)side * 5.65f;
                addObj(nullptr, "ColBase", Vector3(cx, 0.22f, cz), Vector3(0.72f, 0.44f, 0.72f), boxModel_, marbleMat);
                addObj(nullptr, "ColBody", Vector3(cx, 2.40f, cz), Vector3(0.46f, 4.20f, 0.46f), cylModel_, goldMat);
                addObj(nullptr, "ColCap",  Vector3(cx, 4.55f, cz), Vector3(0.74f, 0.36f, 0.74f), boxModel_, goldMat);
                addObj(nullptr, "ColNeon", Vector3(cx - (float)side * 0.25f, 2.40f, cz), Vector3(0.04f, 3.5f, 0.04f),
                       boxModel_, (side < 0 ? neonCyanMat.Get() : neonRubyMat.Get()), Quaternion::IDENTITY, false);
            }
        }
        // ===== БОГАТСТВО ЗАЛА (ПАКЕТ «КРАСИВО», НЕ МЕНЯЯ КОМПОЗИЦИЮ) =====
        // Правило, из которого всё выведено: НИЧЕГО не сдвигаем, не убираем и
        // не перекрашиваем из того, что игрок уже одобрил. Добавляем только
        // детали, которые читаются как деньги: филёнки, бра, кессоны, подиум.
        //
        // ПОЧЕМУ ОДИН МЕШ, А НЕ СОТНЯ НОД. Раньше каждая рейка была отдельной
        // нодой со StaticModel: 100+ draw call, у каждого своя матрица, и — что
        // важнее для вида — Box.mdl давал ОДИН тайл текстуры на всю грань, так
        // что рейка 3 см и балка 6 м получали одинаковую картинку. Здесь вся
        // группа собирается в CustomGeometry через Hd::Mesh (UV в метрах), и
        // латунь на рейке выглядит латунью, а не размазанной полосой. Одна
        // нода на материал: 4 draw call на весь пакет вместо ~130.
        {
            Hd::Mesh mBrass;   // латунь: рейки, пояса, канты, кольца бра
            Hd::Mesh mMahog;   // красное дерево: кессоны, подиум
            Hd::Mesh mGold;    // золото 24К: розетка, накладки, ниши
            Hd::Mesh mGlow;    // HDR-плафоны бра (без источников света)
            const float kBrassTile = 0.55f;   // один оборот чеканки на 55 см
            const float kWoodTile  = 0.90f;   // лак: волокно крупнее
            const float kGoldTile  = 0.45f;
            const float kTrimTile  = 0.35f;

            // 1. БУАЗЕРИ НА СТЕНАХ.
            //    Раньше стена была одной доской во всю высоту 5 м — самый
            //    «дешёвый» элемент зала. Теперь это наборная панель: вертикальные
            //    латунные рейки, между ними — филёнки с фаской, сверху и снизу —
            //    латунные пояса. Именно филёнка с фаской даёт ту самую игру
            //    блика, по которой читается «дорогая отделка», а не «обои».
            const float wallZ = 5.02f;      // плоскость задней стены
            const float wallXS = 6.22f;     // плоскость боковых стен
            const float bayW  = 1.02f;      // шаг филёнок задней стены
            for (int bx = -7; bx <= 7; ++bx) {
                if (bx == 0) continue;      // центр задней стены занят аркой
                const float x = (float)bx * bayW;
                // Вертикальная рейка (латунь), от пояса до пояса.
                Hd::AddBox(mBrass, x, 2.32f, wallZ, 0.038f, 3.40f, 0.05f, 0.0f, kBrassTile);
                // Филенка между рейками: чуть выдвинута, с фаской по верху и низу.
                // Пропускаем её у арки, иначе она «прорежет» неоновый контур.
                if (Abs(x) > 3.6f) {
                    Hd::AddChamfer(mMahog, x + bayW * 0.5f, 2.32f, wallZ - 0.015f,
                                   bayW - 0.10f, 3.34f, 0.06f, 0.022f, kWoodTile);
                } else {
                    Hd::AddChamfer(mMahog, x - bayW * 0.5f, 2.32f, wallZ - 0.015f,
                                   bayW - 0.10f, 3.34f, 0.06f, 0.022f, kWoodTile);
                }
            }
            // Пояса: нижний (плинтус), средний (разделитель), верхний (карниз).
            Hd::AddChamfer(mBrass, 0.0f, 0.44f, wallZ, 17.2f, 0.16f, 0.09f, 0.03f, kTrimTile);
            Hd::AddBox    (mBrass, 0.0f, 0.62f, wallZ, 17.2f, 0.045f, 0.07f, 0.0f, kBrassTile);
            Hd::AddBox    (mGold,  0.0f, 4.02f, wallZ, 17.2f, 0.045f, 0.07f, 0.0f, kGoldTile);
            Hd::AddChamfer(mMahog, 0.0f, 4.16f, wallZ, 17.2f, 0.22f, 0.14f, 0.04f, kWoodTile);

            // То же на боковых стенах — иначе зал «одет» только спереди.
            const float bayD = 1.05f;
            for (int bz = -6; bz <= 6; ++bz) {
                if (bz == 0) continue;
                for (int side = -1; side <= 1; side += 2) {
                    const float z = 0.2f + (float)bz * bayD;
                    Hd::AddBox(mBrass, (float)side * wallXS, 2.32f, z,
                               0.05f, 3.40f, 0.038f, 0.0f, kBrassTile);
                    if (Abs((float)bz) > 1) {
                        Hd::AddChamfer(mMahog, (float)side * (wallXS - 0.015f), 2.32f,
                                       z + bayD * 0.5f, 0.06f, 3.34f, bayD - 0.10f, 0.022f, kWoodTile);
                    }
                }
            }
            for (int side = -1; side <= 1; side += 2) {
                const float sx = (float)side * wallXS;
                Hd::AddChamfer(mBrass, sx, 0.44f, 0.2f, 0.09f, 0.16f, 13.8f, 0.03f, kTrimTile);
                Hd::AddBox    (mBrass, sx, 0.62f, 0.2f, 0.07f, 0.045f, 13.8f, 0.0f, kBrassTile);
                Hd::AddBox    (mGold,  sx, 4.02f, 0.2f, 0.07f, 0.045f, 13.8f, 0.0f, kGoldTile);
                Hd::AddChamfer(mMahog, sx, 4.16f, 0.2f, 0.14f, 0.22f, 13.8f, 0.04f, kWoodTile);
            }

            // 2. БРА МЕЖДУ КОЛОННАМИ.
            //    Свет НЕ добавляем: каждый point-light в forward-рендере — это
            //    проход по всем объектам, и баланс кадра уже одобрен. Сами
            //    светильники читаются как живые тёплые точки и дают глубину.
            for (int ci = 0; ci < 4; ++ci) {
                const float cz = -2.0f + (float)ci * 2.25f;
                for (int side = -1; side <= 1; side += 2) {
                    const float cx = (float)side * 5.62f;
                    const float dir = -(float)side;    // внутрь зала
                    // Кронштейн: горизонтальная латунная лапа + подкос.
                    Hd::AddBox(mBrass, cx + dir * 0.14f, 2.62f, cz, 0.28f, 0.045f, 0.045f, 0.0f, kBrassTile);
                    Hd::AddBox(mBrass, cx + dir * 0.10f, 2.72f, cz, 0.20f, 0.028f, 0.028f, 0.0f, kBrassTile);
                    // Чаша-поддон и сам плафон.
                    Hd::AddCylinder(mBrass, cx + dir * 0.26f, 2.53f, cz, 0.085f, 0.03f, 12, kBrassTile);
                    Hd::AddCylinder(mGold,  cx + dir * 0.26f, 2.47f, cz, 0.045f, 0.10f, 10, kGoldTile);
                    // Плафон — только в группе HDR, он же даёт «огонёк».
                    {
                        Hd::Mesh& g = mGlow;
                        const float px = cx + dir * 0.26f;
                        // Сфера дешевле: три пояса по 8 сегментов.
                        for (int band = 0; band < 3; ++band) {
                            const float y0 = 2.545f + (float)band * 0.026f;
                            Hd::AddCylinder(g, px, y0 + 0.013f, cz,
                                            0.062f - (float)band * 0.008f, 0.026f, 8, 0.25f, false);
                        }
                    }
                }
            }

            // 3. КЕССОННЫЙ ПОТОЛОК.
            //    Без него верх кадра — глухая плита. Решётка балок + золотые
            //    накладки в перекрестьях: они дают блики, которые «объясняют»
            //    потолок как кессоны, а не как решётку.
            for (int cg = -4; cg <= 4; ++cg) {
                const float z = 0.2f + (float)cg * 1.55f;
                Hd::AddBox(mMahog, 0.0f, 4.70f, z, 17.0f, 0.16f, 0.16f, 0.0f, kWoodTile);
                Hd::AddBox(mGold, 0.0f, 4.60f, z, 16.9f, 0.012f, 0.06f, 0.0f, kGoldTile);
            }
            for (int cg = -5; cg <= 5; ++cg) {
                const float x = (float)cg * 1.55f;
                Hd::AddBox(mMahog, x, 4.70f, 0.2f, 0.16f, 0.16f, 13.6f, 0.0f, kWoodTile);
                Hd::AddBox(mGold, x, 4.60f, 0.2f, 0.06f, 0.012f, 13.5f, 0.0f, kGoldTile);
            }
            // Перекрестья: маленькая золотая розетка в каждом узле решётки.
            for (int cz9 = -4; cz9 <= 4; ++cz9) {
                for (int cx9 = -5; cx9 <= 5; ++cx9) {
                    Hd::AddCylinder(mGold, (float)cx9 * 1.55f, 4.61f, 0.2f + (float)cz9 * 1.55f,
                                    0.11f, 0.03f, 12, kGoldTile);
                }
            }
            // Розетка вокруг люстры: медальон + двойной обод.
            Hd::AddCylinder(mGold,  0.0f, 4.72f, 0.05f, 1.18f, 0.10f, 40, kGoldTile);
            Hd::AddCylinder(mBrass, 0.0f, 4.78f, 0.05f, 1.28f, 0.06f, 44, kBrassTile);
            Hd::AddRing(mBrass, 0.0f, 4.72f, 0.05f, 1.02f, 0.05f, 0.05f, 40, kBrassTile);

            // 4. ПОДИУМ ПОД СТОЛОМ.
            //    Стол стоит на низком возвышении с латунным кантом и скрытым
            //    подступенком — читается как VIP-зона, а не «стол посреди пола».
            Hd::AddChamfer(mMahog, 0.0f, 0.035f, 0.0f, 5.10f, 0.07f, 3.70f, 0.02f, kWoodTile);
            Hd::AddBox(mBrass, 0.0f, 0.055f, 0.0f, 5.16f, 0.014f, 3.76f, 0.0f, kTrimTile);
            // Угловые золотые накладки подиума.
            for (int sxs = -1; sxs <= 1; sxs += 2) {
                for (int szs = -1; szs <= 1; szs += 2) {
                    Hd::AddBox(mGold, (float)sxs * 2.49f, 0.062f, (float)szs * 1.79f,
                               0.18f, 0.016f, 0.18f, 45.0f, kGoldTile);
                }
            }

            // 5. БОРДЮР КОВРА: двойная латунная кайма + золотой уголок.
            const float carpetCx = -0.10f, carpetCz = 0.15f;
            Hd::AddBox(mBrass, carpetCx, 0.020f, carpetCz - 2.19f, 6.42f, 0.006f, 0.03f, 0.0f, kTrimTile);
            Hd::AddBox(mBrass, carpetCx, 0.020f, carpetCz + 2.19f, 6.42f, 0.006f, 0.03f, 0.0f, kTrimTile);
            Hd::AddBox(mBrass, carpetCx - 3.19f, 0.020f, carpetCz, 0.03f, 0.006f, 4.42f, 0.0f, kTrimTile);
            Hd::AddBox(mBrass, carpetCx + 3.19f, 0.020f, carpetCz, 0.03f, 0.006f, 4.42f, 0.0f, kTrimTile);
            Hd::AddBox(mGold, carpetCx, 0.021f, carpetCz - 2.10f, 6.24f, 0.005f, 0.012f, 0.0f, kGoldTile);
            Hd::AddBox(mGold, carpetCx, 0.021f, carpetCz + 2.10f, 6.24f, 0.005f, 0.012f, 0.0f, kGoldTile);

            // 6. НИШИ В СТЕНАХ.
            //    Плоская стена с рейками всё ещё стена. Ниша с золотым
            //    поддоном и подсветкой по контуру даёт залу второй план —
            //    взгляду есть куда уйти за столом.
            for (int side = -1; side <= 1; side += 2) {
                for (int nz = -1; nz <= 1; nz += 2) {
                    const float z = 0.2f + (float)nz * 2.4f;
                    const float sx2 = (float)side * (wallXS - 0.18f);
                    // Поддон и рама ниши.
                    Hd::AddChamfer(mGold, sx2, 1.62f, z, 0.10f, 0.09f, 1.5f, 0.02f, kGoldTile);
                    Hd::AddBox(mBrass, sx2, 2.60f, z, 0.07f, 1.9f, 0.05f, 0.0f, kBrassTile);
                    Hd::AddBox(mBrass, sx2, 2.60f, z - 0.76f, 0.07f, 1.9f, 0.05f, 0.0f, kBrassTile);
                    Hd::AddBox(mBrass, sx2, 3.56f, z, 0.07f, 0.06f, 1.57f, 0.0f, kBrassTile);
                    Hd::AddBox(mBrass, sx2, 1.66f, z, 0.07f, 0.06f, 1.57f, 0.0f, kBrassTile);
                    // Световая линия внутри ниши (HDR-полоса, идёт в меш плафонов).
                    Hd::AddBox(mGlow, sx2 + (float)side * 0.03f, 3.50f, z, 0.02f, 0.03f, 1.4f, 0.0f, 0.5f);
                }
            }

            // 7. КАРНИЗ ПО ПЕРИМЕТРУ: тонкая латунная тяга под потолком.
            //    Замыкает «одежду» стены сверху, без неё буазери обрывается.
            Hd::AddBox(mBrass, 0.0f, 4.44f, wallZ, 17.3f, 0.03f, 0.03f, 0.0f, kBrassTile);
            Hd::AddBox(mBrass, wallXS, 4.44f, 0.2f, 0.03f, 0.03f, 13.7f, 0.0f, kBrassTile);
            Hd::AddBox(mBrass, -wallXS, 4.44f, 0.2f, 0.03f, 0.03f, 13.7f, 0.0f, kBrassTile);

            // Выгрузка: одна нода на материал. CustomGeometry с полной
            // структурой вершины (позиция, нормаль, UV, тангент), иначе PBR и
            // normal-map начнут считать освещение неправильно.
            auto emitMesh = [this](Hd::Mesh& mesh, Material* mat, const char* name, bool shadow) {
                if (mesh.Empty()) return;
                Node* n = casinoScene_->CreateChild(name);
                CustomGeometry* cg = n->CreateComponent<CustomGeometry>();
                cg->BeginGeometry(0, TRIANGLE_LIST);
                for (const Hd::Vertex& v : mesh.verts) {
                    cg->DefineVertex(Vector3(v.x, v.y, v.z));
                    cg->DefineNormal(Vector3(v.nx, v.ny, v.nz));
                    cg->DefineTexCoord(Vector2(v.u, v.v));
                    cg->DefineTangent(Vector4(v.tx, v.ty, v.tz, v.tw));
                    cg->DefineColor(Color::WHITE);
                }
                cg->Commit();
                cg->SetMaterial(mat ? mat : fallbackMat_);
                cg->SetCastShadows(shadow);
                // Диагностика батчинга: пакет идёт как ОДИН объект на материал,
                // и это надо честно показать в телеметрии F3.
                RegisterCasinoBatchItem(name, boxModel_, mat, Vector3::ZERO, Vector3::ONE,
                                        Quaternion::IDENTITY, shadow);
            };
            emitMesh(mBrass, brassMat,  "BeautyBrass", false);
            emitMesh(mMahog, mahogMat,  "BeautyMahogany", false);
            emitMesh(mGold,  goldMat,   "BeautyGold", false);
            emitMesh(mGlow,  neonGoldMat.Get(), "BeautySconceGlow", false);
        }
        // ===== КОНТАКТНЫЕ ТЕНИ ЗАЛА (не двигая композицию) =====
        // Стол, колонны и подиум «висели» над полом: солнечная тень ложится
        // далеко, а SSAO в казино не включается (он был бы лишним проходом
        // по экрану). Пятно под объектом — это геометрия, а не пост-эффект:
        // ноль проходов и ноль влияния на включённость пост-обработки.
        {
            Hd::Mesh spot;
            const float sy2 = 0.026f;   // выше ковра (0.014) и бордюра (0.021)
            // Под столом: пятно по его габариту 7.4 x 3.4.
            AddShadowBlob(spot, 0.0f, 0.0f, 4.05f, sy2);
            // Под колоннами (8 штук по периметру).
            for (int ci = 0; ci < 4; ++ci) {
                const float cz2 = -2.0f + (float)ci * 2.25f;
                for (int side = -1; side <= 1; side += 2) {
                    AddShadowBlob(spot, (float)side * 5.65f, cz2, 0.62f, sy2);
                }
            }
            EmitShadowBlobs(casinoScene_.Get(), spot, "CasinoContactShadows");
        }

        // Задняя неоновая VIP-арка и 5-лучевая корона «РОЯЛЬ» на задней стене
        addObj(nullptr, "BackNeonArchTop", Vector3(0.0f, 3.65f, 4.98f), Vector3(6.8f, 0.08f, 0.08f), boxModel_, casinoNeonSignMat_.Get(), Quaternion::IDENTITY, false);
        addObj(nullptr, "BackNeonArchL",   Vector3(-3.4f,2.05f, 4.98f), Vector3(0.08f, 3.25f,0.08f), boxModel_, neonCyanMat.Get(), Quaternion::IDENTITY, false);
        addObj(nullptr, "BackNeonArchR",   Vector3( 3.4f,2.05f, 4.98f), Vector3(0.08f, 3.25f,0.08f), boxModel_, neonRubyMat.Get(), Quaternion::IDENTITY, false);
        addObj(nullptr, "WallCrownBase",   Vector3(0.0f, 2.95f, 4.96f), Vector3(1.55f, 0.18f,0.12f), boxModel_, goldMat, Quaternion::IDENTITY, false);
        for (int wc = -2; wc <= 2; ++wc) {
            float wx = (float)wc * 0.34f;
            float wy = 3.22f + (2 - abs(wc)) * 0.09f;
            addObj(nullptr, "WallCrownTip", Vector3(wx, wy, 4.95f), Vector3(0.16f, 0.44f, 0.12f), coneModel_, neonGoldMat.Get(), Quaternion(0, 0, (float)(-wc * 8)), false);
        }

        // 6. Многоярусная золотая люстра VIP-зала сверху (вращается и сияет через BloomHDR!)
        casinoChandelierNode_ = SharedPtr<Node>(casinoScene_->CreateChild("CasinoChandelier"));
        casinoChandelierNode_->SetPosition(Vector3(0.0f, 3.85f, 0.05f));
        addObj(casinoChandelierNode_.Get(), "ChandStem", Vector3(0.0f, 0.55f, 0.0f), Vector3(0.14f, 1.10f, 0.14f), cylModel_, goldMat);
        addObj(casinoChandelierNode_.Get(), "ChandHub",  Vector3(0.0f, -0.05f, 0.0f), Vector3(0.55f, 0.24f, 0.55f), sphereModel_, goldMat);
        for (int cr = 0; cr < 12; ++cr) {
            float a = (float)cr * (6.283185f / 12.0f);
            float rx = sinf(a) * 1.15f, rz = cosf(a) * 1.15f;
            addObj(casinoChandelierNode_.Get(), "ChandArm",  Vector3(rx * 0.52f, -0.02f, rz * 0.52f), Vector3(0.04f, 0.04f, 1.12f), boxModel_, goldMat, Quaternion(0, a * 57.2958f, 0));
            addObj(casinoChandelierNode_.Get(), "ChandBulb", Vector3(rx, -0.14f, rz), Vector3(0.16f, 0.26f, 0.16f), sphereModel_, neonGoldMat.Get(), Quaternion::IDENTITY, false);
        }

        // 7. СТОЛ ЛУЧШЕЙ ВЕРСИИ (эксперимент 2026-12, второй заход).
        //    Игрок: «верни всё же старую лучшую комнату». Это та раскладка,
        //    что была до PR #44: 3.05 x 2.15, плотная сетка 3 x 12 у дилера,
        //    колесо в центре зала. Отличие от исходника одно — разметка
        //    ИНКРУСТИРОВАНА в сукно (1.2 мм), а не парит коробками на 8 мм.
        const float feltX = CasinoTable::kFeltX;
        const float feltZ = CasinoTable::kFeltZ;
        // Обод стола задан явными размерами (TableRim 3.85 x 2.60 против
        // сукна 3.05 x 2.15), поэтому kRailWidth из новой раскладки не нужен.

        // 7a. Основание — ровно как в старой комнате: две широкие ноги
        //     с золотыми башмаками, массивный обод и золотой кант по нему.
        addObj(nullptr, "TableLegL",     Vector3(-1.55f, 0.42f, 0.0f), Vector3(0.38f, 0.84f, 1.35f), boxModel_, mahogMat);
        addObj(nullptr, "TableLegR",     Vector3( 1.55f, 0.42f, 0.0f), Vector3(0.38f, 0.84f, 1.35f), boxModel_, mahogMat);
        addObj(nullptr, "TableLegGoldL", Vector3(-1.55f, 0.08f, 0.0f), Vector3(0.46f, 0.14f, 1.44f), boxModel_, goldMat);
        addObj(nullptr, "TableLegGoldR", Vector3( 1.55f, 0.08f, 0.0f), Vector3(0.46f, 0.14f, 1.44f), boxModel_, goldMat);
        addObj(nullptr, "TableRim",      Vector3(0.0f,   0.88f, 0.0f), Vector3(3.85f, 0.14f, 2.60f), boxModel_, mahogMat);
        addObj(nullptr, "TableGoldTrim", Vector3(0.0f,   0.92f, 0.0f), Vector3(3.64f, 0.08f, 2.40f), boxModel_, goldMat);
        // 7b. Сукно — вплотную к ободу, как в старой комнате: 3.52 x 2.28
        //     при ободе 3.85 x 2.60. Никаких брёвен-поручней поверх: в
        //     лучшей версии бортом служил сам обод с золотым кантом.
        addObj(nullptr, "TableFelt", Vector3(0.0f, 0.955f, 0.0f),
               Vector3(feltX + 0.47f, 0.04f, feltZ + 0.13f), boxModel_, feltInlayMat);

        // 7c. Разметка — ИНКРУСТАЦИЯ в сукно, а не коробки поверх.
        //     Плоские плитки стоят на 0.5 мм НАД сукном (раньше парили на 8 мм
        //     и читались как «доски»). Это главный фикс жалобы.
        for (int zone = 0; zone < Casino::kTableZoneCount; ++zone) {
            float hx = 0.0f, hz = 0.0f;
            CasinoTable::ZoneHalfSize(zone, hx, hz);
            const CasinoTable::Point c = CasinoTable::ZoneCenter(zone);
            Material* mat = zone == 0 ? zeroSectorMat.Get() :
                (Casino::TableZoneIsRed(zone) ? redSectorMat.Get() : blackSectorMat.Get());
            Node* cell = addObj(nullptr, "BetZone",
                Vector3(c.x, CasinoTable::kCellY, c.z),
                Vector3(hx * 2.0f, 0.0012f, hz * 2.0f), boxModel_, mat,
                Quaternion::IDENTITY, false);
            cell->SetVar("BetZone", zone + 1);
            TableLabel(casinoScene_, Casino::GetTableZones()[zone].label,
                       Vector3(c.x, CasinoTable::kCellY + 0.004f, c.z),
                       zone <= 36 ? 0.13f : 0.085f);
        }
        // Линии сетки: в лучшей версии раскладка была тесной, клетки 0.32 x
        // 0.09, и линии рисовались ПО ГРАНИЦАМ клеток, без отдельных констант.
        // Считаем их прямо из координат клеток — так они не разъедутся с
        // раскладкой при любой правке CasinoTable.h.
        {
            const CasinoTable::Point z1 = CasinoTable::ZoneCenter(1);    // 1-2-3
            const CasinoTable::Point z34 = CasinoTable::ZoneCenter(34);  // 34-35-36
            const float gridX0 = z1.x - 0.17f;
            const float gridX1 = z34.x + 0.17f;
            const float gridZ0 = CasinoTable::ZoneCenter(1).z - 0.045f;
            const float gridZ1 = CasinoTable::ZoneCenter(3).z + 0.045f;
            for (int r = 0; r <= 12; ++r) {
                const float gx = gridX0 + (float)r * 0.34f;
                addObj(nullptr, "FeltThread", Vector3(gx, CasinoTable::kCellY + 0.0006f, 0.0f),
                       Vector3(0.006f, 0.0010f, (gridZ1 - gridZ0) + 1.30f),
                       boxModel_, brassMat, Quaternion::IDENTITY, false);
            }
            for (int k = 0; k <= 3; ++k) {
                const float gz = gridZ0 + (float)k * 0.09f;
                addObj(nullptr, "FeltThread", Vector3((gridX0 + gridX1) * 0.5f,
                       CasinoTable::kCellY + 0.0006f, gz),
                       Vector3(gridX1 - gridX0, 0.0010f, 0.006f),
                       boxModel_, brassMat, Quaternion::IDENTITY, false);
            }
        }

        tableChip_ = SharedPtr<Node>(addObj(nullptr, "SelectedBetChip",
            Vector3(CasinoTable::ZoneCenter(0).x, CasinoTable::kChipY, CasinoTable::ZoneCenter(0).z),
            Vector3(0.075f, 0.025f, 0.075f), cylModel_, goldMat));
        tableChip_->SetEnabled(false);
        // Dedicated blackjack table beside the roulette: timber base, brass rail, felt.
        // Блэкджек — отдельный круглый стол в зале у правой стены. Раньше он
        // стоял вплотную к рулетке и декорации слипались в кучу.
        const float bjX = 3.30f, bjZ = 0.0f;
        addObj(nullptr, "BlackjackBase", Vector3(bjX, 0.45f, bjZ), Vector3(1.5f, 0.9f, 1.5f), cylModel_, mahogMat);
        addObj(nullptr, "BlackjackRail", Vector3(bjX, 0.94f, bjZ), Vector3(2.05f, 0.12f, 2.05f), cylModel_, brassMat);
        addObj(nullptr, "BlackjackFelt", Vector3(bjX, 0.985f, bjZ), Vector3(1.90f, 0.04f, 1.90f), cylModel_, feltInlayMat);
        TableLabel(casinoScene_, "BLACKJACK 3:2 • S17", Vector3(bjX, 1.006f, bjZ + 0.55f), 0.17f);
        blackjackCards_ = SharedPtr<Node>(casinoScene_->CreateChild("BlackjackCards"));

        // Стопки золотых 3D-слитков VIP-банка на краю стола
        for (int g = 0; g < 4; ++g) {
            float gx = 1.44f - (float)(g % 2) * 0.22f;
            float gy = 1.01f + (float)(g / 2) * 0.075f;
            addObj(nullptr, "GoldIngot", Vector3(gx, gy, 0.68f), Vector3(0.18f, 0.07f, 0.32f), boxModel_, goldMat, Quaternion(0, (float)(g * 9 - 10), 0));
        }

        // Золотой маркер «долли» (ставится на стол и светится при победе)
        casinoDollyNode_ = SharedPtr<Node>(casinoScene_->CreateChild("CasinoDolly"));
        casinoDollyNode_->SetPosition(Vector3(1.13f, 1.04f, 0.0f));
        addObj(casinoDollyNode_.Get(), "DollyBase", Vector3(0.0f, 0.0f, 0.0f),   Vector3(0.11f, 0.12f, 0.11f), cylModel_,    goldMat);
        addObj(casinoDollyNode_.Get(), "DollyTop",  Vector3(0.0f, 0.09f, 0.0f),  Vector3(0.13f, 0.06f, 0.13f), sphereModel_, neonGoldMat.Get(), Quaternion::IDENTITY, false);

        // 6 стопок цветных 3D-фишек игрока на столе (высота динамически зависит от ставки!)
        // ── Фишки 3D-стола ────────────────────────────────────────────────
        // ЖАЛОБА: «на 3D столе это не фишки, а хз что». Раньше это были
        // гладкие цилиндры одного цвета. Теперь у фишки есть ТЕКСТУРА:
        // тот же атлас CasinoChips.png, что в 2D-панели, натянутый на
        // цилиндр, — видны и насечки по борту, и светлый сектор сверху.
        auto loadChipAtlas = [&]() -> Texture2D* {
            return GetSubsystem<ResourceCache>()->GetResource<Texture2D>("Textures/UI/CasinoChips.png");
        };
        Texture2D* chipAtlas = loadChipAtlas();
        auto makeChipMat = [&](const Color& tint, int atlasIndex) -> SharedPtr<Material> {
            if (!chipAtlas) return MakePBR(tint, 0.28f, 0.10f);
            SharedPtr<Material> m(new Material(context_));
            Technique* tech = GetSubsystem<ResourceCache>()->GetResource<Technique>(
                "Techniques/Diff.xml");
            if (tech) m->SetTechnique(0, tech);
            m->SetTexture(TU_DIFFUSE, chipAtlas);
            // Атлас 384x64 = 6 ячеек по 64 px.
            //
            // ВАЖНО (это и была причина «на 3D столе не фишки»): в шейдере
            // Urho3D UOffset — это НЕ смещение, а МАСШТАБ:
            //     uv = texCoord.xy * cUOffset.xy + cUOffset.w
            // Поэтому, чтобы вырезать одну ячейку из шести, надо сжать
            // текстурные координаты в 6 раз и сдвинуть на index/6:
            //     xy = 1/6, w = index/6.
            // Старый код задавал xy = index/6 (т.е. ячейка 5 «растягивала»
            // всю текстуру в 5 раз), а w = 0 — все фишки показывали зону
            // атласа от нуля и выглядели мусором.
            m->SetShaderParameter("UOffset", Vector4(1.0f / 6.0f, 0.0f, 0.0f, (1.0f / 6.0f) * atlasIndex));
            m->SetShaderParameter("MatDiffColor", Vector4(tint.r_, tint.g_, tint.b_, 1.0f));
            return m;
        };
        // Порядок ячеек атласа: белая, красная, синяя, зелёная, фиолетовая, золотая.
        SharedPtr<Material> chipWhiteMat  = makeChipMat(Color(232, 236, 245), 0);
        SharedPtr<Material> chipRedMat    = makeChipMat(Color(198, 30, 38),   1);
        SharedPtr<Material> chipBlueMat   = makeChipMat(Color(40, 120, 214),  2);
        SharedPtr<Material> chipGreenMat  = makeChipMat(Color(26, 160, 84),   3);
        SharedPtr<Material> chipPurpleMat = makeChipMat(Color(150, 60, 200),  4);
        SharedPtr<Material> chipGoldMat   = makeChipMat(Color(210, 168, 74),  5);
        Material* chipMats[6] = {
            chipWhiteMat.Get(), chipRedMat.Get(), chipBlueMat.Get(),
            chipGreenMat.Get(), chipPurpleMat.Get(), chipGoldMat.Get()
        };
        // Ободок и лицо фишки. Ободок — та же латунь, но с лёгким блеском;
        // лицо — почти белая керамика с очень высокой шероховатостью, чтобы
        // не ловило блик прожектора (на столе фишки матовые).
        SharedPtr<Material> chipRimMat = hdCasinoGold_ ? SharedPtr<Material>(hdCasinoGold_->Clone())
                                                       : MakePBR(Color(196, 164, 92), 0.30f, 0.85f);
        if (hdCasinoGold_) {
            // Опять та же ловушка: Metallic ПРИБАВЛЯЕТСЯ к карте. 0.86 дал
            // metalness=1 и чёрный ободок фишки. Трогаем только оттенок.
            chipRimMat->SetShaderParameter("MatDiffColor", Vector4(1.00f, 0.94f, 0.80f, 1.0f));
            chipRimMat->SetShaderParameter("MatSpecColor", Vector4(0.36f, 0.30f, 0.22f, 64.0f));
        }
        // Лицо фишки — не «бумага 0.72», а чуть глянцевая керамика: у
        // настоящих фишек верх ловит блик и номинал читается.
        SharedPtr<Material> chipFaceMat = MakePBR(Color(242, 240, 232), 0.34f, 0.0f);

        // Материалы фишек живут столько же, сколько сцена: пул и депозитные
        // фишки ссылаются на них и после выхода из этой функции.
        casinoChipMats_.Clear();
        for (int m = 0; m < 6; ++m) casinoChipMats_.Push(SharedPtr<Material>(chipMats[m]));
        // ── Номиналы фишек:отдельный ТРЕЙ на борту, а не на поле ───────────
        // Раньше стопки-селектор лежали прямо на сукне: они закрывали клетки
        // и выглядели как «фишки, которые просто стоят не на ставке».
        // Теперь у каждого номинала свой лоток в борту стола, как в кассе:
        // фишки не на разметке, клик по лотку выбирает номинал.
        static const int kChipValsTray[6] = { 10, 25, 50, 100, 250, 500 };
        auto makeChip = [&](Node* parent, Material* faceMat, const char* label,
                            float cx, float cz, float y) {
            // Настоящая фишка: борт с насечками (атлас по кругу), верхний
            // кружок и латунный кант. Собрана из трёх цилиндров — дешевле
            // одной модели и видно с любого ракурса.
            addObj(parent, "ChipEdge", Vector3(cx, y, cz), Vector3(0.075f, 0.021f, 0.075f),
                   cylModel_, faceMat, Quaternion::IDENTITY, true);
            addObj(parent, "ChipRim", Vector3(cx, y + 0.0105f, cz), Vector3(0.079f, 0.0045f, 0.079f),
                   cylModel_, chipRimMat.Get(), Quaternion::IDENTITY, false);
            addObj(parent, "ChipFace", Vector3(cx, y + 0.0128f, cz), Vector3(0.055f, 0.0018f, 0.055f),
                   cylModel_, chipFaceMat.Get(), Quaternion::IDENTITY, false);
            // Номинал прямо на фишке: без него все фишки одинаковые
            // (игрок: «сделай разные фишки»). Ставим только в лотках —
            // 49 подписей на столе были бы лишним бюджетом Text3D.
            if (label && *label) {
                TableLabel(parent, label, Vector3(cx, y + 0.0148f, cz), 0.075f);
            }
        };
        // Лотки номиналов — ряд по переднему борту (сторона игрока), как в
        // кассе: фишки не лежат на разметке и не закрывают клетки. В лучшей
        // версии это были простые стопки вдоль борта — возвращаем их.
        for (int cs = 0; cs < 6; ++cs) {
            float x = -1.14f + (float)cs * 0.26f;
            float z = 1.02f;
            casinoChipStacks_[cs] = SharedPtr<Node>(casinoScene_->CreateChild("CasinoChipTray"));
            casinoChipStacks_[cs]->SetPosition(Vector3(x, 0.0f, z));
            // Четыре фишки в столбике — как в кассе, «на выбор».
            for (int disc = 0; disc < 4; ++disc) {
                // Подпись — только на верхней фишке столбика. Строка живёт
                // до конца итерации: CString() от временного объекта дал бы
                // висячий указатель.
                const String label = (disc == 3) ? String(kChipValsTray[cs]) : String();
                makeChip(casinoChipStacks_[cs].Get(), chipMats[cs],
                         label.Empty() ? nullptr : label.CString(), 0.0f, 0.0f,
                         0.952f + (float)disc * 0.022f);
            }
        }

        // Настоящая фишка = три цилиндра: борт с насечками (атлас), латунный
        // кант и керамическое лицо. Один плоский диск читался как «хз что».
        auto buildChipNode = [&](Node* parent, Material* faceMat) {
            addObj(parent, "ChipEdge", Vector3::ZERO, Vector3(0.075f, 0.021f, 0.075f),
                   cylModel_, faceMat, Quaternion::IDENTITY, true);
            addObj(parent, "ChipRim", Vector3(0.0f, 0.0105f, 0.0f), Vector3(0.079f, 0.0045f, 0.079f),
                   cylModel_, chipRimMat.Get(), Quaternion::IDENTITY, false);
            addObj(parent, "ChipFace", Vector3(0.0f, 0.0128f, 0.0f), Vector3(0.055f, 0.0018f, 0.055f),
                   cylModel_, chipFaceMat.Get(), Quaternion::IDENTITY, false);
        };

        // Летящие фишки: пул из 12 узлов. Игрок ставит фишку — она по дуге
        // летит из-под руки крупье на свою клетку.
        for (int fc = 0; fc < 12; ++fc) {
            Node* fly = casinoScene_->CreateChild("CasinoFlyingChip");
            fly->SetEnabled(false);
            buildChipNode(fly, chipMats[fc % 6]);
            casinoFlyingChips_.Push(SharedPtr<Node>(fly));
            casinoFlyingChipState_.Push(FlyingChip{});
        }

        // Депозитные фишки: по одной на каждую из 49 клеток стола. Летящая
        // фишка после приземления оставляет на клетке лежащую — раньше она
        // молча исчезала, и стол не показывал, куда игрок поставил.
        for (int dz = 0; dz < 49; ++dz) {
            Node* dep = casinoScene_->CreateChild("CasinoTableChip");
            dep->SetEnabled(false);
            const CasinoTable::Point c = CasinoTable::ZoneCenter(dz);
            dep->SetPosition(Vector3(c.x, CasinoTable::kChipY, c.z));
            // Клик по лежащей фишке = клик по её клетке: иначе фишка,
            // перекрывшая тонкую клетку, «съедала» повторную ставку.
            dep->SetVar("BetZone", dz + 1);
            buildChipNode(dep, chipMats[dz % 6]);
            casinoTableChips_.Push(SharedPtr<Node>(dep));
        }

        // 8. Настоящее 3D-колесо европейской рулетки (37 точных секторов + перегородки + дефлекторы + шарик!)
        casinoWheelHub_ = SharedPtr<Node>(casinoScene_->CreateChild("CasinoWheelHub"));
        // Колесо стоит прямо на сукне, слева от разметки — как в лучшей
        // версии. Чаша радиусом 0.87 не накрывает ни одной клетки ставок
        // (проверяет CasinoTable::WheelClearOfTable тестом).
        // Подиума нет: чаша «утоплена» в стол, как у настоящего крупье.
        casinoWheelHub_->SetPosition(Vector3(CasinoTable::kWheelX,
                                             CasinoTable::kWheelY,
                                             CasinoTable::kWheelZ));

        // ── Внешняя чаша: кольца, а НЕ сплошные диски ───────────────────────
        // ВОТ ГЛАВНАЯ ПРИЧИНА «жёлтого колеса без цифр»: раньше здесь стояли
        // полные диски радиусом 0.85 и 0.83 на высоте 0.06..0.14, а кольцо
        // лунок строилось на высоте 0.015. Диски физически накрывали карманы
        // вместе с номерами — сверху был виден только золотой круг.
        //
        // Теперь чаша — настоящие КОЛЬЦА с дыркой в центре (CustomGeometry):
        // лунки видны, шарик катится по дорожке снаружи, номера читаются.
        // Радиусы берутся из RouletteWheel3D.h, там же их проверяет тест.
        auto addRing = [&](const char* name, float rOuter, float rInner, float y,
                           float thickness, Material* mat) -> Node* {
            Node* n = casinoWheelHub_->CreateChild(name);
            n->SetPosition(Vector3(0.0f, y, 0.0f));
            n->SetScale(Vector3(1.0f, thickness, 1.0f));   // высота кольца
            auto* cg = n->CreateComponent<CustomGeometry>();
            cg->SetMaterial(mat ? mat : fallbackMat_);
            cg->BeginGeometry(0, TRIANGLE_LIST);
            const int kSeg = 72;
            for (int i = 0; i < kSeg; ++i) {
                const float a0 = (float)i * (6.283185f / (float)kSeg);
                const float a1 = (float)(i + 1) * (6.283185f / (float)kSeg);
                const float s0 = sinf(a0), c0 = cosf(a0), s1 = sinf(a1), c1 = cosf(a1);
                // Верхнее кольцо (нормаль вверх).
                cg->DefineVertex(Vector3(s0 * rInner, 0.5f, c0 * rInner));
                cg->DefineNormal(Vector3(0.0f, 1.0f, 0.0f));
                cg->DefineTexCoord(Vector2(0.0f, 0.0f));
                cg->DefineVertex(Vector3(s0 * rOuter, 0.5f, c0 * rOuter));
                cg->DefineNormal(Vector3(0.0f, 1.0f, 0.0f));
                cg->DefineTexCoord(Vector2(1.0f, 0.0f));
                cg->DefineVertex(Vector3(s1 * rOuter, 0.5f, c1 * rOuter));
                cg->DefineNormal(Vector3(0.0f, 1.0f, 0.0f));
                cg->DefineTexCoord(Vector2(1.0f, 1.0f));
                cg->DefineVertex(Vector3(s0 * rInner, 0.5f, c0 * rInner));
                cg->DefineNormal(Vector3(0.0f, 1.0f, 0.0f));
                cg->DefineTexCoord(Vector2(0.0f, 0.0f));
                cg->DefineVertex(Vector3(s1 * rOuter, 0.5f, c1 * rOuter));
                cg->DefineNormal(Vector3(0.0f, 1.0f, 0.0f));
                cg->DefineTexCoord(Vector2(1.0f, 1.0f));
                cg->DefineVertex(Vector3(s1 * rInner, 0.5f, c1 * rInner));
                cg->DefineNormal(Vector3(0.0f, 1.0f, 0.0f));
                cg->DefineTexCoord(Vector2(0.0f, 1.0f));
            }
            cg->Commit();
            return n;
        };

        // Порядок слоёв снизу вверх: юбка, корпус, борт (внешний), затем
        // дорожка шарика внутри борта. Дырка в центре у всех — барабан
        // с лунками проходит насквозь и остаётся на виду.
        addRing("BowlSkirt", Wheel3D::kSkirtR, Wheel3D::kSkirtR - 0.035f, 0.010f, 0.070f, wheelLacquerMat.Get());
        // Корпус чаши: широкое кольцо от борта к дорожке.
        addRing("BowlBody", Wheel3D::kBodyR, Wheel3D::kTrackR + 0.004f, 0.075f, 0.090f, wheelLacquerMat.Get());
        // Золотой обод по краю — тонкое кольцо, а не блин.
        addRing("BowlGoldRim", Wheel3D::kGoldRimR, Wheel3D::kGoldRimR - 0.022f, Wheel3D::kLipY, 0.012f, wheelGoldMat.Get());
        // Дорожка шарика: кольцо снаружи барабана, по нему катится шарик.
        addRing("BallTrack", Wheel3D::kTrackR, Wheel3D::kTrackR - 0.070f, Wheel3D::kTrackY, 0.024f, wheelLacquerMat.Get());
        // Внутренняя кромка дорожки — она же «ступенька» к барабану.
        addRing("TrackInner", Wheel3D::kTrackInnerR, Wheel3D::kDrumR - 0.010f, Wheel3D::kTrackY + 0.006f, 0.018f, wheelGoldDimMat.Get());

        // 8 ромбовидных золотых дефлекторов по внешнему треку (как на фото:
        // маленькие блики по борту, а не крупные «шипы»).
        for (int df = 0; df < 8; ++df) {
            float a = (float)df * (6.283185f / 8.0f);
            addObj(casinoWheelHub_.Get(), "Deflector", Vector3(sinf(a) * 0.715f, 0.140f, cosf(a) * 0.715f),
                   Vector3(0.062f, 0.016f, 0.030f), boxModel_, wheelGoldMat.Get(),
                   Quaternion(0, a * 57.2958f + 45.0f, 0));
        }

        // 8b. Анимированный маркер выпавшего сектора. Живёт на неподвижном
        // хабе (не на барабане), поэтому его угол — сразу мировой. На общем
        // виде почти невидим, в крупном плане — читаемое золотое кольцо с
        // нужным номером ровно над лункой шарика.
        casinoPocketMarker_ = SharedPtr<Node>(casinoWheelHub_->CreateChild("CasinoPocketMarker"));
        casinoPocketMarker_->SetEnabled(false);
        // Кольцо лежит на самом секторе: локальный Z — радиус 0.45, как у
        // лунок и у шарика. Маркер вращается целиком, поэтому кольцо всегда
        // оказывается ровно над нужным карманом.
        addObj(casinoPocketMarker_.Get(), "PocketRing",
               Vector3(0.0f, 0.038f, Wheel3D::kPocketR),
               Vector3(0.30f, 0.010f, 0.30f), cylModel_, neonGoldMat.Get());
        // Белая плашка-номер поверх кольца: издалека — точка, вблизи — метка.
        addObj(casinoPocketMarker_.Get(), "PocketPlate",
               Vector3(0.0f, 0.046f, Wheel3D::kPocketR),
               Vector3(0.062f, 0.006f, 0.062f), boxModel_, ivoryBallMat.Get());

        // ── Ювелирный обод: 24 «камня» по борту ────────────────────────────
        // Не гирлянда и не неон: тёплое золото, которое разгорается по мере
        // раскрутки колеса и гаснет, когда оно стоит. Издалека читается как
        // блики на латуни, вблизи — как инкрустация. Ровно тот эффект, ради
        // которого на дорогих колёсах делают полированный борт.
        casinoRimJewels_.Clear();
        const int kJewels = 24;
        for (int jw = 0; jw < kJewels; ++jw) {
            const float ja = (float)jw * (360.0f / (float)kJewels);
            float jx = 0.0f, jz = 0.0f;
            Wheel3D::PolarToXZ(Wheel3D::kLipR - 0.028f, ja, jx, jz);
            Node* jewel = addObj(casinoWheelHub_.Get(), "RimJewel",
                                 Vector3(jx, Wheel3D::kLipY + 0.004f, jz),
                                 Vector3(0.030f, 0.010f, 0.030f),
                                 sphereModel_, wheelGoldMat.Get(),
                                 Quaternion::IDENTITY, false);
            casinoRimJewels_.Push(SharedPtr<Node>(jewel));
        }

        // Вращающийся 37-секторный барабан рулетки!
        casinoWheelDrum_ = SharedPtr<Node>(casinoWheelHub_->CreateChild("CasinoWheelDrum"));
        // Барабан выше дорожки шарика: лунки стоят СНАРУЖИ борта по высоте,
        // поэтому их видно сверху и они не тонут в чаше.
        casinoWheelDrum_->SetPosition(Vector3(0.0f, Wheel3D::kTrackY - 0.030f, 0.0f));
        // Основание барабана — тоже кольцо (лунки идут по внешнему краю).
        {
            Node* base = casinoWheelDrum_->CreateChild("DrumPlate");
            auto* cg = base->CreateComponent<CustomGeometry>();
            cg->SetMaterial(wheelGoldDimMat.Get());
            cg->BeginGeometry(0, TRIANGLE_LIST);
            const float rIn = Wheel3D::kPocketR - Wheel3D::kPocketLen * 0.5f;
            const float rOut = Wheel3D::kDrumR;
            const int kSeg = 72;
            for (int i = 0; i < kSeg; ++i) {
                const float a0 = (float)i * (6.283185f / (float)kSeg);
                const float a1 = (float)(i + 1) * (6.283185f / (float)kSeg);
                const float s0 = sinf(a0), c0 = cosf(a0), s1 = sinf(a1), c1 = cosf(a1);
                cg->DefineVertex(Vector3(s0 * rIn, 0.0f, c0 * rIn));
                cg->DefineNormal(Vector3(0.0f, 1.0f, 0.0f));
                cg->DefineTexCoord(Vector2(0.0f, 0.0f));
                cg->DefineVertex(Vector3(s0 * rOut, 0.0f, c0 * rOut));
                cg->DefineNormal(Vector3(0.0f, 1.0f, 0.0f));
                cg->DefineTexCoord(Vector2(1.0f, 0.0f));
                cg->DefineVertex(Vector3(s1 * rOut, 0.0f, c1 * rOut));
                cg->DefineNormal(Vector3(0.0f, 1.0f, 0.0f));
                cg->DefineTexCoord(Vector2(1.0f, 1.0f));
                cg->DefineVertex(Vector3(s0 * rIn, 0.0f, c0 * rIn));
                cg->DefineNormal(Vector3(0.0f, 1.0f, 0.0f));
                cg->DefineTexCoord(Vector2(0.0f, 0.0f));
                cg->DefineVertex(Vector3(s1 * rOut, 0.0f, c1 * rOut));
                cg->DefineNormal(Vector3(0.0f, 1.0f, 0.0f));
                cg->DefineTexCoord(Vector2(1.0f, 1.0f));
                cg->DefineVertex(Vector3(s1 * rIn, 0.0f, c1 * rIn));
                cg->DefineNormal(Vector3(0.0f, 1.0f, 0.0f));
                cg->DefineTexCoord(Vector2(0.0f, 1.0f));
            }
            cg->Commit();
        }

        // ── Кольцо лунок: как на референсе, с НОМЕРАМИ в каждом кармане ──────
        // Раньше сектора были просто цветными брусками — отсюда и «хуйня».
        // Теперь у каждой из 37 лунок нарисован номер: белым на красном и
        // чёрном, тёмным на зелёном зеро. Текст лежит на небольшом наклоне
        // (как в настоящем колесе) и вращается вместе с барабаном.
        const float kPocketR    = Wheel3D::kPocketR;
        const float kPocketW    = Wheel3D::kPocketW;
        const float kPocketLen  = Wheel3D::kPocketLen;
        SharedPtr<Material> numWhiteMat = MakePBR(Color(250, 248, 244), 0.45f, 0.0f);
        SharedPtr<Material> numDarkMat  = MakePBR(Color(26, 26, 30),   0.45f, 0.0f);

        for (int s = 0; s < 37; ++s) {
            const int num = Casino::kEuropeanWheelOrder[s];
            const float angDeg = Casino::WheelSectorAngleDeg(s);
            const float angRad = angDeg * 0.01745329f;
            Material* sMat = (num == 0) ? zeroSectorMat.Get()
                                        : (Casino::IsRed(num) ? redSectorMat.Get() : blackSectorMat.Get());

            // Карман — трапеция: широкая у борта, узкая к центру. Прямоугольный
            // брусок читался как «цветная палка», а не как сектор колеса.
            {
                Node* pocketNode = casinoWheelDrum_->CreateChild("WheelPocket");
                pocketNode->SetRotation(Quaternion(0.0f, angDeg, 0.0f));
                auto* cg = pocketNode->CreateComponent<CustomGeometry>();
                cg->SetMaterial(sMat);
                cg->BeginGeometry(0, TRIANGLE_LIST);
                const float rOut = kPocketR + kPocketLen * 0.5f;
                const float rIn  = kPocketR - kPocketLen * 0.5f;
                const float halfOuter = (kPocketW * 0.5f) * 1.25f;   // шире снаружи
                const float halfInner = (kPocketW * 0.5f) * 0.72f;   // уже у центра
                const float yTop = 0.030f;
                // Четыре угла трапеции (в локальных координатах лунки:
                // X — по хорде, Z — по радиусу).
                const Vector3 q0(-halfOuter, yTop, rOut);
                const Vector3 q1( halfOuter, yTop, rOut);
                const Vector3 q2( halfInner, yTop, rIn);
                const Vector3 q3(-halfInner, yTop, rIn);
                auto tri = [&](const Vector3& a, const Vector3& b, const Vector3& c) {
                    const Vector3 n(0.0f, 1.0f, 0.0f);
                    cg->DefineVertex(a); cg->DefineNormal(n); cg->DefineTexCoord(Vector2(0.0f, 0.0f));
                    cg->DefineVertex(b); cg->DefineNormal(n); cg->DefineTexCoord(Vector2(1.0f, 0.0f));
                    cg->DefineVertex(c); cg->DefineNormal(n); cg->DefineTexCoord(Vector2(1.0f, 1.0f));
                };
                tri(q0, q1, q2);
                tri(q0, q2, q3);
                cg->Commit();
            }

            // Номер в кармане. Текст повёрнут на 90° вокруг X, поэтому его
            // локальная ось Y смотрит вверх, а строка идёт вдоль радиуса —
            // при повороте на angDeg цифры читаются «от центра к борту»,
            // ровно как на настоящем колесе.
            {
                Node* n = casinoWheelDrum_->CreateChild("PocketNumber");
                const float nr = Wheel3D::kNumberR;   // ближе к внешнему краю
                n->SetPosition(Vector3(sinf(angRad) * nr, Wheel3D::kNumberY, cosf(angRad) * nr));
                n->SetRotation(Quaternion(90.0f, angDeg, 0.0f));
                auto* t = n->CreateComponent<Text3D>();
                t->SetViewMask(2u);                     // не мешает кликам по столу
                t->SetFont(font_, 26);
                t->SetText(String(num));
                t->SetColor((num == 0) ? Color(0.10f, 0.34f, 0.18f, 1.0f)
                                       : Color(1.0f, 0.99f, 0.96f, 1.0f));
                t->SetAlignment(HA_CENTER, VA_CENTER);
                // Тёмная подложка под цифрой делает её читаемой на красном.
                if (num != 0) t->SetTextEffect(TE_STROKE);
                n->SetScale(0.052f);
            }

            // Золотая перегородка (fret) между карманами — тонкая, как на фото.
            const float divRad = angRad + (3.14159265f / 37.0f);
            Vector3 pDiv(sinf(divRad) * kPocketR, 0.034f, cosf(divRad) * kPocketR);
            addObj(casinoWheelDrum_.Get(), "PocketFret", pDiv,
                   Vector3(Wheel3D::kFretW, 0.034f, kPocketLen + 0.012f), boxModel_, wheelGoldMat.Get(),
                   Quaternion(0, angDeg + (180.0f / 37.0f), 0));
        }

        // ── Внутренний конус-«воронка» и точеный турет ────────────────────
        // Конус из двух ступеней: широкая воронка и узкая вставка. Один
        // конус выглядел как колпак, а не как точёная деталь.
        addObj(casinoWheelDrum_.Get(), "WheelFunnel", Vector3(0.0f, 0.075f, 0.0f), Vector3(0.62f, 0.16f, 0.62f), coneModel_, wheelGoldMat.Get());
        addObj(casinoWheelDrum_.Get(), "FunnelCollar", Vector3(0.0f, 0.038f, 0.0f), Vector3(0.30f, 0.048f, 0.30f), cylModel_, wheelGoldMat.Get());
        // Рёбра воронки — золотые спицы, дающие блики при вращении.
        for (int sp = 0; sp < 8; ++sp) {
            const float sa = (float)sp * (6.283185f / 8.0f);
            addObj(casinoWheelDrum_.Get(), "FunnelRib",
                   Vector3(sinf(sa) * 0.235f, 0.075f, cosf(sa) * 0.235f),
                   Vector3(0.012f, 0.070f, 0.012f), boxModel_, wheelGoldDimMat.Get(),
                   Quaternion(0, sa * 57.2958f, 0));
        }

        casinoWheelTurret_ = SharedPtr<Node>(casinoWheelDrum_->CreateChild("WheelTurret"));
        casinoWheelTurret_->SetPosition(Vector3(0.0f, 0.145f, 0.0f));
        // Ступенчатая башенка: три диска + шпиль, как точеный латунный турет.
        addObj(casinoWheelTurret_.Get(), "TurretBase",  Vector3(0.0f, 0.000f, 0.0f), Vector3(0.115f, 0.030f, 0.115f), cylModel_, wheelGoldMat.Get());
        addObj(casinoWheelTurret_.Get(), "TurretNeck",  Vector3(0.0f, 0.032f, 0.0f), Vector3(0.070f, 0.045f, 0.070f), cylModel_, wheelGoldMat.Get());
        addObj(casinoWheelTurret_.Get(), "TurretHead",  Vector3(0.0f, 0.072f, 0.0f), Vector3(0.090f, 0.038f, 0.090f), cylModel_, wheelGoldMat.Get());
        addObj(casinoWheelTurret_.Get(), "TurretSpire", Vector3(0.0f, 0.118f, 0.0f), Vector3(0.040f, 0.062f, 0.040f), coneModel_, wheelGoldMat.Get());
        // Четыре луча-ручки: вращать колесо руками (декоративно, но читаемо).
        addObj(casinoWheelTurret_.Get(), "TurretBarA",  Vector3(0.0f, 0.030f, 0.0f), Vector3(0.44f, 0.020f, 0.020f), boxModel_, wheelGoldMat.Get());
        addObj(casinoWheelTurret_.Get(), "TurretBarB",  Vector3(0.0f, 0.030f, 0.0f), Vector3(0.020f, 0.020f, 0.44f), boxModel_, wheelGoldMat.Get());
        for (int tk = 0; tk < 4; ++tk) {
            const float ta = (float)tk * 1.570796f;
            addObj(casinoWheelTurret_.Get(), "TurretKnob",
                   Vector3(sinf(ta) * 0.215f, 0.030f, cosf(ta) * 0.215f),
                   Vector3(0.048f, 0.048f, 0.048f), sphereModel_, wheelGoldMat.Get());
        }

        // Физичный 3D хромированный шарик рулетки
        casinoBallPivot_ = SharedPtr<Node>(casinoWheelHub_->CreateChild("CasinoBallPivot"));
        casinoBallPivot_->SetPosition(Vector3(0.0f, Wheel3D::kBallTrackY, 0.0f));
        casinoBallNode_ = SharedPtr<Node>(addObj(casinoBallPivot_.Get(), "CasinoBall3D",
            Vector3(0.0f, Wheel3D::kBallPocketY - Wheel3D::kBallTrackY, Wheel3D::kBallPocketRadius),
            Vector3(Wheel3D::kBallR * 2.0f, Wheel3D::kBallR * 2.0f, Wheel3D::kBallR * 2.0f),
            sphereModel_, ivoryBallMat.Get()));

        // 9. 3D Кочет-Крупье «Дон Чикено» за столом (чёрный смокинг, красная бабочка, монокль и зелёный козырёк!)
        casinoRoosterNode_ = SharedPtr<Node>(casinoScene_->CreateChild("CasinoCroupier"));
        casinoRoosterNode_->SetPosition(Vector3(0.18f, 1.32f, 1.36f));
        casinoRoosterNode_->SetRotation(Quaternion(0.0f, 180.0f, 0.0f));

        addObj(casinoRoosterNode_.Get(), "CroupierTorso",  Vector3(0.0f, -0.05f, 0.0f),  Vector3(0.68f, 0.72f, 0.62f), sphereModel_, tuxMat.Get());
        addObj(casinoRoosterNode_.Get(), "CroupierShirt",  Vector3(0.0f, 0.02f, 0.24f),  Vector3(0.28f, 0.44f, 0.16f), boxModel_,    shirtMat.Get());
        addObj(casinoRoosterNode_.Get(), "BowtieL",        Vector3(-0.07f, 0.20f, 0.30f),Vector3(0.12f, 0.07f, 0.05f), coneModel_,   bowtieMat.Get(), Quaternion(0, 0, -90));
        addObj(casinoRoosterNode_.Get(), "BowtieR",        Vector3( 0.07f, 0.20f, 0.30f),Vector3(0.12f, 0.07f, 0.05f), coneModel_,   bowtieMat.Get(), Quaternion(0, 0,  90));

        casinoRoosterWingL_ = SharedPtr<Node>(casinoRoosterNode_->CreateChild("CroupierWingL"));
        casinoRoosterWingL_->SetPosition(Vector3(-0.36f, 0.04f, 0.04f));
        addObj(casinoRoosterWingL_.Get(), "WingLMesh", Vector3(-0.08f, -0.10f, 0.05f), Vector3(0.20f, 0.48f, 0.34f), sphereModel_, tuxMat.Get(), Quaternion(0, 0, 18));

        casinoRoosterWingR_ = SharedPtr<Node>(casinoRoosterNode_->CreateChild("CroupierWingR"));
        casinoRoosterWingR_->SetPosition(Vector3(0.36f, 0.04f, 0.04f));
        addObj(casinoRoosterWingR_.Get(), "WingRMesh", Vector3(0.08f, -0.10f, 0.05f), Vector3(0.20f, 0.48f, 0.34f), sphereModel_, tuxMat.Get(), Quaternion(0, 0, -18));

        casinoRoosterHead_ = SharedPtr<Node>(casinoRoosterNode_->CreateChild("CroupierHead"));
        casinoRoosterHead_->SetPosition(Vector3(0.0f, 0.46f, 0.10f));
        addObj(casinoRoosterHead_.Get(), "HeadSphere", Vector3(0.0f, 0.0f, 0.0f),      Vector3(0.44f, 0.42f, 0.44f), sphereModel_, casinoRoosterMoodMat_.Get());
        addObj(casinoRoosterHead_.Get(), "Beak",       Vector3(0.0f, -0.04f, 0.25f),   Vector3(0.11f, 0.09f, 0.22f), coneModel_,   beakMat.Get(), Quaternion(95, 0, 0));
        addObj(casinoRoosterHead_.Get(), "Wattle",     Vector3(0.0f, -0.15f, 0.18f),   Vector3(0.10f, 0.14f, 0.08f), sphereModel_, combMat.Get());
        addObj(casinoRoosterHead_.Get(), "Comb1",      Vector3(0.0f, 0.23f, 0.05f),    Vector3(0.08f, 0.18f, 0.11f), sphereModel_, combMat.Get());
        addObj(casinoRoosterHead_.Get(), "Comb2",      Vector3(0.0f, 0.25f, -0.05f),   Vector3(0.08f, 0.20f, 0.11f), sphereModel_, combMat.Get());
        addObj(casinoRoosterHead_.Get(), "EyeL",       Vector3(-0.13f, 0.05f, 0.18f),  Vector3(0.07f, 0.07f, 0.05f), sphereModel_, eyeMat.Get());
        addObj(casinoRoosterHead_.Get(), "EyeR",       Vector3( 0.13f, 0.05f, 0.18f),  Vector3(0.07f, 0.07f, 0.05f), sphereModel_, eyeMat.Get());
        // Золотой монокль на правом глазу + козырёк крупье
        addObj(casinoRoosterHead_.Get(), "MonocleRim", Vector3(0.13f, 0.05f, 0.21f),   Vector3(0.11f, 0.11f, 0.02f), cylModel_,    goldMat, Quaternion(90, 0, 0));
        addObj(casinoRoosterHead_.Get(), "VisorBand",  Vector3(0.0f, 0.13f, 0.0f),     Vector3(0.47f, 0.05f, 0.47f), cylModel_,    goldMat);
        addObj(casinoRoosterHead_.Get(), "VisorPeak",  Vector3(0.0f, 0.12f, 0.26f),    Vector3(0.38f, 0.02f, 0.24f), boxModel_,    visorMat.Get(), Quaternion(16, 0, 0), false);

        // 10. Гигантский 3D Игровой Автомат «ROOSTER ROYAL 777» слева у витрины (для [TAB])
        casinoSlotMachineNode_ = SharedPtr<Node>(casinoScene_->CreateChild("CasinoSlot777"));
        casinoSlotMachineNode_->SetPosition(Vector3(-3.35f, 0.0f, 0.65f));
        casinoSlotMachineNode_->SetRotation(Quaternion(0.0f, 44.0f, 0.0f));

        // Пьедестал, туловище махагони, золотые колонны и витрина барабанов
        addObj(casinoSlotMachineNode_.Get(), "SlotPedestal", Vector3(0.0f, 0.46f, 0.0f),  Vector3(1.75f, 0.92f, 1.15f), boxModel_, mahogMat);
        addObj(casinoSlotMachineNode_.Get(), "SlotBody",     Vector3(0.0f, 1.50f, 0.06f), Vector3(1.66f, 1.24f, 0.96f), boxModel_, mahogMat);
        addObj(casinoSlotMachineNode_.Get(), "SlotTray",     Vector3(0.0f, 0.88f, -0.56f),Vector3(1.42f, 0.18f, 0.34f), boxModel_, goldMat);
        addObj(casinoSlotMachineNode_.Get(), "SlotFrameL",   Vector3(-0.78f, 1.50f, -0.44f),Vector3(0.12f, 1.28f, 0.14f), boxModel_, goldMat);
        addObj(casinoSlotMachineNode_.Get(), "SlotFrameR",   Vector3( 0.78f, 1.50f, -0.44f),Vector3(0.12f, 1.28f, 0.14f), boxModel_, goldMat);
        addObj(casinoSlotMachineNode_.Get(), "SlotFrameT",   Vector3( 0.0f,  2.14f, -0.44f),Vector3(1.68f, 0.14f, 0.16f), boxModel_, goldMat);
        addObj(casinoSlotMachineNode_.Get(), "SlotFrameB",   Vector3( 0.0f,  0.96f, -0.44f),Vector3(1.68f, 0.12f, 0.16f), boxModel_, goldMat);
        addObj(casinoSlotMachineNode_.Get(), "SlotGlass",    Vector3( 0.0f,  1.56f, -0.46f),Vector3(1.36f, 0.78f, 0.02f), boxModel_, glassFaceMat.Get(), Quaternion::IDENTITY, false);
        addObj(casinoSlotMachineNode_.Get(), "SlotPayLineL", Vector3(-0.70f, 1.56f, -0.44f),Vector3(0.08f, 0.04f, 0.08f), coneModel_, neonRubyMat.Get(), Quaternion(0, 0, -90), false);
        addObj(casinoSlotMachineNode_.Get(), "SlotPayLineR", Vector3( 0.70f, 1.56f, -0.44f),Vector3(0.08f, 0.04f, 0.08f), coneModel_, neonRubyMat.Get(), Quaternion(0, 0,  90), false);

        // Верхняя корона-шапка и сияющие цифры «777» сверху автомата
        addObj(casinoSlotMachineNode_.Get(), "SlotTopBox", Vector3(0.0f, 2.46f, -0.10f), Vector3(1.38f, 0.50f, 0.62f), boxModel_, mahogMat);
        addObj(casinoSlotMachineNode_.Get(), "SlotTopRim", Vector3(0.0f, 2.46f, -0.42f), Vector3(1.30f, 0.42f, 0.05f), boxModel_, goldMat);
        for (int s7 = -1; s7 <= 1; ++s7) {
            float sx = (float)s7 * 0.28f;
            addObj(casinoSlotMachineNode_.Get(), "TopSevenBar", Vector3(sx, 2.54f, -0.46f), Vector3(0.18f, 0.05f, 0.04f), boxModel_, neonGoldMat.Get(), Quaternion::IDENTITY, false);
            addObj(casinoSlotMachineNode_.Get(), "TopSevenLeg", Vector3(sx + 0.02f, 2.42f, -0.46f), Vector3(0.055f, 0.22f, 0.04f), boxModel_, neonRubyMat.Get(), Quaternion(0, 0, -24), false);
        }

        // 10 мигающих HDR-лампочек по бокам автомата 777
        casinoSlotBeaconMats_.Clear();
        for (int lb = 0; lb < 10; ++lb) {
            SharedPtr<Material> bm = MakeHDRGlow(Color(2.4f, 1.8f, 0.4f, 1.0f));
            casinoSlotBeaconMats_.Push(bm);
            float side = (lb < 5) ? -0.78f : 0.78f;
            float ly = 1.12f + (float)(lb % 5) * 0.21f;
            addObj(casinoSlotMachineNode_.Get(), "SlotBeacon", Vector3(side, ly, -0.52f), Vector3(0.08f, 0.08f, 0.08f), sphereModel_, bm.Get(), Quaternion::IDENTITY, false);
        }

        // Выигрышная линия и нимбы: единственный «настоящий» ответ на вопрос
        // «что выиграло». Раньше в 3D вообще не было ни линии, ни подсветки.
        casinoWinLineMat_ = MakeHDRGlow(Color(0.0f, 0.0f, 0.0f, 1.0f));
        casinoWinLineNode_ = SharedPtr<Node>(addObj(casinoSlotMachineNode_.Get(), "SlotWinLine",
            Vector3(0.0f, 1.56f, -0.46f), Vector3(1.40f, 0.028f, 0.02f), boxModel_,
            casinoWinLineMat_.Get(), Quaternion::IDENTITY, false));
        casinoWinLineNode_->SetEnabled(false);
        for (int k = 0; k < 3; ++k) {
            casinoDrumWinGlowMat_[k] = MakeHDRGlow(Color(0.0f, 0.0f, 0.0f, 1.0f));
            casinoDrumWinGlow_[k] = SharedPtr<Node>(addObj(casinoSlotMachineNode_.Get(), "SlotDrumWinGlow",
                Vector3(-0.40f + (float)k * 0.40f, 1.90f, -0.30f), Vector3(0.26f, 0.05f, 0.26f), cylModel_,
                casinoDrumWinGlowMat_[k].Get(), Quaternion::IDENTITY, false));
            casinoDrumWinGlow_[k]->SetEnabled(false);
        }

        // Россыпь золотых монет в лотке автомата
        for (int tc = 0; tc < 9; ++tc) {
            float cx = -0.44f + (float)tc * 0.11f;
            float cz = -0.56f + ((tc % 2) ? 0.04f : -0.04f);
            addObj(casinoSlotMachineNode_.Get(), "TrayCoin", Vector3(cx, 0.98f, cz), Vector3(0.11f, 0.025f, 0.11f), cylModel_, goldMat, Quaternion((float)(tc * 11), 0, (float)(tc * 7)));
        }

        // 3 настоящих 6-гранных вращающихся 3D-барабана с объёмными эмблемами 6 символов
        for (int k = 0; k < 3; ++k) {
            casinoSlotDrum_[k] = SharedPtr<Node>(casinoSlotMachineNode_->CreateChild("CasinoSlotDrum"));
            casinoSlotDrum_[k]->SetPosition(Vector3(-0.40f + (float)k * 0.40f, 1.56f, -0.18f));
            addObj(casinoSlotDrum_[k].Get(), "DrumCyl", Vector3(0.0f, 0.0f, 0.0f), Vector3(0.50f, 0.30f, 0.50f), cylModel_, drumBaseMat.Get(), Quaternion(0, 0, 90));
            addObj(casinoSlotDrum_[k].Get(), "DrumRingL", Vector3(-0.155f, 0.0f, 0.0f), Vector3(0.52f, 0.025f, 0.52f), cylModel_, goldMat, Quaternion(0, 0, 90));
            addObj(casinoSlotDrum_[k].Get(), "DrumRingR", Vector3( 0.155f, 0.0f, 0.0f), Vector3(0.52f, 0.025f, 0.52f), cylModel_, goldMat, Quaternion(0, 0, 90));

            for (int sym = 0; sym < Casino::SYM_COUNT; ++sym) {
                Node* face = casinoSlotDrum_[k]->CreateChild("SlotFace");
                face->SetRotation(Quaternion(-(float)sym * 60.0f, 0.0f, 0.0f));
                const float rFace = -0.255f;
                switch (sym) {
                    case Casino::SYM_CHERRY:
                        addObj(face, "SymCherryL", Vector3(-0.045f, -0.03f, rFace), Vector3(0.085f, 0.085f, 0.05f), sphereModel_, neonRubyMat.Get(), Quaternion::IDENTITY, false);
                        addObj(face, "SymCherryR", Vector3( 0.045f, -0.03f, rFace), Vector3(0.085f, 0.085f, 0.05f), sphereModel_, neonRubyMat.Get(), Quaternion::IDENTITY, false);
                        addObj(face, "SymStem",    Vector3( 0.0f,    0.04f, rFace), Vector3(0.022f, 0.09f,  0.022f),boxModel_,   neonEmeraldMat.Get(), Quaternion::IDENTITY, false);
                        break;
                    case Casino::SYM_ROOSTER:
                        addObj(face, "SymRoostBody", Vector3(0.0f, -0.01f, rFace), Vector3(0.11f, 0.11f, 0.06f), sphereModel_, goldMat, Quaternion::IDENTITY, false);
                        addObj(face, "SymRoostComb", Vector3(0.0f,  0.07f, rFace), Vector3(0.05f, 0.07f, 0.04f), sphereModel_, combMat.Get(), Quaternion::IDENTITY, false);
                        addObj(face, "SymRoostBeak", Vector3(0.05f, 0.01f, rFace - 0.02f), Vector3(0.05f, 0.04f, 0.06f), coneModel_, beakMat.Get(), Quaternion(0, 0, -90), false);
                        break;
                    case Casino::SYM_DIAMOND:
                        addObj(face, "SymDiamond", Vector3(0.0f, 0.0f, rFace), Vector3(0.12f, 0.12f, 0.06f), boxModel_, neonCyanMat.Get(), Quaternion(0, 0, 45), false);
                        break;
                    case Casino::SYM_STAR:
                        addObj(face, "SymStarA", Vector3(0.0f, 0.0f, rFace), Vector3(0.13f, 0.13f, 0.05f), boxModel_, neonGoldMat.Get(), Quaternion::IDENTITY, false);
                        addObj(face, "SymStarB", Vector3(0.0f, 0.0f, rFace), Vector3(0.13f, 0.13f, 0.05f), boxModel_, neonGoldMat.Get(), Quaternion(0, 0, 45), false);
                        break;
                    case Casino::SYM_CROWN:
                        addObj(face, "SymCrownBase", Vector3(0.0f, -0.04f, rFace), Vector3(0.16f, 0.045f, 0.05f), boxModel_, goldMat, Quaternion::IDENTITY, false);
                        for (int ct = -1; ct <= 1; ++ct)
                            addObj(face, "SymCrownTip", Vector3((float)ct * 0.055f, 0.02f, rFace), Vector3(0.045f, 0.08f, 0.045f), coneModel_, neonGoldMat.Get(), Quaternion::IDENTITY, false);
                        break;
                    case Casino::SYM_SEVEN:
                    default:
                        addObj(face, "SymSevenTop", Vector3(0.0f, 0.065f, rFace - 0.01f), Vector3(0.16f, 0.048f, 0.05f), boxModel_, neonRubyMat.Get(), Quaternion::IDENTITY, false);
                        addObj(face, "SymSevenLeg", Vector3(0.015f, -0.015f, rFace - 0.01f), Vector3(0.055f, 0.16f, 0.05f), boxModel_, neonGoldMat.Get(), Quaternion(0, 0, -24), false);
                        break;
                }
            }
            casinoSlotDrum_[k]->SetRotation(Quaternion(casinoSlotAngle_[k], 0.0f, 0.0f));
        }

        // 3D Рычаг «однорукого бандита» справа с красным шаром
        casinoSlotLever_ = SharedPtr<Node>(casinoSlotMachineNode_->CreateChild("CasinoSlotLever"));
        casinoSlotLever_->SetPosition(Vector3(0.92f, 1.25f, 0.0f));
        addObj(casinoSlotLever_.Get(), "LeverMount", Vector3(-0.04f, 0.0f, 0.0f), Vector3(0.12f, 0.22f, 0.22f), cylModel_, goldMat, Quaternion(0, 0, 90));
        addObj(casinoSlotLever_.Get(), "LeverArm",   Vector3(0.05f, 0.36f, 0.0f), Vector3(0.055f, 0.72f, 0.055f), cylModel_, chromeMat);
        addObj(casinoSlotLever_.Get(), "LeverKnob",  Vector3(0.05f, 0.76f, 0.0f), Vector3(0.20f, 0.20f, 0.20f), sphereModel_, redSectorMat.Get());

        // 11. Кольцевой пул из 64 3D-монет и искр салюта (0 аллокаций в рантайме!)
        casino3DFxPool_.Clear();
        casino3DFxCursor_ = 0;
        for (int i = 0; i < 64; ++i) {
            Casino3DFxMote m;
            bool isCoin = (i % 2 == 0);
            m.kind_ = isCoin ? 0 : 1;
            m.mat_ = isCoin ? SharedPtr<Material>(goldMat->Clone()) : MakeHDRGlow(Color(2.6f, 2.0f, 0.45f, 1.0f));
            m.node_ = SharedPtr<Node>(casinoScene_->CreateChild("CasinoFxMote"));
            m.node_->SetEnabled(false);
            StaticModel* sm = m.node_->CreateComponent<StaticModel>();
            sm->SetModel(isCoin ? (cylModel_ ? cylModel_ : boxModel_) : (sphereModel_ ? sphereModel_ : boxModel_));
            sm->SetMaterial(m.mat_.Get());
            sm->SetCastShadows(false);
            casino3DFxPool_.Push(m);
        }
    }

    void SpawnCasino3DParticle(const Vector3& pos, const Vector3& vel, float ttl, float sz, int kind) {
        if (casino3DFxPool_.Empty()) return;
        Casino3DFxMote& m = casino3DFxPool_[casino3DFxCursor_];
        casino3DFxCursor_ = (casino3DFxCursor_ + 1) % (int)casino3DFxPool_.Size();
        m.pos_ = pos;
        m.vel_ = vel;
        m.life_ = 0.0f;
        m.ttl_ = Max(0.25f, ttl);
        m.baseScale_ = sz;
        m.spin_ = (float)((RandMod(420)) - 210);
        m.kind_ = kind;
        m.active_ = true;
        if (m.node_) {
            m.node_->SetPosition(pos);
            m.node_->SetScale(kind == 0 ? Vector3(sz, sz * 0.25f, sz) : Vector3::ONE * sz);
            m.node_->SetEnabled(true);
        }
    }

    void SpawnCasinoJackpotBurst(const Vector3& center, int count, bool bigWin) {
        for (int i = 0; i < count; ++i) {
            float a = ((float)i / Max(1, count)) * 6.283185f + ((float)(RandMod(40))) * 0.02f;
            float spd = (bigWin ? 2.4f : 1.4f) + ((float)(RandMod(100))) * 0.015f;
            Vector3 vel(cosf(a) * spd, (bigWin ? 4.2f : 2.9f) + ((float)(RandMod(100))) * 0.02f, sinf(a) * spd);
            Vector3 p = center + Vector3(((float)(RandMod(60)) - 30) * 0.01f, 0.05f, ((float)(RandMod(60)) - 30) * 0.01f);
            SpawnCasino3DParticle(p, vel, bigWin ? 1.85f : 1.25f, (i % 2 == 0) ? 0.11f : 0.06f, (i % 2 == 0) ? 0 : 1);
        }
    }

    static float CasinoEaseOutCubic(float t) {
        const float remaining = 1.0f - Clamp(t, 0.0f, 1.0f);
        return 1.0f - remaining * remaining * remaining;
    }

    void UpdateCasino3DScene(float dt) {
        if (!casinoScene_) return;
        float pbr = (gfxQualityIdx_ >= 2) ? 6.5f : 1.18f;

        // 1. Плавный перелёт камеры между Рулеткой и 3D Одноруким Бандитом 777
        float targetBlend = casinoSlotsMode_ ? 1.0f : 0.0f;
        casinoCamModeBlend_ = Lerp(casinoCamModeBlend_, targetBlend, Clamp(dt * 4.2f, 0.0f, 1.0f));
        if (casinoCamNode_) {
            bool ballSuspense = (!casinoSlotsMode_ && casinoSpinTimer_ > 0.0f && casinoSpinTimer_ < 1.2f);
            bool slotSuspense = (casinoSlotsMode_ && casinoSpinTimer_ > 0.0f && casinoSpinTimer_ < 0.75f && slotPendingReels_[0] == slotPendingReels_[1]);
            // Камера — со стороны игрока, стол вытянут в +X. Раньше она стояла
            // вплотную (2.85 м) к квадратному столу; теперь отодвинута так,
            // чтобы в кадр влезли и разметка, и колесо на подиуме у дилера.
            // СТАРЫЙ ОБЗОР (эксперимент 2026-12). Игрок: «верни старый обзор».
            // Камера стоит со стороны дилера, в 2.85 м от стола, и смотрит
            // навстречу игроку — именно этот ракурс был до PR #44 и читался
            // лучше: колесо крупным планом слева, разметка уходит вглубь.
            Vector3 rCam(0.14f + sinf(timeAcc_ * 0.45f) * 0.08f,
                         ballSuspense ? 2.02f : 2.34f,
                         ballSuspense ? -2.30f : -2.85f);
            Vector3 rLook(-0.08f, 1.04f, 0.12f);
            Vector3 sCam(-1.62f + sinf(timeAcc_ * 0.50f) * 0.04f,
                         slotSuspense ? 1.62f : 1.72f,
                         slotSuspense ? -0.95f : -1.25f);
            Vector3 sLook(-3.35f, 1.64f, 0.58f);

            Vector3 cp = rCam.Lerp(sCam, casinoCamModeBlend_);
            Vector3 lp = rLook.Lerp(sLook, casinoCamModeBlend_);
            if (blackjackMode_) { cp = Vector3(3.30f, 2.80f, -2.10f); lp = Vector3(3.30f, 0.98f, 0.0f); }
            cp = lp + Quaternion(0, miniOrbit_, 0) * (cp - lp);

            // ── Крупный план рулетки ──────────────────────────────────────
            // Наводка: цель — мировой угол выпавшего сектора, камера доводится
            // к ней плавно, поэтому подлёт не даёт рывка при скачке колеса.
            if (casinoCineActive_ && !casinoSlotsMode_ && !blackjackMode_) {
                const float aimDeg = CasinoCine::WrapDeg360(casinoWheelAngle_ +
                    Casino::WheelSectorAngleDeg(casinoBallTargetSector_));
                if (!casinoCineAimValid_) {
                    casinoCineAimDeg_ = aimDeg;
                    casinoCineAimValid_ = true;
                } else {
                    casinoCineAimDeg_ = CasinoCine::ApproachAngleDeg(
                        casinoCineAimDeg_, aimDeg, dt * 3.6f);
                }
            } else {
                casinoCineAimValid_ = false;
            }
            // Камера подлетает к колесу, едет над выпавшим сектором и потом
            // возвращается в полный вид зала. Вся кинематика — CasinoCine.
            if (casinoCineActive_ && !casinoSlotsMode_ && !blackjackMode_) {
                const CasinoCine::Frame cf =
                    CasinoCine::Eval(casinoCineT_, casinoCineSpin_);
                if (cf.finished || cf.closeUp <= 0.001f) {
                    if (cf.finished) casinoCineActive_ = false;
                    casinoCineFov_ = 0.0f;
                } else {
                    // Угол наводки уже приведён к 0..360 и сглажен выше.
                    const float sectorRad = casinoCineAimDeg_ * 0.01745329f;
                    CasinoCine::Camera base;
                    base.pos = CasinoCine::MakeV3(cp.x_, cp.y_, cp.z_);
                    base.look = CasinoCine::MakeV3(lp.x_, lp.y_, lp.z_);
                    const CasinoCine::V3 wheel = CasinoCine::MakeV3(
                        CasinoTable::kWheelX, CasinoTable::kWheelY, CasinoTable::kWheelZ);
                    const CasinoCine::Camera mixed =
                        CasinoCine::CameraFor(base, wheel, sectorRad, cf);
                    cp = Vector3(mixed.pos.x, mixed.pos.y, mixed.pos.z);
                    lp = Vector3(mixed.look.x, mixed.look.y, mixed.look.z);
                    // Высота крупного плана (0.62 м над колесом) всегда выше
                    // камеры зала по дуге — провалиться сквозь стол не может,
                    // это проверено в test_casino_cine группой «Камера».
                    // Вблизи колеса широкий угол раздувает перспективу — на
                    // крупном плане сужаем поле зрения до 34°.
                    casinoCineFov_ = Lerp(50.0f, 34.0f, cf.closeUp);
                }
            }

            casinoCamNode_->SetPosition(cp);
            casinoCamNode_->LookAt(lp);
            if (Camera* cc = casinoCamNode_->GetComponent<Camera>()) {
                const float wantFov = (casinoCineFov_ > 0.0f) ? casinoCineFov_ : 50.0f;
                if (fabsf(cc->GetFov() - wantFov) > 0.01f) cc->SetFov(wantFov);
            }
        }

        // 2. Светомузыка зала, люстра и прожектор
        if (casinoChandelierNode_) {
            casinoChandelierNode_->SetRotation(Quaternion(sinf(timeAcc_ * 0.7f) * 1.4f, timeAcc_ * 10.0f, cosf(timeAcc_ * 0.6f) * 1.2f));
        }
        if (casinoWheelSpot_) {
            Vector3 spotPos = Vector3(CasinoTable::kWheelX + 0.10f, 3.75f, CasinoTable::kWheelZ - 0.25f)
                                  .Lerp(Vector3(-2.15f, 3.45f, -0.85f), casinoCamModeBlend_);
            Vector3 spotTarget = Vector3(CasinoTable::kWheelX, CasinoTable::kWheelY, CasinoTable::kWheelZ)
                                  .Lerp(Vector3(-3.35f, 1.56f, 0.40f), casinoCamModeBlend_);
            casinoWheelSpot_->GetNode()->SetPosition(spotPos);
            casinoWheelSpot_->GetNode()->LookAt(spotTarget);
            casinoWheelSpot_->SetBrightness((casinoResultFlash_ > 0.0f ? 3.2f : 2.35f) * pbr);
        }
        // В крупном плане камера почти вплотную — прожектор сверху даёт
        // жёсткий блик на хроме. Подмешиваем мягкий заполняющий свет.
        if (casinoWheelSpot_) {
            const float cineLift = casinoCineActive_
                ? CasinoCine::Eval(casinoCineT_, casinoCineSpin_).closeUp : 0.0f;
            if (cineLift > 0.01f) {
                // Свет собираем в пятно над колесом: зал в отдалении не
                // светится лишний раз, а номер и лунка читаются.
                // Базовые 11 м / 56° — из CreateCasinoScene3D.
                casinoWheelSpot_->SetRange(Lerp(11.0f, 3.4f, cineLift));
                casinoWheelSpot_->SetFov(Lerp(56.0f, 40.0f, cineLift));
            } else {
                casinoWheelSpot_->SetRange(11.0f);
                casinoWheelSpot_->SetFov(56.0f);
            }
        }
        if (casinoNeonLightL_) casinoNeonLightL_->SetBrightness(0.22f * pbr);
        if (casinoNeonLightR_) casinoNeonLightR_->SetBrightness(0.20f * pbr);

        // 3. Вращение 3D-колеса рулетки и физика хромированного шарика
        if (!casinoSlotsMode_ && casinoSpinTimer_ > 0.0f) {
            float prog = Clamp(1.0f - (casinoSpinTimer_ / Max(0.1f, casinoSpinDur_)), 0.0f, 1.0f);
            // Замедление у лунки: колесо и шарик визуально тормозят в момент
            // падения, но таймер спина идёт ровно — иначе кинематика
            // разъедется с выплатой. Формула живёт в CasinoCinematic.h,
            // её проверяет test_casino_cine.
            const float progIn = casinoCineActive_
                ? CasinoCine::TrackProgress(prog, casinoCineT_, casinoCineSpin_)
                : prog;
            if (casinoTrackValid_) {
                // Колесо и шарик проигрывают симулированную траекторию (та же физика, что дала исход).
                const float elapsed = Clamp(casinoSpinDur_ - casinoSpinTimer_, 0.0f, casinoSpinDur_);
                const RouletteSim::Frame fr = RouletteSim::SampleAt(casinoTrack_, elapsed);
                const RouletteSim::Frame ahead = RouletteSim::SampleAt(casinoTrack_, elapsed + 1.0f / 60.0f);
                // Звук ударов шарика: та же симуляция, поэтому клацанье совпадает с картинкой.
                while (casinoEventIdx_ < casinoTrack_.events.size() &&
                       casinoTrack_.events[casinoEventIdx_].t <= elapsed) {
                    const RouletteSim::Event& ev = casinoTrack_.events[casinoEventIdx_++];
                    if (ev.kind == RouletteSim::Event::LOCK) {
                        PlayCasinoSound(casinoSlotStopSound_, 0.75f);
                    } else {
                        // Сильный удар громче; ограничиваем, чтобы не резало.
                        PlayCasinoSound(casinoChipSound_, Clamp(0.25f + ev.strength * 0.035f, 0.2f, 0.7f));
                    }
                }
                casinoWheelVel_ = (ahead.wheelDeg - fr.wheelDeg) * 60.0f;
                casinoWheelAngle_ = fmodf(casinoTrackBaseWheel_ + fr.wheelDeg, 360.0f);
                casinoBallSettled_ = fr.locked;
                casinoBallAngle_ = casinoWheelAngle_ + fr.ballRelDeg;
                if (casinoBallNode_) casinoBallNode_->SetPosition(
                    Vector3(0.0f, fr.ballY - Wheel3D::kBallTrackY, fr.ballRadius));
            } else {
            casinoWheelVel_ = Lerp(245.0f, 34.0f, CasinoEaseOutCubic(progIn));
            casinoWheelAngle_ = fmodf(casinoWheelAngle_ + casinoWheelVel_ * dt, 360.0f);

            float targetSectorDeg = Casino::WheelSectorAngleDeg(casinoBallTargetSector_);
            if (progIn < 0.78f) {
                float u = progIn / 0.78f;
                float spinsRemaining = (1.0f - CasinoEaseOutCubic(u));
                float exactTargetWorld = casinoWheelAngle_ + targetSectorDeg;
                // Шарик крутится в противоположную сторону по треку с подскоками перед падением в лунку
                casinoBallAngle_ = exactTargetWorld - spinsRemaining * 1620.0f;
                // Радиусы — из RouletteWheel3D.h: шарик идёт по дорожке
                // (0.66) и падает в лунку (0.455). Высота считается от дна
                // кармана, поэтому «подскок» читается как удар о перегородку.
                const float drop = Wheel3D::kBallTrackRadius - Wheel3D::kBallPocketRadius;
                float rTrack = Wheel3D::kBallTrackRadius - drop * Clamp((u - 0.35f) / 0.65f, 0.0f, 1.0f);
                float bounceY = Wheel3D::kBallPocketY + 0.010f;
                if (u > 0.42f) {
                    float bt = (u - 0.42f) / 0.58f;
                    bounceY += fabsf(sinf(bt * 15.708f)) * (1.0f - bt) * 0.075f;
                }
                if (casinoBallNode_) casinoBallNode_->SetPosition(
                    Vector3(0.0f, bounceY - Wheel3D::kBallTrackY, rTrack));
            } else {
                casinoBallSettled_ = true;
                casinoBallAngle_ = casinoWheelAngle_ + targetSectorDeg;
                if (casinoBallNode_) casinoBallNode_->SetPosition(
                    Vector3(0.0f, Wheel3D::kBallPocketY - Wheel3D::kBallTrackY,
                            Wheel3D::kBallPocketRadius));
            }
            }
        } else {
            casinoWheelVel_ = Lerp(casinoWheelVel_, 18.0f, Clamp(dt * 2.5f, 0.0f, 1.0f));
            casinoWheelAngle_ = fmodf(casinoWheelAngle_ + casinoWheelVel_ * dt, 360.0f);
            float targetSectorDeg = Casino::WheelSectorAngleDeg(casinoBallTargetSector_);
            casinoBallAngle_ = casinoWheelAngle_ + targetSectorDeg;
            if (casinoBallNode_) casinoBallNode_->SetPosition(
                Vector3(0.0f, Wheel3D::kBallPocketY - Wheel3D::kBallTrackY,
                        Wheel3D::kBallPocketRadius));
        }

        if (casinoWheelDrum_) casinoWheelDrum_->SetRotation(Quaternion(0.0f, casinoWheelAngle_, 0.0f));
        UpdateFlyingChips(dt);
        UpdateTableChips(dt);
        UpdateChipSweep(dt);

        // ── Ювелирная подсветка обода ──────────────────────────────────────
        // Яркость привязана к СКОРОСТИ колеса, а не к времени: стоит колесо —
        // борт спокойный, раскрутилось — камни разгораются, и по ним видно
        // замедление перед падением шарика. Плюс лёгкая волна по кругу,
        // чтобы огоньки не мигали синхронно (это и выглядит дешёво).
        if (!casinoRimJewels_.Empty()) {
            const float spinSpeed = Clamp((casinoWheelVel_ - 20.0f) / 220.0f, 0.0f, 1.0f);
            const float base = 0.35f + 0.65f * spinSpeed;
            for (unsigned jw = 0; jw < (unsigned)casinoRimJewels_.Size(); ++jw) {
                Node* jewel = casinoRimJewels_[jw];
                if (!jewel) continue;
                // Волна бежит по ободу со скоростью, пропорциональной спину.
                const float wave = 0.5f + 0.5f * sinf((float)jw * 0.62f - timeAcc_ * (2.0f + 9.0f * spinSpeed));
                const float s = 0.82f + 0.30f * base * wave;
                jewel->SetScale(Vector3(0.030f * s, 0.010f * (0.7f + 0.6f * base), 0.030f * s));
            }
        }

        // Маркер выпавшего сектора: тот же мировой угол, что и у наводки
        // камеры, поэтому кольцо всегда над шариком. Показываем только когда
        // это видно — в крупном плане или в момент показа числа.
        if (casinoPocketMarker_) {
            const bool wannaShow = !casinoSlotsMode_ && !blackjackMode_ &&
                casinoLastResult_ >= 0 &&
                (casinoCineActive_ || casinoCineHold_);
            casinoPocketMarker_->SetEnabled(wannaShow);
            if (wannaShow) {
                // Метка стоит на выпавшем секторе, как только шарик встал;
                // пока он ещё катится, кольцо пульсирует на том же месте.
                casinoPocketMarker_->SetRotation(Quaternion(0.0f, casinoCineAimDeg_, 0.0f));
                const float pulse = 1.0f + 0.10f * sinf(timeAcc_ * 6.5f);
                casinoPocketMarker_->SetScale(Vector3(pulse, 1.0f, pulse));
            }
        }
        if (casinoBallPivot_) casinoBallPivot_->SetRotation(Quaternion(0.0f, casinoBallAngle_, 0.0f));

        // 4. Живые 3D-стопки фишек (подстраиваются под размер ставки casinoBet_.amount)
        static const int kChipVals[6] = { 10, 25, 50, 100, 250, 500 };
        for (int cs = 0; cs < 6; ++cs) {
            if (!casinoChipStacks_[cs]) continue;
            // Лоток ВЫБРАННОГО номинала подсвечивается и чуть приподнят;
            // остальные просто лежат в борту — «просто стопок на поле» больше нет.
            bool selected = (casinoBet_.amount >= kChipVals[cs]) &&
                            (cs == 5 || casinoBet_.amount < kChipVals[cs + 1]);
            float lift = selected ? 0.010f + 0.006f * sinf(timeAcc_ * 4.0f + (float)cs) : 0.0f;
            casinoChipStacks_[cs]->SetScale(Vector3(1.0f, selected ? 1.15f : 1.0f, 1.0f));
            // Лотки стоят в ряд вдоль переднего борта (сторона игрока),
            // внутри обода: сукно 2.15 по Z, обод 2.60.
            casinoChipStacks_[cs]->SetPosition(Vector3(
                -1.14f + (float)cs * 0.26f,
                lift,
                1.02f));
        }
        if (casinoDollyNode_) {
            float dy = (casinoResultFlash_ > 0.0f && casinoOutcome_ > 0) ? (1.08f + fabsf(sinf(timeAcc_ * 7.0f)) * 0.16f) : 1.03f;
            float dx = (casinoBet_.type == Casino::BET_BLACK) ? 1.13f : ((casinoBet_.type == Casino::BET_RED) ? 0.79f : 1.13f);
            casinoDollyNode_->SetPosition(Vector3(dx, dy, (casinoBet_.type == Casino::BET_NUMBER && casinoBet_.number == 0) ? 0.70f : -0.10f));
            casinoDollyNode_->SetRotation(Quaternion(0.0f, timeAcc_ * 65.0f, 0.0f));
        }

        // 5. Анимация 3D Автомата «777»: фазовая машина (CasinoAnim2).
        //    Каждая фаза имеет свой акцент в свете и лампах, поэтому игрок
        //    понимает «сейчас крутится / сейчас остановился / почти / выиграл»
        //    без чтения мелкого текста.
        {
            const bool spinningPhase = casinoSlotsMode_ &&
                (casinoSlotPhase_ == CasinoAnim2::PH_ANTICIPATION ||
                 casinoSlotPhase_ == CasinoAnim2::PH_SPINNING ||
                 casinoSlotPhase_ == CasinoAnim2::PH_REELS_STOPPING);

            if (spinningPhase) {
                casinoSlotTotalT_ += dt;
                casinoSlotPhaseT_ += dt;
                for (int k = 0; k < 3; ++k) {
                    const float stopAt = CasinoAnim2::ReelStopTime(k);
                    if (casinoSlotTotalT_ < stopAt) {
                        // Скорость из общей модели: разгон → крейсер → торможение.
                        const float revPerSec = CasinoAnim2::ReelSpeed(casinoSlotTotalT_, stopAt);
                        casinoSlotAngle_[k] = fmodf(casinoSlotAngle_[k] + revPerSec * 360.0f * dt, 360.0f);
                        if (casinoSlotDrum_[k]) casinoSlotDrum_[k]->SetRotation(Quaternion(casinoSlotAngle_[k], 0.0f, 0.0f));
                    } else {
                        if (!casinoSlotStopped_[k]) {
                            casinoSlotStopped_[k] = true;
                            casinoSlotAngle_[k] = casinoSlotTargetAngle_[k];
                            casinoShownSymbols_[k] = slotPendingReels_[k];   // символ виден!
                            PlayCasinoSound(casinoSlotStopSound_, 0.90f);
                            // Импульс пыли из окна барабана в момент стопа.
                            SpawnCasino3DParticle(Vector3(-0.40f + (float)k * 0.40f, 1.56f, -0.24f),
                                                  Vector3(0.0f, 0.55f, 0.35f), 0.45f, 0.5f, 1);
                        }
                        // Затухающий отскок — барабан «прилипает», а не встаёт рывком.
                        const float bounce = CasinoAnim2::StopBounce(casinoSlotTotalT_ - stopAt);
                        if (casinoSlotDrum_[k]) casinoSlotDrum_[k]->SetRotation(Quaternion(casinoSlotAngle_[k] + bounce, 0.0f, 0.0f));
                    }
                }
                // Фазы: anticipation (все дрожат) → spinning → остановки по одной.
                if (casinoSlotTotalT_ >= CasinoAnim2::ReelStopTime(0)) {
                    const int newPhase = (casinoSlotTotalT_ >= CasinoAnim2::ReelStopTime(2))
                        ? (casinoNearMiss_ ? CasinoAnim2::PH_NEAR_MISS : CasinoAnim2::PH_REVEAL)
                        : CasinoAnim2::PH_REELS_STOPPING;
                    if (newPhase != casinoSlotPhase_) { casinoSlotPhase_ = newPhase; casinoSlotPhaseT_ = 0.0f; }
                } else if (casinoSlotTotalT_ >= CasinoAnim2::Timing::kAnticipation) {
                    if (casinoSlotPhase_ != CasinoAnim2::PH_SPINNING) {
                        casinoSlotPhase_ = CasinoAnim2::PH_SPINNING; casinoSlotPhaseT_ = 0.0f;
                    }
                }
                // В фазе anticipation барабаны только вздрагивают на месте.
                if (casinoSlotPhase_ == CasinoAnim2::PH_ANTICIPATION) {
                    const float shake = sinf(casinoSlotPhaseT_ * 46.0f) * 1.4f;
                    for (int k = 0; k < 3; ++k)
                        if (casinoSlotDrum_[k]) casinoSlotDrum_[k]->SetRotation(Quaternion(casinoSlotAngle_[k] + shake, 0.0f, 0.0f));
                }
            } else {
                if (casinoSlotPhase_ == CasinoAnim2::PH_REELS_STOPPING) {
                    // Последний барабан встал — держим паузу near-miss, если есть.
                    casinoSlotPhase_ = casinoNearMiss_ ? CasinoAnim2::PH_NEAR_MISS : CasinoAnim2::PH_REVEAL;
                    casinoSlotPhaseT_ = 0.0f;
                }
                casinoSlotPhaseT_ += dt;
                if (casinoSlotPhase_ == CasinoAnim2::PH_NEAR_MISS &&
                    casinoSlotPhaseT_ >= CasinoAnim2::Timing::kNearMissHold) {
                    casinoSlotPhase_ = CasinoAnim2::PH_REVEAL;
                    casinoSlotPhaseT_ = 0.0f;
                }
                for (int k = 0; k < 3; ++k)
                    if (casinoSlotDrum_[k]) casinoSlotDrum_[k]->SetRotation(Quaternion(casinoSlotAngle_[k], 0.0f, 0.0f));
            }

            // Медленный «ритм» символов после спина: они живут, а не застыли.
            if (casinoSlotPhase_ == CasinoAnim2::PH_IDLE && casinoSlotsMode_) {
                for (int k = 0; k < 3; ++k) {
                    if (casinoSlotDrum_[k]) {
                        const float idle = sinf(timeAcc_ * 1.15f + (float)k * 1.9f) * 1.6f;
                        casinoSlotDrum_[k]->SetRotation(Quaternion(casinoSlotAngle_[k] + idle, 0.0f, 0.0f));
                    }
                }
            }

            // Вспышка выигрышной линии затухает плавно.
            if (casinoLineFlash_ > 0.0f) casinoLineFlash_ = Max(0.0f, casinoLineFlash_ - dt * 0.85f);

            // Золотая линия через окно + нимбы над совпавшими барабанами.
            // Тянется слева-направо по мере «осознания» выигрыша, не мигает.
            if (casinoWinLineNode_ && casinoWinLineMat_) {
                const bool lineOn = casinoSlotsMode_ && casinoMatchMask_ > 0 &&
                    (casinoSlotPhase_ == CasinoAnim2::PH_REVEAL ||
                     casinoSlotPhase_ == CasinoAnim2::PH_COUNTUP ||
                     casinoSlotPhase_ == CasinoAnim2::PH_NEAR_MISS);
                casinoWinLineNode_->SetEnabled(lineOn);
                if (lineOn) {
                    const float grow = (casinoSlotPhase_ == CasinoAnim2::PH_NEAR_MISS)
                        ? 0.65f : 1.0f;
                    const float breathe = 0.72f + 0.28f * sinf(timeAcc_ * 7.0f);
                    const float amp = (casinoMatchMask_ == 3 ? 5.2f : 3.0f) * breathe *
                                      (0.45f + 0.55f * casinoLineFlash_) * grow;
                    const Color lineCol = (casinoMatchMask_ == 3)
                        ? Color(amp * 1.0f, amp * 0.90f, amp * 0.42f, 1.0f)
                        : Color(amp * 0.55f, amp * 1.0f, amp * 0.72f, 1.0f);
                    casinoWinLineMat_->SetShaderParameter("MatDiffColor", Variant(lineCol));
                    // Протяжка слева-направо: линия «прочерчивается» по окну,
                    // а не появляется целиком — глаз успевает проследить совпадение.
                    const float wipe = 0.10f + 0.90f * (1.0f - casinoLineFlash_);
                    casinoWinLineNode_->SetScale(Vector3(wipe, 1.0f, 1.0f));
                    casinoWinLineNode_->SetPosition(Vector3(-0.70f * (1.0f - wipe), 1.56f, -0.46f));
                }
            }
            for (int k = 0; k < 3; ++k) {
                if (!casinoDrumWinGlow_[k] || !casinoDrumWinGlowMat_[k]) continue;
                const bool glowOn = casinoSlotsMode_ && casinoMatchReel_[k] && casinoMatchMask_ > 0 &&
                    casinoSlotPhase_ != CasinoAnim2::PH_SPINNING &&
                    casinoSlotPhase_ != CasinoAnim2::PH_ANTICIPATION;
                casinoDrumWinGlow_[k]->SetEnabled(glowOn);
                if (glowOn) {
                    const float beat = 0.55f + 0.45f * sinf(timeAcc_ * 9.0f + (float)k * 0.7f);
                    const float amp = (casinoMatchMask_ == 3 ? 4.0f : 2.2f) * beat;
                    casinoDrumWinGlowMat_[k]->SetShaderParameter("MatDiffColor",
                        Variant(Color(amp * 1.0f, amp * 0.88f, amp * 0.38f, 1.0f)));
                    const float sc = 0.22f + 0.06f * beat;
                    casinoDrumWinGlow_[k]->SetScale(Vector3(sc, 0.05f, sc));
                }
            }
        }
        if (casinoLeverPull_ > 0.0f) casinoLeverPull_ = Max(0.0f, casinoLeverPull_ - dt * 1.45f);
        if (casinoSlotLever_) {
            float pullAng = sinf(Clamp(casinoLeverPull_, 0.0f, 1.0f) * 3.14159f) * 58.0f;
            casinoSlotLever_->SetRotation(Quaternion(-pullAng, 0.0f, 0.0f));
        }
        // Лампы рамки: раньше они мигали по случайному модулю и ничего не значили.
        // Теперь это индикатор фазы — бегущий огонь со скоростью фазы и её цветом.
        {
            const auto phasePal = CasinoAnim2::PaletteForPhase(casinoSlotPhase_, casinoOutcomeJackpot_);
            const float marqueeSpeed = (casinoSlotPhase_ == CasinoAnim2::PH_ANTICIPATION) ? 2.2f
                                     : (casinoSlotPhase_ == CasinoAnim2::PH_SPINNING) ? 1.5f
                                     : (casinoSlotPhase_ == CasinoAnim2::PH_REELS_STOPPING) ? 0.9f
                                     : (casinoSlotPhase_ == CasinoAnim2::PH_NEAR_MISS) ? 0.45f
                                     : 0.75f;
            const int lampCount = (int)casinoSlotBeaconMats_.Size();
            const float flashBoost = 1.0f + casinoLineFlash_ * 2.4f;
            for (int lb = 0; lb < lampCount; ++lb) {
                if (!casinoSlotBeaconMats_[lb]) continue;
                const float pulse = CasinoAnim2::MarqueePulse(lb, lampCount, timeAcc_, marqueeSpeed);
                // В фазе REVEAL/COUNTUP все лампы горят ровно — «победа».
                const bool solidOn = (casinoSlotPhase_ == CasinoAnim2::PH_REVEAL ||
                                      casinoSlotPhase_ == CasinoAnim2::PH_COUNTUP) && casinoMatchMask_ > 0;
                const float k = solidOn ? (0.75f + 0.25f * sinf(timeAcc_ * 6.0f)) : pulse;
                const float amp = (0.32f + 2.9f * k) * flashBoost * phasePal.pulse;
                Color lamp(phasePal.accentR * amp + 0.10f,
                           phasePal.accentG * amp + 0.08f,
                           phasePal.accentB * amp + 0.04f, 1.0f);
                casinoSlotBeaconMats_[lb]->SetShaderParameter("MatDiffColor", Variant(lamp));
            }
        }

        // 6. Кочет-Крупье «Дон Чикено»
        if (casinoRoosterNode_) {
            float bob = sinf(timeAcc_ * 2.2f) * 0.025f;
            float sway = (casinoResultFlash_ > 0.0f && casinoOutcome_ > 0) ? sinf(timeAcc_ * 10.0f) * 10.0f : sinf(timeAcc_ * 1.2f) * 3.5f;
            casinoRoosterNode_->SetPosition(Vector3(0.18f, 1.32f + bob, 1.36f));
            casinoRoosterNode_->SetRotation(Quaternion(0.0f, 180.0f + sway, 0.0f));
            if (casinoRoosterHead_) {
                float headLook = (casinoSpinTimer_ > 0.0f) ? (sinf(timeAcc_ * 5.0f) * 16.0f) : (casinoCamModeBlend_ * -32.0f + sinf(timeAcc_ * 1.1f) * 7.0f);
                float headPitch = (casinoResultFlash_ > 0.0f && casinoOutcome_ < 0) ? 14.0f : -4.0f;
                casinoRoosterHead_->SetRotation(Quaternion(headPitch, headLook, 0.0f));
            }
            if (casinoRoosterWingL_ && casinoRoosterWingR_) {
                float wing = (casinoResultFlash_ > 0.0f && casinoOutcome_ > 0) ? (22.0f + sinf(timeAcc_ * 14.0f) * 18.0f)
                           : (casinoSpinTimer_ > 0.0f ? sinf(timeAcc_ * 6.0f) * 8.0f : 2.0f);
                casinoRoosterWingL_->SetRotation(Quaternion(0.0f, 0.0f, -wing));
                casinoRoosterWingR_->SetRotation(Quaternion(0.0f, 0.0f,  wing));
            }
        }

        // 7. Физика 64 3D-монет и золотых искр салюта
        if (casinoResultFlash_ > 0.0f) casinoResultFlash_ = Max(0.0f, casinoResultFlash_ - dt);
        for (unsigned i = 0; i < (unsigned)casino3DFxPool_.Size(); ++i) {
            Casino3DFxMote& m = casino3DFxPool_[i];
            if (!m.active_) continue;
            m.life_ += dt;
            if (m.life_ >= m.ttl_) {
                m.active_ = false;
                if (m.node_) m.node_->SetEnabled(false);
                continue;
            }
            m.vel_.y_ -= 6.8f * dt;
            m.pos_ += m.vel_ * dt;
            if (m.pos_.y_ < 0.99f && m.pos_.x_ > -1.8f && m.pos_.x_ < 1.8f && m.pos_.z_ > -0.95f && m.pos_.z_ < 0.95f) {
                m.pos_.y_ = 0.99f;
                m.vel_.y_ = fabsf(m.vel_.y_) * 0.42f;
                m.vel_.x_ *= 0.72f;
                m.vel_.z_ *= 0.72f;
            }
            if (m.node_) {
                m.node_->SetPosition(m.pos_);
                m.node_->SetRotation(Quaternion(m.life_ * m.spin_, m.life_ * m.spin_ * 1.3f, 0.0f));
                float fade = 1.0f - powf(m.life_ / m.ttl_, 2.0f);
                float sc = m.baseScale_ * Clamp(fade, 0.1f, 1.0f);
                m.node_->SetScale(m.kind_ == 0 ? Vector3(sc, sc * 0.25f, sc) : Vector3::ONE * sc);
            }
        }
    }

    // ── Кинематика рулетки: плашка, число, громкость «щелчка» ────────────
    // Камерой и фазами управляет CasinoCine в UpdateCasino3DScene, здесь —
    // то, что видит игрок поверх кадра: крупное число выпавшего сектора.
    void UpdateCasinoCine(float /*dt*/) {
        if (!casinoCineBadge_) return;
        bool show = false;
        if (casinoCineActive_ && !casinoSlotsMode_ && !blackjackMode_ &&
            casinoLastResult_ >= 0) {
            const CasinoCine::Frame cf = CasinoCine::Eval(casinoCineT_, casinoCineSpin_);
            // Плашка живёт всю выдержку и гаснет вместе с камерой, чтобы не
            // висеть поверх полного вида зала.
            if (cf.reveal > 0.02f) {
                show = true;
                const bool isRed = Casino::IsRed(casinoLastResult_);
                const CasinoCine::BadgeColor bc =
                    CasinoCine::ColorForNumber(casinoLastResult_, isRed);
                const float pulse = CasinoCine::BadgePulse(cf.reveal);
                const float a = Min(1.0f, cf.reveal * 1.6f);
                casinoCineBadge_->SetVisible(true);
                casinoCineBadge_->SetOpacity(a);
                casinoCineBadge_->SetColor(Color(bc.r * 0.55f, bc.g * 0.55f,
                                                bc.b * 0.55f, 0.92f));
                if (casinoCineBadgeText_) {
                    casinoCineBadgeText_->SetText(String(casinoLastResult_));
                    casinoCineBadgeText_->SetOpacity(a);
                    casinoCineBadgeText_->SetTextEffect(TE_STROKE);
                    casinoCineBadgeText_->SetEffectStrokeThickness(
                        Max(1, (int)(S(2.0f) * pulse + 0.5f)));
                }
                if (casinoCineBadgeSub_) {
                    casinoCineBadgeSub_->SetText(casinoLastResult_ == 0 ? "ЗЕРО" :
                        (isRed ? "КРАСНОЕ" : "ЧЁРНОЕ"));
                    casinoCineBadgeSub_->SetOpacity(a);
                }
            }
        }
        if (!show) {
            casinoCineBadge_->SetVisible(false);
        }
    }

    void UpdateCasinoVisuals() {
        RebuildTableChipCounts();
        if (!casinoPanel_) return;
        const bool spinning = casinoSpinTimer_ > 0.0f || casinoCineHold_;
        const bool roulette = !casinoSlotsMode_ && !blackjackMode_;
        if (casinoDisclaimerBox_) casinoDisclaimerBox_->SetVisible(casinoDisclaimerVisible_);
        if (bettingLayout_) {
            bettingLayout_->SetVisible(bettingLayoutVisible_ && roulette);
            bettingSummary_->SetText(String(rouletteRound_.locked ? "Закрыто" : "Ставки") + "   " + String(rouletteRound_.Total()) + " ¤");
            static const int values[] = {10,25,50,100,250,500};
            for (int z=0; z<49; ++z) {
                const int amount = rouletteRound_.OnZone(z);
                int count = 0;
                const auto target = Casino::BetForTableZone(z, 1);
                for (const auto& chip : rouletteRound_.chips)
                    if (chip.type == target.type && (chip.type < Casino::BET_NUMBER || chip.number == target.number)) ++count;
                int color = 0;
                while (color < 5 && amount >= values[color+1]) ++color;
                for (int layer=0; layer<3; ++layer) {
                    bettingChips_[z][layer]->SetVisible(amount > 0 && layer >= 3-Min(count,3));
                    bettingChips_[z][layer]->SetImageRect(IntRect(color*64, 0, (color+1)*64, 64));
                }
                bettingChipAmounts_[z]->SetText(amount ? String(amount) : String());
                const unsigned digits = String(amount).Length();
                bettingChipAmounts_[z]->SetFontSize(float(SF(9)) * Min(1.0f, 5.0f / Max(1u, digits)));
            }
        }
        casinoTitleText_->SetText(blackjackMode_ ? "Блэкджек" : (casinoSlotsMode_ ? "777" : "Рулетка"));
        casinoBalanceText_->SetText(String(casinoBalance_) + " ¤");
        casinoStatusText_->SetVisible(false);
        casinoStatsText_->SetText(roulette ? "На столе  " + String(rouletteRound_.Total()) + " ¤" : String());
        // История выпавших чисел — такая же, как на 2D-панели. Раньше на
        // 3D-столе её не было вовсе, и после спина не оставалось следа.
        if (roulette && !casinoHistory_.Empty()) {
            String hist = "Было: ";
            for (int h = 0; h < (int)casinoHistory_.Size(); ++h) {
                if (h) hist += "  ";
                hist += String(casinoHistory_[h]);
            }
            casinoHistoryText_->SetText(hist);
            casinoHistoryText_->SetVisible(true);
        } else {
            casinoHistoryText_->SetVisible(false);
        }
        String selected = String(Casino::BetName(casinoBet_.type));
        if (casinoBet_.type >= Casino::BET_NUMBER) selected += " " + String(casinoBet_.number);
        casinoBetText_->SetText(roulette ? selected : "Ставка");
        auto label = [](BorderImage* button, const String& value) {
            if (button && button->GetNumChildren())
                if (auto* text = dynamic_cast<Text*>(button->GetChild(0u))) text->SetText(value);
        };
        label(casinoChipButton_, String(casinoBet_.amount) + " ¤");
        label(casinoSpinButton_, spinning ? "…" : (blackjackMode_ ? (blackjackActive_ ? "Ещё" : "Раздать") : "Играть"));
        label(casinoModeButton_, blackjackMode_ ? "Рулетка" : (casinoSlotsMode_ ? "Рулетка" : "777"));
        label(casinoQuickRedBtn_, blackjackMode_ ? "Ещё" : "Красное");
        label(casinoQuickBlackBtn_, blackjackMode_ ? "Хватит" : "Чёрное");
        label(casinoQuickZeroBtn_, blackjackMode_ ? "Дабл" : "0");
        if (casinoSlotPayTable_) casinoSlotPayTable_->SetVisible(casinoSlotsMode_ && !spinning);
        casinoQuickRedBtn_->SetVisible(!casinoSlotsMode_);
        casinoQuickBlackBtn_->SetVisible(!casinoSlotsMode_);
        casinoQuickZeroBtn_->SetVisible(!casinoSlotsMode_);
        casinoQuickDoubleBtn_->SetVisible(!blackjackMode_);
        casinoBetButton_->SetVisible(roulette);
        casinoNumberButton_->SetVisible(roulette);
        casinoNumMinusBtn_->SetVisible(roulette);
        casinoNumPlusBtn_->SetVisible(roulette);
        casinoSpinButton_->SetColor(spinning ? Color(0.18f,0.20f,0.19f) : Color(0.19f,0.38f,0.29f));
        if (blackjackMode_) {
            casinoWheelText_->SetText(String(Casino::HandValue(blackjackPlayer_, blackjackP_)) + "  /  " +
                (blackjackActive_ ? String("?") : String(Casino::HandValue(blackjackDealer_, blackjackD_))));
            casinoResultText_->SetText(blackjackActive_ ? "Ваш ход" : "Возврат  " + String(casinoLastPayout_) + " ¤");
        } else if (casinoSlotsMode_) {
            // Показываем РОВНО то, что видно в 3D-окне: крупный символ + множитель.
            // Так игрок сразу читает комбинацию и её цену — без таблицы в справке.
            auto glyph = [](int sym) -> const char* {
                switch (sym) {
                    case Casino::SYM_CHERRY:  return "🍒";
                    case Casino::SYM_ROOSTER: return "🐔";
                    case Casino::SYM_DIAMOND: return "💎";
                    case Casino::SYM_STAR:    return "⭐";
                    case Casino::SYM_CROWN:   return "👑";
                    case Casino::SYM_SEVEN:   return "7️⃣";
                    default:                  return "?";
                }
            };
            if (spinning) {
                String dots;
                const int n = 1 + (int)(casinoSlotTotalT_ * 3.0f) % 3;
                for (int i = 0; i < n; ++i) dots += "•";
                casinoWheelText_->SetText(dots);
            } else {
                const int mult = Casino::SlotsMultiplier(slotReels_[0], slotReels_[1], slotReels_[2]);
                String line = String(glyph(slotReels_[0])) + "  " + glyph(slotReels_[1]) + "  " + glyph(slotReels_[2]);
                if (mult > 0) line += "   ×" + String(mult);
                casinoWheelText_->SetText(line);
                casinoWheelText_->SetColor(mult >= 20 ? Color(1.0f, 0.86f, 0.30f, 1.0f)
                                         : mult > 0   ? Color(0.55f, 1.0f, 0.72f, 1.0f)
                                                      : Color(0.86f, 0.90f, 0.96f, 1.0f));
            }
        } else {
            casinoWheelText_->SetText(spinning ? "…" : (casinoLastResult_ >= 0 ? String(casinoLastResult_) : String()));
        }
        if (spinning) casinoResultText_->SetText("");
    }

    void CreateCasinoPanel() {
        if (casinoPanel_) return;
        RefreshUIScale();
        auto* ui = GetSubsystem<UI>();
        auto* gfx = GetSubsystem<Graphics>();
        if (!ui || !gfx) return;
        UIElement* root = ui->GetRoot();
        int sw = gfx->GetWidth(), sh = gfx->GetHeight();

        casinoPanel_ = root->CreateChild<UIElement>("CasinoPanel");
        casinoPanel_->SetSize(sw, sh);
        casinoPanel_->SetPriority(760);

        auto makeGlassBtn = [&](UIElement* parent, int x, int y, int w, int h, const String& label, const Color& color, int fontSz = 14) -> BorderImage* {
            BorderImage* b = parent->CreateChild<BorderImage>();
            b->SetPosition(x, y); b->SetSize(w, h); b->SetColor(color);
            Text* t = b->CreateChild<Text>();
            t->SetFont(font_, SF(fontSz)); t->SetText(label); t->SetTextAlignment(HA_CENTER);
            t->SetPosition(S(4), (h - SF(fontSz)) / 2 - S(1)); t->SetWidth(w - S(8));
            t->SetColor(Color(1.0f, 0.95f, 0.80f, 1.0f)); StyleCrispText(t);
            return b;
        };

        // 1. Дисклеймер — НЕ полоса на весь экран. Игрок: «фото и табличка
        //    закрывают геймплей». Теперь это маленькая плашка в правом нижнем
        //    углу: текст читается, но 3D-стол ничего не перекрывает.
        BorderImage* roflStrip = casinoPanel_->CreateChild<BorderImage>();
        roflStrip->SetPosition(sw - S(316), sh - S(22));
        roflStrip->SetSize(S(300), S(18));
        roflStrip->SetColor(Color(0.03f, 0.05f, 0.05f, 0.55f));

        casinoRoflBannerText_ = roflStrip->CreateChild<Text>();
        casinoRoflBannerText_->SetFont(font_, SF(11));
        casinoRoflBannerText_->SetText("Виртуальные фишки · без денег");
        casinoRoflBannerText_->SetTextAlignment(HA_CENTER);
        casinoRoflBannerText_->SetPosition(S(4), S(1));
        casinoRoflBannerText_->SetWidth(S(292));
        casinoRoflBannerText_->SetColor(Color(0.86f, 0.82f, 0.60f, 0.85f));
        StyleCrispText(casinoRoflBannerText_, true);

        // 2. Полупрозрачная верхняя панель (центр экрана 100% открыт для 3D 4K PBR зала!)
        BorderImage* topBar = casinoPanel_->CreateChild<BorderImage>();
        topBar->SetPosition(S(18), S(8));
        topBar->SetSize(sw - S(36), S(54));
        topBar->SetColor(Color(0.03f, 0.06f, 0.05f, 0.62f));

        casinoTitleText_ = topBar->CreateChild<Text>();
        casinoTitleText_->SetFont(font_, SF(19));
        casinoTitleText_->SetPosition(S(16), S(6));
        casinoTitleText_->SetColor(Color(1.0f, 0.84f, 0.30f, 1.0f));
        StyleCrispText(casinoTitleText_, true);

        casinoBalanceText_ = topBar->CreateChild<Text>();
        casinoBalanceText_->SetFont(font_, SF(20));
        casinoBalanceText_->SetPosition(S(16), S(28));
        casinoBalanceText_->SetColor(Color(0.42f, 1.0f, 0.68f, 1.0f));
        StyleCrispText(casinoBalanceText_, true);

        casinoStatusText_ = topBar->CreateChild<Text>();
        casinoStatusText_->SetFont(font_, SF(13));
        casinoStatusText_->SetPosition(S(295), S(30));
        casinoStatusText_->SetWidth(Max(S(150), sw - S(36) - S(546) - S(295)));
        casinoStatusText_->SetColor(Color(0.84f, 0.88f, 0.78f, 0.95f));
        StyleCrispText(casinoStatusText_);

        int rx = sw - S(36);
        casinoCloseButton_ = SharedPtr<BorderImage>(makeGlassBtn(topBar, rx - S(156), S(16), S(142), S(46), "Выход", Color(0.28f, 0.12f, 0.14f, 0.92f), 14));
        casinoInfoBtn_     = SharedPtr<BorderImage>(makeGlassBtn(topBar, rx - S(286), S(16), S(120), S(46), "?", Color(0.32f, 0.22f, 0.08f, 0.92f), 13));
        casinoModeButton_  = SharedPtr<BorderImage>(makeGlassBtn(topBar, rx - S(536), S(16), S(240), S(46), "[TAB] РУЛЕТКА / СЛОТЫ 777", Color(0.12f, 0.42f, 0.24f, 0.92f), 14));

        // 3. Компактная плавающая плашка статуса спина под верхней панелью
        BorderImage* midBadge = casinoPanel_->CreateChild<BorderImage>();
        int mbw = Min(sw - S(80), S(780));
        midBadge->SetPosition((sw - mbw) / 2, S(70));
        midBadge->SetSize(mbw, S(68));
        midBadge->SetColor(Color(0.02f, 0.04f, 0.04f, 0.70f));

        casinoWheelText_ = midBadge->CreateChild<Text>();
        casinoWheelText_->SetFont(font_, SF(20));
        casinoWheelText_->SetTextAlignment(HA_CENTER);
        casinoWheelText_->SetPosition(S(12), S(7));
        casinoWheelText_->SetWidth(mbw - S(24));
        casinoWheelText_->SetColor(Color(1.0f, 0.90f, 0.45f, 1.0f));
        StyleCrispText(casinoWheelText_, true);

        // Постоянная таблица выплат (только в режиме 777): новичок видит,
        // за что сколько платят, и не лезет в справку посреди спина.
        casinoSlotPayTable_ = midBadge->CreateChild<Text>();
        casinoSlotPayTable_->SetFont(font_, SF(13));
        casinoSlotPayTable_->SetTextAlignment(HA_CENTER);
        casinoSlotPayTable_->SetPosition(S(12), S(62));
        casinoSlotPayTable_->SetWidth(mbw - S(24));
        casinoSlotPayTable_->SetColor(Color(1.0f, 0.84f, 0.42f, 0.96f));
        casinoSlotPayTable_->SetText("7️⃣ ×50   👑 ×20   ⭐ ×12\n💎 ×8   🐔 ×6   🍒 ×4\nпара 2–3×");
        casinoSlotPayTable_->SetVisible(false);
        StyleCrispText(casinoSlotPayTable_);

        casinoResultText_ = midBadge->CreateChild<Text>();
        casinoResultText_->SetFont(font_, SF(16));
        casinoResultText_->SetTextAlignment(HA_CENTER);
        casinoResultText_->SetPosition(S(12), S(38));
        casinoResultText_->SetWidth(mbw - S(24));
        casinoResultText_->SetColor(Color(0.80f, 0.88f, 0.94f, 1.0f));
        StyleCrispText(casinoResultText_);

        // 3b. Крупное число выпавшего сектора — только во время кинематики.
        //     Цифра крупная, под ней цвет лунки: читается с дивана.
        // Углом над нижним пультом: колесо в кадре по центру, плашка его не
        // закрывает, а номер всё равно на виду.
        const int cineH = S(178);
        casinoCineBadge_ = casinoPanel_->CreateChild<BorderImage>();
        casinoCineBadge_->SetPosition(S(26), sh - S(186) - S(14) - cineH - S(14));
        casinoCineBadge_->SetSize(S(220), cineH);
        casinoCineBadge_->SetColor(Color(0.02f, 0.04f, 0.04f, 0.86f));
        casinoCineBadge_->SetVisible(false);

        casinoCineBadgeText_ = casinoCineBadge_->CreateChild<Text>();
        casinoCineBadgeText_->SetFont(font_, SF(84));
        casinoCineBadgeText_->SetTextAlignment(HA_CENTER);
        casinoCineBadgeText_->SetPosition(0, S(14));
        casinoCineBadgeText_->SetWidth(S(220));
        casinoCineBadgeText_->SetColor(Color(1.0f, 0.96f, 0.86f, 1.0f));
        StyleCrispText(casinoCineBadgeText_, true);

        casinoCineBadgeSub_ = casinoCineBadge_->CreateChild<Text>();
        casinoCineBadgeSub_->SetFont(font_, SF(17));
        casinoCineBadgeSub_->SetTextAlignment(HA_CENTER);
        casinoCineBadgeSub_->SetPosition(0, S(126));
        casinoCineBadgeSub_->SetWidth(S(220));
        casinoCineBadgeSub_->SetColor(Color(0.86f, 0.92f, 0.88f, 1.0f));
        StyleCrispText(casinoCineBadgeSub_);

        // 4. Нижний стеклянный пульт управления VIP-столом
        int botH = S(186);
        int botY = sh - botH - S(14);
        int botW = Min(sw - S(36), S(1140));
        int botX = (sw - botW) / 2;
        BorderImage* botBar = casinoPanel_->CreateChild<BorderImage>();
        botBar->SetPosition(botX, botY);
        botBar->SetSize(botW, botH);
        botBar->SetColor(Color(0.03f, 0.06f, 0.05f, 0.82f));
        casinoWheelCard_ = SharedPtr<BorderImage>(botBar);

        casinoBetText_ = botBar->CreateChild<Text>();
        casinoBetText_->SetFont(font_, SF(18));
        casinoBetText_->SetPosition(S(18), S(10));
        casinoBetText_->SetColor(Color(1.0f, 0.86f, 0.40f, 1.0f));
        StyleCrispText(casinoBetText_, true);

        casinoStatsText_ = botBar->CreateChild<Text>();
        casinoStatsText_->SetFont(font_, SF(13));
        casinoStatsText_->SetTextAlignment(HA_RIGHT);
        casinoStatsText_->SetPosition(botW - S(430), S(13));
        casinoStatsText_->SetWidth(S(412));
        casinoStatsText_->SetColor(Color(0.70f, 0.86f, 0.76f, 0.95f));
        StyleCrispText(casinoStatsText_);

        // Ряд 1 кнопок: быстрые ставки + фишки + число
        int r1y = S(42), bh = S(38);
        casinoQuickRedBtn_    = SharedPtr<BorderImage>(makeGlassBtn(botBar, S(18),  r1y, S(106), bh, "КРАСНОЕ", Color(0.58f, 0.10f, 0.12f, 0.94f), 13));
        casinoQuickBlackBtn_  = SharedPtr<BorderImage>(makeGlassBtn(botBar, S(130), r1y, S(106), bh, "ЧЁРНОЕ",  Color(0.12f, 0.13f, 0.17f, 0.94f), 13));
        casinoQuickZeroBtn_   = SharedPtr<BorderImage>(makeGlassBtn(botBar, S(242), r1y, S(86),  bh, "ЗЕРО 0",  Color(0.08f, 0.44f, 0.22f, 0.94f), 13));
        casinoBetButton_      = SharedPtr<BorderImage>(makeGlassBtn(botBar, S(334), r1y, S(150), bh, "Тип", Color(0.24f, 0.18f, 0.30f, 0.94f), 13));

        casinoNumMinusBtn_    = SharedPtr<BorderImage>(makeGlassBtn(botBar, S(492), r1y, S(38),  bh, "-",       Color(0.18f, 0.28f, 0.18f, 0.94f), 16));
        casinoNumberButton_   = SharedPtr<BorderImage>(makeGlassBtn(botBar, S(534), r1y, S(108), bh, "Число", Color(0.14f, 0.24f, 0.14f, 0.94f), 12));
        casinoNumPlusBtn_     = SharedPtr<BorderImage>(makeGlassBtn(botBar, S(646), r1y, S(38),  bh, "+",       Color(0.18f, 0.28f, 0.18f, 0.94f), 16));

        int chipX = botW - S(420);
        casinoChipMinusBtn_   = SharedPtr<BorderImage>(makeGlassBtn(botBar, chipX,          r1y, S(42),  bh, "- ¤",     Color(0.12f, 0.22f, 0.34f, 0.94f), 14));
        casinoChipButton_     = SharedPtr<BorderImage>(makeGlassBtn(botBar, chipX + S(48),  r1y, S(162), bh, "ФИШКА [A/D]", Color(0.12f, 0.22f, 0.34f, 0.94f), 13));
        casinoChipPlusBtn_    = SharedPtr<BorderImage>(makeGlassBtn(botBar, chipX + S(216), r1y, S(42),  bh, "+ ¤",     Color(0.12f, 0.22f, 0.34f, 0.94f), 14));
        casinoQuickDoubleBtn_ = SharedPtr<BorderImage>(makeGlassBtn(botBar, chipX + S(264), r1y, S(138), bh, "Больше", Color(0.36f, 0.24f, 0.08f, 0.94f), 13));

        // Ряд 2 кнопок: Главная кнопка КРУТИТЬ + Пополнение + История
        int r2y = S(90);
        casinoSpinButton_  = SharedPtr<BorderImage>(makeGlassBtn(botBar, S(18), r2y, botW - S(290), S(50), "КРУТИТЬ 3D-РУЛЕТКУ [SPACE]", Color(0.76f, 0.48f, 0.06f, 0.96f), 18));
        casinoTopupButton_ = SharedPtr<BorderImage>(makeGlassBtn(botBar, botW - S(260), r2y, S(242), S(50), "ПОМОЩЬ (<200 ¤)", Color(0.10f, 0.42f, 0.24f, 0.94f), 13));

        casinoHistoryText_ = botBar->CreateChild<Text>();
        casinoHistoryText_->SetFont(font_, SF(13));
        casinoHistoryText_->SetPosition(S(18), S(148));
        casinoHistoryText_->SetWidth(botW - S(36));
        casinoHistoryText_->SetColor(Color(0.76f, 0.88f, 0.82f, 0.95f));
        StyleCrispText(casinoHistoryText_);

        CreateBettingLayout();

        // 5. Стартовый яркий поп-ап «СТОП! ЭТО ЧИСТЫЙ РОФЛ!» поверх живой 3D-сцены
        casinoDisclaimerBox_ = casinoPanel_->CreateChild<UIElement>("CasinoRoflDisclaimer");
        casinoDisclaimerBox_->SetSize(sw, sh);

        BorderImage* dim = casinoDisclaimerBox_->CreateChild<BorderImage>();
        dim->SetSize(sw, sh);
        dim->SetColor(Color(0.01f, 0.01f, 0.02f, 0.56f));

        // Карточка была 680x380 и накрывала весь стол. Теперь — узкая
        // полоса снизу: текст читается, 3D-стол виден целиком.
        int dw = Min(sw - S(64), S(720));
        int dh = S(150);
        int dx = (sw - dw) / 2, dy = sh - dh - S(16);
        BorderImage* dBorder = casinoDisclaimerBox_->CreateChild<BorderImage>();
        dBorder->SetPosition(dx - S(3), dy - S(3));
        dBorder->SetSize(dw + S(6), dh + S(6));
        dBorder->SetColor(Color(0.95f, 0.72f, 0.18f, 0.95f));

        BorderImage* dCard = casinoDisclaimerBox_->CreateChild<BorderImage>();
        dCard->SetPosition(dx, dy);
        dCard->SetSize(dw, dh);
        dCard->SetColor(Color(0.05f, 0.03f, 0.06f, 0.95f));

        Text* dHead = dCard->CreateChild<Text>();
        dHead->SetFont(font_, SF(18));
        dHead->SetText("Как играть");
        dHead->SetTextAlignment(HA_CENTER);
        dHead->SetPosition(S(20), S(8));
        dHead->SetWidth(dw - S(40));
        dHead->SetColor(Color(1.0f, 0.84f, 0.24f, 1.0f));
        StyleCrispText(dHead, true);

        Text* dSub = dCard->CreateChild<Text>();
        dSub->SetFont(font_, SF(13));
        dSub->SetText("Клик по столу — ставка. A/D — номинал фишки. V — поставить выбранное.\n"
                      "U — отмена, C — очистить, SPACE — крутить. F — включить 2D-поле ставок.\n"
                      "TAB — 777, B — блэкджек (H — ещё, N — хватит, X — дабл). ПКМ — обзор зала.\n"
                      "Y — МАГАЗИН СКИНОВ: покупка, рынок, апгрейдер, кейсы.\n"
                      "Только виртуальные фишки. Без покупки и вывода.");
        dSub->SetTextAlignment(HA_CENTER);
        dSub->SetPosition(S(26), S(38));
        dSub->SetWidth(dw - S(52));
        dSub->SetColor(Color(0.92f, 0.96f, 0.94f, 1.0f));
        StyleCrispText(dSub);

        casinoDisclaimerBtn_ = SharedPtr<BorderImage>(makeGlassBtn(dCard, dw - S(190), dh - S(44), S(170), S(34), "Понятно", Color(0.76f, 0.48f, 0.06f, 0.98f), 14));

        auto* atlas = GetSubsystem<ResourceCache>()->GetResource<Texture2D>("Textures/UI/CasinoChips.png");
        for (auto& f : casinoFlights_) {
            f.sprite = casinoPanel_->CreateChild<BorderImage>();
            f.sprite->SetTexture(atlas); f.sprite->SetSize(S(28),S(28));
            f.sprite->SetVisible(false); f.sprite->SetEnabled(false);
        }
        casinoOutcomeText_ = casinoPanel_->CreateChild<Text>();
        casinoOutcomeText_->SetFont(font_,SF(25)); casinoOutcomeText_->SetWidth(sw);
        casinoOutcomeText_->SetTextAlignment(HA_CENTER); casinoOutcomeText_->SetEnabled(false);
        casinoOutcomeText_->SetVisible(false);
        casinoPanel_->SetVisible(false);
        UpdateCasinoVisuals();
    }

    void OpenCasino(bool fromMenu = true) {
        if (casinoOpen_) return;
        casinoFromMenu_ = fromMenu;
        casinoOpen_ = true;
        casinoSpinTimer_ = 0.0f;
        casinoResultFlash_ = 0.0f;
        casinoCamModeBlend_ = casinoSlotsMode_ ? 1.0f : 0.0f;
        casinoDisclaimerVisible_ = false; // Instructions are opt-in via ?.
        CreateCasinoScene3D();
        if (!casinoPanel_) CreateCasinoPanel();
        if (mainMenuPanel_) mainMenuPanel_->SetVisible(false);
        if (casinoPanel_) casinoPanel_->SetVisible(true);
        SetGameHudVisible(false);
        SyncMouseLock();
        SyncActiveViewport();
        UpdateCasinoVisuals();
        PlayUISound();
    }

    void CloseCasino() {
        if (!casinoOpen_) return;
        if (blackjackActive_) SettleBlackjack();
        // Finish the already-paid spin exactly once before leaving. Never trap
        // the player behind the animation, and never refund/re-roll on reopen.
        if (casinoSpinTimer_ > 0.0f) {
            casinoSpinTimer_ = 0.0f;
            FinishCasinoSpin();
        }
        casinoCineHold_ = false;   // вышли во время показа числа
        // Кинематика могла остаться в полёте — гасим её, иначе при
        // переоткрытии камера стартует «приклеенной» к колесу.
        casinoCineActive_ = false;
        casinoCineHold_ = false;
        casinoCineAimValid_ = false;
        casinoCineT_ = 0.0f;
        casinoCineFov_ = 0.0f;
        if (casinoCineBadge_) casinoCineBadge_->SetVisible(false);
        rouletteRound_.Clear();
        ClearCasinoTableChips();
        for (auto& f : casinoFlights_) { f.active=false; if (f.sprite) f.sprite->SetVisible(false); }
        casinoOutcomeActive_=false; if (casinoOutcomeText_) casinoOutcomeText_->SetVisible(false);
        casinoOpen_ = false;
        casinoDisclaimerVisible_ = false;
        if (casinoPanel_) casinoPanel_->SetVisible(false);
        MarkSettingsDirty();
        if (casinoFromMenu_) {
            ShowMainMenu(true);
        } else {
            SetGameHudVisible(!photoMode_);
            SyncMouseLock();
            SyncActiveViewport();
            UpdateScoreDisplay();
        }
    }

    void StartCasinoSpin() {
        if (blackjackMode_) { BlackjackAction(0); return; }
        if (casinoDisclaimerVisible_) {
            casinoDisclaimerVisible_ = false;
            casinoDisclaimerAck_ = true;
            PlayCasinoSound(casinoChipSound_, 0.9f);
            UpdateCasinoVisuals();
            return;
        }
        if (casinoSpinTimer_ > 0.0f || casinoCineHold_) return;
        casinoBet_.amount = std::max(1, casinoBet_.amount);
        if (!casinoSlotsMode_ && rouletteRound_.chips.empty()) {
            if (casinoResultText_) casinoResultText_->SetText("Поставьте фишки");
            PlayEmptyClickSound(); return;
        }
        const int stake = casinoSlotsMode_ ? casinoBet_.amount : rouletteRound_.Total();
        if (stake <= 0 || casinoBalance_ < stake) {
            if (casinoResultText_) {
                casinoResultText_->SetText("Недостаточно фишек");
                casinoResultText_->SetColor(Color(1.0f, 0.42f, 0.34f, 1.0f));
            }
            PlayEmptyClickSound();
            return;
        }
        if (casinoSlotsMode_) casinoBalance_ -= stake;
        else if (!rouletteRound_.Begin(casinoBalance_)) return;
        ++casinoSessionSpins_;
        casinoOutcomeActive_ = false;
        if (casinoOutcomeText_) casinoOutcomeText_->SetVisible(false);
        for (auto& win : winningBetZones_) win = false;
        casinoResultFlash_ = 0.0f;

        if (casinoSlotsMode_) {
            for (int r = 0; r < 3; ++r) {
                slotPendingReels_[r] = (int)casinoRng_.Below(Casino::SYM_COUNT);
                casinoSlotStartAngle_[r] = casinoSlotAngle_[r];
                casinoSlotTargetAngle_[r] = (float)slotPendingReels_[r] * 60.0f;
                casinoSlotStopped_[r] = false;
                casinoShownSymbols_[r] = -1;   // спин: окно пустое, символы смазаны
            }
            // Near-miss распознаём ЗАРАНЕЕ: если два символа совпали, а третий нет —
            // это «почти», и зал должен ахнуть (драматическая пауза + янтарный свет).
            casinoNearMiss_ = CasinoAnim2::IsNearMiss(slotPendingReels_[0], slotPendingReels_[1], slotPendingReels_[2]);
            casinoMatchMask_ = CasinoAnim2::IsTriple(slotPendingReels_[0], slotPendingReels_[1], slotPendingReels_[2]) ? 3 :
                               (casinoNearMiss_ ? 1 : 0);
            casinoLineFlash_ = 0.0f;
            casinoCountT_ = 0.0f;
            casinoCountShown_ = -2147483647;
            for (int r = 0; r < 3; ++r) casinoMatchReel_[r] = false;
            casinoSlotPhase_ = CasinoAnim2::PH_ANTICIPATION;
            casinoSlotPhaseT_ = 0.0f;
            casinoSlotTotalT_ = 0.0f;
            // Спин длится ровно до последнего стопа: дальше эстафету берут
            // фазы REVEAL/COUNTUP, иначе между «встал» и «выпало» была мёртвая пауза.
            casinoSpinDur_ = CasinoAnim2::ReelStopTime(2) + CasinoAnim2::Timing::kReelSettle;
            casinoSpinTimer_ = casinoSpinDur_;
            casinoLeverPull_ = 1.0f;
            PlayCasinoSound(casinoChipSound_, 0.85f);
        } else {
            // Исход — результат физики колеса и шарика (RouletteSim.h), а не выбор
            // числа заранее. Анимация ниже проигрывает эту же траекторию.
            casinoTrack_ = RouletteSim::Simulate(casinoRng_);
            casinoEventIdx_ = 0;
            casinoTrackValid_ = true;
            casinoTrackBaseWheel_ = casinoWheelAngle_;
            casinoPendingResult_ = casinoTrack_.number;
            casinoBallTargetSector_ = casinoTrack_.sector;
            casinoBallSettled_ = false;
            casinoSpinDur_ = casinoTrack_.duration;
            casinoSpinTimer_ = casinoSpinDur_;
            // Взводим кинематику: подлёт к колесу -> слежение за шариком ->
            // крупное число -> возврат в полный вид зала.
            casinoCineSpin_ = casinoSpinDur_;
            casinoCineT_ = 0.0f;
            casinoCineActive_ = true;
            casinoCinePocketDone_ = false;
            casinoCineAimValid_ = false;   // наводку поймаем на первом кадре
            if (casinoCineBadge_) casinoCineBadge_->SetVisible(false);
            PlayCasinoSound(casinoSpinSound_, 0.95f);
        }
        UpdateCasinoVisuals();
    }

    void FinishCasinoSpin() {
        if (casinoSlotsMode_) {
            for (int r = 0; r < 3; ++r) {
                slotReels_[r] = slotPendingReels_[r];
                casinoSlotAngle_[r] = casinoSlotTargetAngle_[r];
                casinoSlotStopped_[r] = true;
            }
            int payout = Casino::SlotsPayout(casinoBet_.amount, slotReels_[0], slotReels_[1], slotReels_[2]);
            for (int r = 0; r < 3; ++r) casinoShownSymbols_[r] = slotReels_[r];
            casinoMatchMask_ = CasinoAnim2::IsTriple(slotReels_[0], slotReels_[1], slotReels_[2]) ? 3 :
                               (CasinoAnim2::IsNearMiss(slotReels_[0], slotReels_[1], slotReels_[2]) ? 1 : 0);
            casinoNearMiss_ = (casinoMatchMask_ == 1);
            ComputeSlotMatch(slotReels_[0], slotReels_[1], slotReels_[2]);
            casinoLineFlash_ = (casinoMatchMask_ > 0) ? 1.0f : 0.0f;
            CasinoOutcome(casinoBet_.amount, payout, payout >= casinoBet_.amount*20);
            // CasinoOutcome выставляет REVEAL; для «почти» держим янтарную паузу,
            // и только потом выигрышная линия и счёт.
            if (casinoNearMiss_) { casinoSlotPhase_ = CasinoAnim2::PH_NEAR_MISS; casinoSlotPhaseT_ = 0.0f; }
            casinoLastPayout_ = payout;
            casinoResultFlash_ = 2.6f;
            if (payout > 0) {
                casinoBalance_ += payout;
                ++casinoWins_;
                if (payout > casinoMaxWin_) casinoMaxWin_ = payout;
                bool is777 = (slotReels_[0] == Casino::SYM_SEVEN && slotReels_[1] == Casino::SYM_SEVEN && slotReels_[2] == Casino::SYM_SEVEN);
                if (casinoResultText_) {
                    casinoResultText_->SetText((is777 ? String("Джекпот  ") : String("Возврат  ")) + String(payout) + " ¤");
                    casinoResultText_->SetColor(Color(0.35f, 1.0f, 0.62f, 1.0f));
                }
                PlayCasinoSound(casinoJackpotSound_, is777 ? 1.0f : 0.85f);
                SpawnCasinoJackpotBurst(Vector3(-3.05f, 1.05f, 0.25f), is777 ? 56 : 28, is777);
            } else {
                ++casinoLosses_;
                if (casinoResultText_) {
                    casinoResultText_->SetText("Нет выигрыша");
                    casinoResultText_->SetColor(Color(1.0f, 0.44f, 0.44f, 1.0f));
                }
                PlayUISound();
            }
            MarkSettingsDirty();
            UpdateCasinoVisuals();
            return;
        }

        casinoLastResult_ = casinoPendingResult_;
        if (casinoLastResult_ >= 0) {
            if ((unsigned)casinoHistory_.Size() >= 12u) casinoHistory_.Erase(0);
            casinoHistory_.Push(casinoLastResult_);
        }
        const int roundStake = rouletteRound_.Total();
        for (int z=0; z<49; ++z) winningBetZones_[z] = rouletteRound_.OnZone(z) > 0 &&
            Casino::Wins(Casino::BetForTableZone(z,1), casinoLastResult_);
        int payout = rouletteRound_.Settle(casinoLastResult_);
        CasinoOutcome(roundStake, payout, payout >= roundStake*6);
        casinoLastPayout_ = payout;
        casinoResultFlash_ = 2.6f;
        // Крупье платит фишками: на выигравшие клетки летят фишки. Это
        // «казино-стайл» финал раунда — раньше цифра выигрыша появлялась
        // без единого движения за столом.
        if (payout > 0) ThrowPayoutChips3D();
        if (payout > 0) {
            casinoBalance_ += payout;
            if (payout > roundStake) ++casinoWins_;
            else if (payout < roundStake) ++casinoLosses_;
            if (payout > casinoMaxWin_) casinoMaxWin_ = payout;
            bool big = (payout >= roundStake * 6);
            if (casinoResultText_) {
                casinoResultText_->SetText("Возврат  " + String(payout) + " ¤");
                casinoResultText_->SetColor(Color(0.35f, 1.0f, 0.62f, 1.0f));
            }
            if (payout > roundStake) {
                PlayCasinoSound(casinoJackpotSound_, big ? 1.0f : 0.85f);
                SpawnCasinoJackpotBurst(Vector3(0.0f, 1.25f, 0.0f), big ? 56 : 28, big);
            } else PlayUISound();
        } else {
            ++casinoLosses_;
            if (casinoResultText_) {
                casinoResultText_->SetText("Нет выигрыша");
                casinoResultText_->SetColor(Color(1.0f, 0.42f, 0.44f, 1.0f));
            }
            PlayUISound();
        }
        if (casinoResultText_) casinoResultText_->SetText("Итог  " + String(payout - roundStake) + " ¤");
        casinoPendingResult_ = -1;
        // Ставки разблокированы — сгребаем фишки в банк.
        casinoSweepT_ = 0.0f;
        MarkSettingsDirty();
        UpdateCasinoVisuals();
    }

    void UpdateCasino(float dt) {
        if (!casinoOpen_) return;
        // Кинематика рулетки. Если игрок ушёл в слоты/блэкджек, гасим её:
        // иначе камера продолжит ехать к колесу уже в другом зале.
        if (casinoCineActive_ && (casinoSlotsMode_ || blackjackMode_)) {
            casinoCineActive_ = false;
            casinoCineHold_ = false;
            casinoCineAimValid_ = false;
            casinoCineFov_ = 0.0f;
            if (casinoCineBadge_) casinoCineBadge_->SetVisible(false);
        }
        UpdateCasinoPerf(dt);     // автоподстройка качества по замеру кадра
        UpdateCasino3DScene(dt);
        UpdateCasinoAnimations(dt);
        if (casinoSpinTimer_ > 0.0f) {
            casinoSpinTimer_ = Max(0.0f, casinoSpinTimer_ - dt);
            if (casinoSpinTimer_ <= 0.0f) {
                // Сначала показываем, что выпало (кинематика), и только
                // потом раздаём выплату. Иначе итог в нижнем пульте
                // перебивает крупное число.
                FinishCasinoSpin();
                if (casinoCineActive_) casinoCineHold_ = true;
            }
        }
        if (casinoCineActive_) {
            casinoCineT_ += dt;
            const CasinoCine::Frame cf = CasinoCine::Eval(casinoCineT_, casinoCineSpin_);
            // Шарик упал в лунку — отдельный короткий щелчок фишки. Именно он
            // «закрывает» спин на слух, раньше выплаты.
            if (cf.ballInPocket && !casinoCinePocketDone_) {
                casinoCinePocketDone_ = true;
                PlayCasinoSound(casinoChipSound_, 1.0f);
            }
            if (cf.finished) {
                casinoCineActive_ = false;
                casinoCineHold_ = false;
            }
        }
        UpdateCasinoCine(dt);
    }

    // Пропуск выдержки крупного плана. Работает только в фазе REVEAL —
    // посреди вращения шарика RETURN/SPACE остаются спином.
    bool SkipCasinoReveal() {
        if (!casinoCineActive_) return false;
        const CasinoCine::Frame cf = CasinoCine::Eval(casinoCineT_, casinoCineSpin_);
        if (cf.phase != CasinoCine::PH_REVEAL) return false;
        casinoCineT_ = CasinoCine::FlyBackStart(casinoCineSpin_) + 0.001f;
        casinoSpinTimer_ = 0.0f;
        casinoCineHold_ = false;
        if (casinoCineBadge_) casinoCineBadge_->SetVisible(false);
        return true;
    }

    // Клавиши магазина. Вызывается ДО HandleCasinoKey: пока панель открыта,
    // она перехватывает всё, кроме ESC (закрыть) и Q/E (вкладки).
    bool HandleSkinShopKey(int key) {
        if (!skinShopOpen_ || !skinShop_) return false;
        if (key == KEY_ESCAPE || key == KEY_Y) { CloseSkinShop(); return true; }
        if (key == KEY_Q) { skinShop_->CycleTab(-1); return true; }
        if (key == KEY_E) { skinShop_->CycleTab(1); return true; }
        if (key == KEY_C) { skinShop_->ClearSelection(); return true; }
        if (key == KEY_7) { skinShop_->SetCaseKind(SkinInv::KIND_WEAPON); return true; }
        if (key == KEY_8) { skinShop_->SetCaseKind(SkinInv::KIND_CHIP); return true; }
        if (key == KEY_9) { skinShop_->SetCaseKind(SkinInv::KIND_TILE); return true; }
        if (key == KEY_RETURN || key == KEY_SPACE) {
            // Одна клавиша на действие текущей вкладки: купить / продать /
            // апгрейд / открыть кейс. Как в казино, где SPACE — спин.
            skinShop_->Activate();
            casinoBalance_ = skinShop_->Wallet();
            return true;
        }
        return true;   // остальное панель глотает
    }

    void HandleCasinoKey(int key) {
        if (casinoDisclaimerVisible_) {
            if (key == KEY_RETURN || key == KEY_SPACE || key == KEY_ESCAPE) {
                casinoDisclaimerVisible_ = false;
                casinoDisclaimerAck_ = true;
                PlayCasinoSound(casinoChipSound_, 0.9f);
                UpdateCasinoVisuals();
            }
            return;
        }
        if (key == KEY_ESCAPE || key == KEY_J) { CloseCasino(); return; }
        // Выдержку крупного плана можно пропустить: игрок уже увидел число,
        // незачем держать его ещё пару секунд. Прыгаем сразу к возврату
        // камеры; выплата не теряется — она уже начислена в FinishCasinoSpin.
        if (casinoCineActive_ && (key == KEY_RETURN || key == KEY_SPACE) &&
            SkipCasinoReveal()) {
            return;
        }
        if (casinoSpinTimer_ > 0.0f || casinoCineHold_) return;
        if (!casinoSlotsMode_ && !blackjackMode_) {
            if (key == KEY_F) { bettingLayoutVisible_ = !bettingLayoutVisible_; UpdateCasinoVisuals(); return; }
            if (key == KEY_V) { AddRouletteChip(casinoBet_); return; }
            if (key == KEY_U || key == KEY_C) { if (key == KEY_U) rouletteRound_.Undo(); else rouletteRound_.Clear(); UpdateCasinoVisuals(); return; }
        }
        if (key == KEY_B && !blackjackActive_) { rouletteRound_.Clear(); ClearCasinoTableChips(); blackjackMode_ = !blackjackMode_; casinoSlotsMode_ = false; UpdateCasinoVisuals(); return; }
        if (blackjackMode_) {
            if (key == KEY_H || key == KEY_SPACE || key == KEY_RETURN) { BlackjackAction(0); return; }
            if (key == KEY_N) { BlackjackAction(2); return; }
            if (key == KEY_X) { BlackjackAction(3); return; }
            if (key != KEY_A && key != KEY_D && key != KEY_T) return;
            if (blackjackActive_) return;
        }
        if (key == KEY_TAB) {
            rouletteRound_.Clear();
            casinoCineActive_ = false;   // кинематика — только для рулетки
            casinoCineHold_ = false;
            if (casinoCineBadge_) casinoCineBadge_->SetVisible(false);
            casinoSlotsMode_ = !casinoSlotsMode_;
            PlayCasinoSound(casinoChipSound_, 0.75f);
            UpdateCasinoVisuals();
            return;
        }
        if (key == KEY_RETURN || key == KEY_SPACE) { StartCasinoSpin(); return; }
        if (key == KEY_Q || key == KEY_LEFT) {
            int t = (static_cast<int>(casinoBet_.type) + Casino::BET_COUNT - 1) % Casino::BET_COUNT;
            casinoBet_.type = static_cast<Casino::BetType>(t); UpdateCasinoVisuals(); PlayCasinoSound(casinoChipSound_, 0.7f); return;
        }
        if (key == KEY_E || key == KEY_RIGHT) {
            int t = (static_cast<int>(casinoBet_.type) + 1) % Casino::BET_COUNT;
            casinoBet_.type = static_cast<Casino::BetType>(t); UpdateCasinoVisuals(); PlayCasinoSound(casinoChipSound_, 0.7f); return;
        }
        if (key == KEY_A || key == KEY_DOWN) {
            casinoBet_.amount = Casino::NextChipAmount(casinoBet_.amount, -1); UpdateCasinoVisuals(); PlayCasinoSound(casinoChipSound_, 0.75f); return;
        }
        if (key == KEY_D || key == KEY_UP) {
            casinoBet_.amount = Casino::NextChipAmount(casinoBet_.amount, 1); UpdateCasinoVisuals(); PlayCasinoSound(casinoChipSound_, 0.75f); return;
        }
        if (key == KEY_W) {
            casinoBet_.number = Casino::ClampNumber(casinoBet_.number + 1); UpdateCasinoVisuals(); PlayUISound(); return;
        }
        if (key == KEY_S) {
            casinoBet_.number = Casino::ClampNumber(casinoBet_.number - 1); UpdateCasinoVisuals(); PlayUISound(); return;
        }
        if (key == KEY_R) {
            casinoBet_.number = (int)casinoRng_.Below(37); UpdateCasinoVisuals(); PlayUISound(); return;
        }
        if (key == KEY_T) {
            if (!ClaimRescue()) return;
            PlayCasinoSound(casinoJackpotSound_, 0.65f);
            SpawnCasinoJackpotBurst(casinoSlotsMode_ ? Vector3(-1.05f, 1.05f, 3.20f) : Vector3(0.0f, 1.25f, 0.0f), 24, false);
            UpdateCasinoVisuals();
            return;
        }
        if (key >= (int)KEY_0 && key <= (int)KEY_9) {
            casinoBet_.number = Clamp(key - static_cast<int>(KEY_0), 0, 9);
            casinoBet_.type = Casino::BET_NUMBER;
            UpdateCasinoVisuals(); PlayUISound(); return;
        }
    }

    void HandleCasinoClick() {
        auto* input = GetSubsystem<Input>();
        if (!input) return;
        IntVector2 mp = input->GetMousePosition();
        if (casinoDisclaimerVisible_) {
            casinoDisclaimerVisible_ = false;
            casinoDisclaimerAck_ = true;
            PlayCasinoSound(casinoChipSound_, 0.9f);
            UpdateCasinoVisuals();
            return;
        }
        if (HitUIElement(casinoCloseButton_, mp)) { CloseCasino(); return; }
        // Клик в любом месте во время показа числа = «уже видел», возвращаем
        // камеру в зал. Иначе игрок жмёт кнопку спина и попадает в «Выход».
        if (casinoCineActive_ && SkipCasinoReveal()) { PlayUISound(); return; }
        if (casinoSpinTimer_ > 0.0f || casinoCineHold_) return;

        if (bettingLayout_ && bettingLayout_->IsVisible() && HitUIElement(bettingLayout_, mp)) {
            for (int z=0; z<49; ++z) if (HitUIElement(bettingCells_[z], mp)) {
                casinoBet_ = Casino::BetForTableZone(z, casinoBet_.amount);
                AddRouletteChip(casinoBet_); return;
            }
            // Накладка поля ставок перехватывает клик только внутри себя;
        // ниже неё стол снова кликабелен, поэтому 3D-ставки не ломаются,
        // даже когда панель открыта (F).
        if (HitUIElement(bettingUndo_, mp)) rouletteRound_.Undo();
            if (HitUIElement(bettingClear_, mp)) rouletteRound_.Clear();
            if (HitUIElement(bettingAdd_, mp)) AddRouletteChip(casinoBet_);
            UpdateCasinoVisuals(); return;
        }
        if (HitUIElement(casinoInfoBtn_, mp)) {
            casinoDisclaimerVisible_ = true; UpdateCasinoVisuals(); return;
        }
        if (blackjackMode_) {
            if (HitUIElement(casinoCloseButton_, mp)) CloseCasino();
            else if (HitUIElement(casinoSpinButton_, mp) || HitUIElement(casinoQuickRedBtn_, mp)) BlackjackAction(0);
            else if (HitUIElement(casinoQuickBlackBtn_, mp)) BlackjackAction(2);
            else if (HitUIElement(casinoQuickZeroBtn_, mp)) BlackjackAction(3);
            else if (!blackjackActive_ && HitUIElement(casinoChipMinusBtn_, mp)) HandleCasinoKey(KEY_A);
            else if (!blackjackActive_ && (HitUIElement(casinoChipPlusBtn_, mp) || HitUIElement(casinoChipButton_, mp))) HandleCasinoKey(KEY_D);
            else if (!blackjackActive_ && HitUIElement(casinoTopupButton_, mp)) HandleCasinoKey(KEY_T);
            else if (!blackjackActive_ && HitUIElement(casinoModeButton_, mp)) HandleCasinoKey(KEY_B);
            return;
        }
        if (HitUIElement(casinoInfoBtn_.Get(), mp)) {
            casinoDisclaimerVisible_ = true;
            PlayUISound(); UpdateCasinoVisuals(); return;
        }
        if (HitUIElement(casinoModeButton_.Get(), mp)) {
            rouletteRound_.Clear();
            casinoCineActive_ = false;
            casinoCineHold_ = false;
            if (casinoCineBadge_) casinoCineBadge_->SetVisible(false);
            casinoSlotsMode_ = !casinoSlotsMode_;
            PlayCasinoSound(casinoChipSound_, 0.8f); UpdateCasinoVisuals(); return;
        }
        if (HitUIElement(casinoSpinButton_.Get(), mp)) { StartCasinoSpin(); return; }
        if (HitUIElement(casinoQuickRedBtn_.Get(), mp)) {
            casinoBet_.type = Casino::BET_RED; AddRouletteChip(casinoBet_); return;
        }
        if (HitUIElement(casinoQuickBlackBtn_.Get(), mp)) {
            casinoBet_.type = Casino::BET_BLACK; AddRouletteChip(casinoBet_); return;
        }
        if (HitUIElement(casinoQuickZeroBtn_.Get(), mp)) {
            casinoBet_.type = Casino::BET_NUMBER; casinoBet_.number = 0; AddRouletteChip(casinoBet_); return;
        }
        if (HitUIElement(casinoBetButton_.Get(), mp)) {
            int t = (static_cast<int>(casinoBet_.type) + 1) % Casino::BET_COUNT;
            casinoBet_.type = static_cast<Casino::BetType>(t); UpdateCasinoVisuals(); PlayCasinoSound(casinoChipSound_, 0.75f); return;
        }
        if (HitUIElement(casinoNumMinusBtn_.Get(), mp)) {
            casinoBet_.type = Casino::BET_NUMBER;
            casinoBet_.number = (casinoBet_.number + 36) % 37; UpdateCasinoVisuals(); PlayUISound(); return;
        }
        if (HitUIElement(casinoNumPlusBtn_.Get(), mp) || HitUIElement(casinoNumberButton_.Get(), mp)) {
            casinoBet_.type = Casino::BET_NUMBER;
            casinoBet_.number = (casinoBet_.number + 1) % 37; UpdateCasinoVisuals(); PlayUISound(); return;
        }
        if (HitUIElement(casinoChipMinusBtn_.Get(), mp)) {
            casinoBet_.amount = Casino::NextChipAmount(casinoBet_.amount, -1); UpdateCasinoVisuals(); PlayCasinoSound(casinoChipSound_, 0.75f); return;
        }
        if (HitUIElement(casinoChipPlusBtn_.Get(), mp) || HitUIElement(casinoChipButton_.Get(), mp)) {
            casinoBet_.amount = Casino::NextChipAmount(casinoBet_.amount, 1); UpdateCasinoVisuals(); PlayCasinoSound(casinoChipSound_, 0.75f); return;
        }
        if (HitUIElement(casinoQuickDoubleBtn_.Get(), mp)) {
            casinoBet_.amount = Casino::NextChipAmount(casinoBet_.amount, 1);
            if (casinoBet_.amount < 500) casinoBet_.amount = Casino::NextChipAmount(casinoBet_.amount, 1);
            UpdateCasinoVisuals(); PlayCasinoSound(casinoChipSound_, 0.85f); return;
        }
        if (HitUIElement(casinoTopupButton_.Get(), mp)) {
            if (!ClaimRescue()) return;
            PlayCasinoSound(casinoJackpotSound_, 0.65f);
            SpawnCasinoJackpotBurst(casinoSlotsMode_ ? Vector3(-3.05f, 1.05f, 0.25f) : Vector3(1.1f, 1.15f, 0.2f), 24, false);
            UpdateCasinoVisuals(); return;
        }
        if (HitUIElement(casinoCloseButton_.Get(), mp)) { CloseCasino(); return; }
        auto* graphics = GetSubsystem<Graphics>();
        // Верхний мёртвый пояс: раньше 130 px (толстая панель + поле ставок).
        // Панель стала 54 px, поле скрыто — оставляем только саму панель.
        if (graphics && (mp.y_ < S(66) || mp.y_ > graphics->GetHeight() - S(196))) return;
        Node* hit = PickMiniObject(casinoScene_, casinoCamNode_, mp);
        if (hit && !casinoSlotsMode_) {
            int zone = VarToInt(hit->GetVar("BetZone")) - 1;
            if (zone >= 0) {
                casinoBet_ = Casino::BetForTableZone(zone, casinoBet_.amount);
                AddRouletteChip(casinoBet_);
                if (tableChip_) tableChip_->SetEnabled(false);
                PlayCasinoSound(casinoChipSound_, 0.8f); UpdateCasinoVisuals();
            }
        }
    }

    // =========================================================================
    // СИМУЛЯТОР ПАРНОЙ «КОЧЕТ В БАНЬКЕ» (14 концовок, 57 загадок, баффы Арены)
    // =========================================================================

    void ResetBanyaUIPointers() {
        banyaPanel_ = nullptr; banyaSceneBox_ = nullptr;
        banyaRiddleBox_ = nullptr; banyaEndBox_ = nullptr; banyaStatsBox_ = nullptr;
        banyaHeatWash_ = nullptr; banyaAirWash_ = nullptr; banyaColdWash_ = nullptr; banyaEndTint_ = nullptr;
        banyaTempText_ = nullptr; banyaMoodText_ = nullptr; banyaClockText_ = nullptr;
        banyaCaptionText_ = nullptr; banyaBadgeText_ = nullptr;
        banyaBarSteam_ = nullptr; banyaBarFire_ = nullptr; banyaBarAir_ = nullptr;
        banyaBarLife_ = nullptr; banyaBarTime_ = nullptr;
        banyaRiddleQ_ = nullptr; banyaRiddleTime_ = nullptr; banyaRiddleFb_ = nullptr;
        banyaRiddleTimerBar_ = nullptr;
        for (int i = 0; i < 4; ++i) { banyaRiddleOptBg_[i] = nullptr; banyaRiddleOptTxt_[i] = nullptr; }
        for (int i = 0; i < 5; ++i) { banyaActBtnBg_[i] = nullptr; }
        banyaStatsBtnBg_ = nullptr;
        banyaEndTitle_ = nullptr; banyaEndText_ = nullptr; banyaEndHint_ = nullptr; banyaEndStats_ = nullptr;
        banyaEndBtnRestart_ = nullptr; banyaEndBtnStats_ = nullptr; banyaEndBtnBack_ = nullptr;
        banyaStatsRunText_ = nullptr; banyaStatsAllText_ = nullptr; banyaStatsCloseBtn_ = nullptr;
        lastBanyaBadge_.Clear(); lastBanyaTemp_.Clear(); lastBanyaMood_.Clear(); lastBanyaClock_.Clear();
        lastBanyaRiddleQ_.Clear(); lastBanyaRiddleTime_.Clear(); lastBanyaRiddleFb_.Clear();
        for (int i = 0; i < 5; ++i) lastBanyaBarW_[i] = -1;
    }

    static String FormatBanyaClock(float sec) {
        int s = Max(0, (int)ceilf(sec));
        int m = s / 60;
        int r = s % 60;
        return String(m) + ":" + (r < 10 ? "0" : "") + String(r);
    }

    void PlayBanyaSound(Sound* s, float gain = 0.85f) {
        if (soundSource_ && s) {
            soundSource_->SetGain(sfxVolume_ * gain);
            soundSource_->Play(s);
        }
    }

    void SetBanyaCaption(const String& txt, float holdSec = 4.0f) {
        if (banyaCaptionText_) {
            banyaCaptionText_->SetText(txt);
            banyaCaptionText_->SetOpacity(1.0f);
        }
        banyaCaptionTimer_ = holdSec;
        banyaLastWarnTime_ = timeAcc_;
    }

    SharedPtr<Material> MakeBanyaAlphaMat(const Color& col, bool additive = false) {
        auto* cache = GetSubsystem<ResourceCache>();
        SharedPtr<Material> m(new Material(context_));
        const char* techName = additive ? "Techniques/NoTextureAddAlpha.xml" : "Techniques/NoTextureUnlitAlpha.xml";
        Technique* tech = cache ? cache->GetResource<Technique>(techName) : nullptr;
        if (!tech && cache) tech = cache->GetResource<Technique>("Techniques/NoTextureAlpha.xml");
        if (!tech && fallbackMat_) tech = fallbackMat_->GetTechnique(0);
        if (tech) m->SetTechnique(0, tech);
        m->SetShaderParameter("MatDiffColor", Variant(col));
        return m;
    }

    // Создаёт полноценную 3D PBR парную «Кочет в баньке» (0% пересоздания узлов в игре!)
    void CreateBanyaScene3D() {
        if (banyaScene_) return;
        auto* cache = GetSubsystem<ResourceCache>();

        banyaScene_ = SharedPtr<Scene>(new Scene(context_));
        banyaScene_->CreateComponent<Octree>();

        // 1. Зона и динамический тёплый туман-пар парной
        Node* zoneNode = banyaScene_->CreateChild("BanyaZone");
        banyaZone_ = SharedPtr<Zone>(zoneNode->CreateComponent<Zone>());
        banyaZone_->SetBoundingBox(BoundingBox(-30.0f, 30.0f));
        banyaZone_->SetAmbientColor(Color(0.32f, 0.24f, 0.18f, 0.72f));
        banyaZone_->SetFogColor(Color(0.24f, 0.17f, 0.12f));
        banyaZone_->SetFogStart(3.5f);
        banyaZone_->SetFogEnd(14.0f);

        // 2. Камера парной — глубокий кинематографический ракурс с видом на печь, полок и окно
        banyaCamNode_ = SharedPtr<Node>(banyaScene_->CreateChild("BanyaCamera"));
        // Ракурс: чуть от двери и вбок, взгляд на печь и полок по диагонали.
        // Раньше камера стояла почти по центру и смотрела вниз — комната
        // читалась «плоско». Смещение влево даёт объём: ближний угол полка
        // уходит в перспективу, печь остаётся в левой трети кадра.
        banyaCamNode_->SetPosition(Vector3(-1.28f, 1.62f, -2.62f));
        banyaCamNode_->LookAt(Vector3(-0.45f, 1.18f, 1.35f));
        Camera* cam = banyaCamNode_->CreateComponent<Camera>();
        cam->SetFov(52.0f);
        cam->SetNearClip(0.08f);
        cam->SetFarClip(60.0f);

        banyaViewport_ = SharedPtr<Viewport>(new Viewport(context_, banyaScene_, cam));
        if (cache) {
            if (XMLFile* hwDepth = cache->GetResource<XMLFile>("RenderPaths/ForwardHWDepth.xml")) {
                SharedPtr<RenderPath> rp(new RenderPath());
                if (rp->Load(hwDepth)) banyaViewport_->SetRenderPath(rp);
            }
            banyaRenderPath_ = banyaViewport_->GetRenderPath();
            if (banyaRenderPath_) {
                if (XMLFile* bloomXml = cache->GetResource<XMLFile>("PostProcess/BloomHDR.xml"))
                    banyaRenderPath_->Append(bloomXml);
                if (XMLFile* cinemaXml = cache->GetResource<XMLFile>("PostProcess/Cinema4K.xml"))
                    banyaRenderPath_->Append(cinemaXml);
                if (XMLFile* fxaaXml = cache->GetResource<XMLFile>("PostProcess/FXAA3.xml"))
                    banyaRenderPath_->Append(fxaaXml);
                banyaRenderPath_->SetEnabled("BloomHDR", gfxGlowIdx_ > 0);
                banyaRenderPath_->SetEnabled("Cinema4K", gfxQualityIdx_ > 0);
                banyaRenderPath_->SetEnabled("FXAA3", gfxFxaa_);
                banyaRenderPath_->SetShaderParameter("BloomHDRThreshold", Variant(0.95f));
                banyaRenderPath_->SetShaderParameter("BloomHDRMix", Variant(Vector2(1.0f, 0.28f)));
                banyaRenderPath_->SetShaderParameter("CinemaExposure", Variant(1.08f));
                banyaRenderPath_->SetShaderParameter("CinemaSaturation", Variant(1.12f));
                banyaRenderPath_->SetShaderParameter("SharpenStrength", Variant(gfxSharpen_ ? 0.45f : 0.0f));
                banyaRenderPath_->SetShaderParameter("VignetteStrength", Variant(0.24f));
            }
        }

        // 3. Освещение 3D парной (живой очаг + медовый фонарь + холодный лунный свет из окна)
        float pbr = (gfxQualityIdx_ >= 2) ? 6.5f : 1.15f;
        {
            Node* fillN = banyaScene_->CreateChild("BanyaFill");
            fillN->SetDirection(Vector3(0.25f, -0.82f, 0.48f).Normalized());
            Light* fill = fillN->CreateComponent<Light>();
            fill->SetLightType(LIGHT_DIRECTIONAL);
            fill->SetColor(Color(1.0f, 0.88f, 0.72f));
            fill->SetBrightness(0.45f * pbr);
            fill->SetSpecularIntensity(0.65f);
            fill->SetCastShadows(false);

            Node* fireLN = banyaScene_->CreateChild("BanyaFireLight");
            fireLN->SetPosition(Vector3(-1.45f, 0.92f, 0.55f));
            banyaFireLight_ = SharedPtr<Light>(fireLN->CreateComponent<Light>());
            banyaFireLight_->SetLightType(LIGHT_POINT);
            banyaFireLight_->SetColor(Color(1.0f, 0.48f, 0.14f));
            banyaFireLight_->SetRange(10.5f);
            banyaFireLight_->SetBrightness(2.1f * pbr);
            banyaFireLight_->SetRadius(0.35f);
            // Тень от очага — самая выразительная в комнате: огонь пляшет, и
            // тени ходят по бревенчатой стене. На встройке оставляем, но только
            // её одну: бюджет бани = 3 источника (главный свет + огонь + лампа).
            banyaFireLight_->SetCastShadows(true);

            Node* lampLN = banyaScene_->CreateChild("BanyaLampLight");
            lampLN->SetPosition(Vector3(1.85f, 2.75f, 1.45f));
            banyaLampLight_ = SharedPtr<Light>(lampLN->CreateComponent<Light>());
            banyaLampLight_->SetLightType(LIGHT_POINT);
            banyaLampLight_->SetColor(Color(1.0f, 0.78f, 0.44f));
            banyaLampLight_->SetRange(12.0f);
            banyaLampLight_->SetBrightness(1.45f * pbr);
            banyaLampLight_->SetRadius(0.28f);
            banyaLampLight_->SetCastShadows(false);

            Node* winLN = banyaScene_->CreateChild("BanyaWindowLight");
            winLN->SetPosition(Vector3(2.85f, 1.85f, 0.45f));
            winLN->SetDirection(Vector3(-0.92f, -0.30f, 0.12f).Normalized());
            banyaWindowLight_ = SharedPtr<Light>(winLN->CreateComponent<Light>());
            banyaWindowLight_->SetLightType(LIGHT_SPOT);
            banyaWindowLight_->SetColor(Color(0.54f, 0.78f, 1.0f));
            banyaWindowLight_->SetRange(8.5f);
            banyaWindowLight_->SetFov(62.0f);
            banyaWindowLight_->SetBrightness(1.35f * pbr);
            banyaWindowLight_->SetCastShadows(false);
            // Холодный лунный спот из окна — красиво, но это ещё один проход
            // по экрану. На встройке его роль берёт холодный цвет ночной
            // подложки окна, поэтому сам источник выключаем.
            if (!Feel::KeepNeonLights(gpuTier_)) banyaWindowLight_->SetEnabled(false);
        }

        // 4. 4K PBR материалы парной
        Material* logMat     = hdBanyaLog_     ? hdBanyaLog_     : (hdCrate_ ? hdCrate_ : fallbackMat_);
        Material* plankMat   = hdBanyaPlank_   ? hdBanyaPlank_   : logMat;
        Material* stoneMat   = hdBanyaStone_   ? hdBanyaStone_   : (hdStone_ ? hdStone_ : fallbackMat_);
        Material* copperMat  = hdBanyaCopper_  ? hdBanyaCopper_  : (hdMetal_ ? hdMetal_ : metalMaterial_);
        Material* birchMat   = hdBanyaBirch_   ? hdBanyaBirch_   : plankMat;
        Material* roosterBase= hdBanyaRooster_ ? hdBanyaRooster_ : (hdFeather_ ? hdFeather_ : logMat);
        Material* ironMat    = weaponDarkMat_  ? weaponDarkMat_.Get() : (hdMetal_ ? hdMetal_ : fallbackMat_);

        banyaRoosterBodyMat_ = roosterBase->Clone();
        banyaCombMat_        = MakePBR(Color(232, 34, 30), 0.36f, 0.02f);
        SharedPtr<Material> beakMat    = MakePBR(Color(250, 178, 36), 0.28f, 0.06f);
        SharedPtr<Material> towelMat   = MakePBR(Color(246, 240, 224), 0.85f, 0.0f);
        SharedPtr<Material> towelTrim  = MakePBR(Color(198, 42, 34), 0.75f, 0.0f);
        SharedPtr<Material> eyeDarkMat = MakePBR(Color(18, 12, 10), 0.14f, 0.10f);
        SharedPtr<Material> feltCapMat = MakePBR(Color(236, 228, 212), 0.92f, 0.0f);
        SharedPtr<Material> lampGlow   = MakeHDRGlow(Color(2.4f, 1.55f, 0.65f, 1.0f));
        SharedPtr<Material> nightMat   = MakeHDRGlow(Color(0.06f, 0.14f, 0.32f, 1.0f));
        SharedPtr<Material> dialMat    = MakePBR(Color(246, 240, 224), 0.45f, 0.0f);
        SharedPtr<Material> needleMat  = MakePBR(Color(195, 32, 24), 0.35f, 0.25f);
        banyaEmberBedMat_  = MakeHDRGlow(Color(2.8f, 0.72f, 0.10f, 1.0f));
        banyaFlameMat_     = MakeHDRGlow(Color(3.4f, 1.25f, 0.18f, 1.0f));
        banyaGlassMat_     = MakeBanyaAlphaMat(Color(0.72f, 0.88f, 1.0f, 0.30f));
        banyaWaterMat_     = MakeBanyaAlphaMat(Color(0.28f, 0.72f, 0.82f, 0.76f));

        auto addObj = [&](Node* parent, const char* name, const Vector3& pos, const Vector3& scale,
                          Model* m, Material* mat, const Quaternion& rot = Quaternion::IDENTITY, bool shadow = true) -> Node* {
            Node* p = (parent ? parent : banyaScene_.Get())->CreateChild(name);
            p->SetPosition(pos);
            p->SetRotation(rot);
            p->SetScale(scale);
            StaticModel* sm = p->CreateComponent<StaticModel>();
            sm->SetModel(m ? m : boxModel_);
            sm->SetMaterial(mat ? mat : fallbackMat_);
            sm->SetCastShadows(shadow);
            return p;
        };

        // ─── Собственная геометрия сруба ──────────────────────────────────
        // Box.mdl и Cylinder.mdl из Urho3D дают ОДИН тайл текстуры на грань и
        // на всю окружность. Для сруба это приговор: 6-метровое бревно и
        // 40-сантиметровая стойка получают одинаковую картинку, волокна
        // растягиваются в полосу. Поэтому брёвна, доски полка и половицы
        // собираются здесь вручную, с UV в метрах: 1 тайл = 0.5 м вдоль
        // ствола и 1 оборот по окружности.
        // Тайлинг берётся из BanyaUv: там же его проверяет test_banya_uv, чтобы
        // однажды снова не отрендерить 6-метровое бревно одной картинкой.
        // LOG_TILE_U используется внутри addLogRun через BanyaUv::LogU().
        const float PLANK_TILE = BanyaUv::PlankTileMeters();

        auto addLogRun = [&](CustomGeometry* cg, const Vector3& a, const Vector3& b,
                             float radius, int around, bool caps) {
            const Vector3 dir = (b - a);
            const float len = dir.Length();
            if (len < 1e-4f) return;
            const Vector3 axis = dir / len;
            // Базис сечения: up/side перпендикулярны оси ствола.
            const Vector3 ref = (std::fabs(axis.y_) < 0.9f) ? Vector3::UP : Vector3::RIGHT;
            const Vector3 side = (axis.CrossProduct(ref)).Normalized();
            const Vector3 up = side.CrossProduct(axis).Normalized();

            // Профиль оцилиндровки: снизу сечение чуть срезано (бревно лежит в
            // пазу на нижнем венце), сверху — полный круг.
            auto radiusAt = [&](float ang) {
                const float c = std::cos(ang);
                return (c < -0.35f) ? radius * (1.0f - (std::fabs(c) - 0.35f) * 0.5f) : radius;
            };
            auto pointAt = [&](float ang, float t) {
                const Vector3 radial = (up * std::sin(ang) + side * std::cos(ang));
                return a + axis * (t * len) + radial * radiusAt(ang);
            };

            const int segs = Max(2, (int)(len / 0.35f));   // шаг вдоль ствола
            const float twoPi = 2.0f * 3.14159265f;
            for (int ai = 0; ai < around; ++ai) {
                const float a0 = (float)ai / (float)around * twoPi;
                const float a1 = (float)(ai + 1) / (float)around * twoPi;
                const float am = (a0 + a1) * 0.5f;
                const Vector3 nMid = (up * std::sin(am) + side * std::cos(am));

                for (int si = 0; si < segs; ++si) {
                    const float t0 = (float)si / (float)segs;
                    const float t1 = (float)(si + 1) / (float)segs;
                    const Vector3 p00 = pointAt(a0, t0), p01 = pointAt(a0, t1);
                    const Vector3 p11 = pointAt(a1, t1), p10 = pointAt(a1, t0);

                    // Обмотку определяем по факту: нормаль треугольника должна
                    // смотреть туда же, куда радиаль. Иначе бревно выворачивается
                    // наизнанку и стена исчезает снаружи.
                    const Vector3 faceN = (p01 - p00).CrossProduct(p11 - p00);
                    const bool flip = faceN.DotProduct(nMid) < 0.0f;

                    // Знак бинормали для карты нормалей: Urho3D берёт
                    // B = cross(N, T) * tangent.w. Подбираем w так, чтобы B
                    // совпал с направлением роста V (по окружности), иначе
                    // нормаль-мап разворачивается и рельеф «вдавливается».
                    const Vector3 vDir = (up * std::cos(am) - side * std::sin(am));
                    const float wSign = (nMid.CrossProduct(axis).DotProduct(vDir) >= 0.0f) ? 1.0f : -1.0f;

                    auto emit = [&](const Vector3& pos, float ang, float t) {
                        const Vector3 radial = (up * std::sin(ang) + side * std::cos(ang));
                        cg->DefineVertex(pos);
                        cg->DefineNormal(radial);
                        cg->DefineTexCoord(Vector2(BanyaUv::LogU(t * len), BanyaUv::LogV(ang)));
                        cg->DefineTangent(Vector4(axis.x_, axis.y_, axis.z_, wSign));
                        cg->DefineColor(Color::WHITE);
                    };
                    if (!flip) {
                        emit(p00, a0, t0); emit(p01, a0, t1); emit(p11, a1, t1);
                        emit(p00, a0, t0); emit(p11, a1, t1); emit(p10, a1, t0);
                    } else {
                        emit(p00, a0, t0); emit(p11, a1, t1); emit(p01, a0, t1);
                        emit(p00, a0, t0); emit(p10, a1, t0); emit(p11, a1, t1);
                    }
                }

                if (caps) {
                    // Торцы: видны в углах «в чашу». Тоже с проверкой обмотки —
                    // иначе в углу сруба остаётся дырка.
                    for (int end = 0; end < 2; ++end) {
                        const bool atA = (end == 0);
                        const Vector3 base = atA ? a : b;
                        const Vector3 nrm = atA ? -axis : axis;
                        const Vector3 c0 = base + (up * std::sin(a0) + side * std::cos(a0)) * radiusAt(a0);
                        const Vector3 c1 = base + (up * std::sin(a1) + side * std::cos(a1)) * radiusAt(a1);
                        const Vector3 faceN = (c0 - base).CrossProduct(c1 - base);
                        const bool flip = faceN.DotProduct(nrm) < 0.0f;
                        auto vert = [&](const Vector3& pos, float ang) {
                            cg->DefineVertex(pos);
                            cg->DefineNormal(nrm);
                            cg->DefineTexCoord(Vector2(0.5f + std::cos(ang) * 0.5f,
                                                       0.5f + std::sin(ang) * 0.5f));
                            cg->DefineTangent(Vector4(up.x_, up.y_, up.z_, 1.0f));
                            cg->DefineColor(Color::WHITE);
                        };
                        if (!flip) {
                            vert(base, am); vert(c0, a0); vert(c1, a1);
                        } else {
                            vert(base, am); vert(c1, a1); vert(c0, a0);
                        }
                    }
                }
            }
        };

        // Узел с одним общим мешем: все брёвна стены = один draw call.
        auto addLogWall = [&](const char* name, Material* mat) -> CustomGeometry* {
            Node* n = banyaScene_->CreateChild(name);
            CustomGeometry* cg = n->CreateComponent<CustomGeometry>();
            cg->BeginGeometry(0, TRIANGLE_LIST);
            cg->SetMaterial(mat ? mat : fallbackMat_);
            cg->SetCastShadows(true);
            return cg;
        };

        // Доска с UV в метрах (1 тайл = 1 м). Строится в локальных осях,
        // поворот и позиция — у узла. UVSwap меняет местами U и V, чтобы
        // волокно всегда шло вдоль длинной стороны.
        auto addBoardUV = [&](CustomGeometry* cg, const Vector3& size,
                              float tileMeters, bool uvSwap) {
            const float ex = size.x_ * 0.5f;
            const float ey = size.y_ * 0.5f;
            const float ez = size.z_ * 0.5f;

            // Одна грань: n — нормаль, u/v — оси на плоскости, hu/hv — полуразмеры.
            auto face = [&](const Vector3& n, const Vector3& u, const Vector3& v,
                            float hu, float hv) {
                // Смещение к плоскости грани. Раньше здесь стояла сумма ВСЕХ
                // полуразмеров: доска 0.58x0.10x6.2 получала отступ 3.44 м
                // вместо 0.05, и грани улетали от узла. Берём проекцию на n.
                const float off = std::fabs(n.x_) * ex + std::fabs(n.y_) * ey + std::fabs(n.z_) * ez;
                const Vector3 c = n * off;
                const Vector3 uu = u * hu;
                const Vector3 vv = v * hv;
                const float tu = hu * 2.0f / tileMeters;
                const float tv = hv * 2.0f / tileMeters;
                auto pt = [&](float su, float sv, float a, float b) {
                    cg->DefineVertex(c + uu * su + vv * sv);
                    cg->DefineNormal(n);
                    cg->DefineTexCoord(uvSwap ? Vector2(b, a) : Vector2(a, b));
                    cg->DefineTangent(Vector4(u.x_, u.y_, u.z_, 1.0f));
                    cg->DefineColor(Color::WHITE);
                };
                // Обмотка проверяется по знаку тройного произведения, а не
                // «на глаз»: грань, вывернутая наизнанку, отсекается backface
                // culling'ом, и доска просто исчезает с одной стороны.
                const bool flip = (u.CrossProduct(v).DotProduct(n) > 0.0f);
                if (!flip) {
                    pt(-1, -1, 0.0f, 0.0f); pt(-1, 1, 0.0f, tv); pt(1, 1, tu, tv);
                    pt(-1, -1, 0.0f, 0.0f); pt(1, 1, tu, tv); pt(1, -1, tu, 0.0f);
                } else {
                    pt(-1, -1, 0.0f, 0.0f); pt(1, 1, tu, tv); pt(-1, 1, 0.0f, tv);
                    pt(-1, -1, 0.0f, 0.0f); pt(1, -1, tu, 0.0f); pt(1, 1, tu, tv);
                }
            };

            face( Vector3::UP,      Vector3::RIGHT,  Vector3::FORWARD, ex, ez);
            face( Vector3::DOWN,    Vector3::RIGHT,  Vector3::FORWARD, ex, ez);
            face( Vector3::RIGHT,   Vector3::FORWARD, Vector3::UP,     ez, ey);
            face( Vector3::LEFT,    Vector3::FORWARD, Vector3::UP,     ez, ey);
            face( Vector3::FORWARD, Vector3::RIGHT,  Vector3::UP,      ex, ey);
            face( Vector3::BACK,    Vector3::RIGHT,  Vector3::UP,      ex, ey);
        };

        auto addBoard = [&](const char* name, Material* mat, const Vector3& center,
                            const Vector3& size, const Quaternion& rot = Quaternion::IDENTITY,
                            bool shadow = true, bool uvSwap = false) -> Node* {
            Node* n = banyaScene_->CreateChild(name);
            n->SetPosition(center);
            n->SetRotation(rot);
            CustomGeometry* cg = n->CreateComponent<CustomGeometry>();
            cg->BeginGeometry(0, TRIANGLE_LIST);
            addBoardUV(cg, size, PLANK_TILE, uvSwap);
            cg->Commit();
            cg->SetMaterial(mat ? mat : fallbackMat_);
            cg->SetCastShadows(shadow);
            return n;
        };

        // Слияние статики парной: ламели полка, половицы, балки и обвязка —
        // это ~30 отдельных нод, каждая со своим CustomGeometry и draw call.
        // Копим их в один меш (см. Banya::PlanBanyaMerge) и выгружаем одной
        // нодой: те же вершины, тот же UV, тот же материал — минус три
        // десятка вызовов. Всё, что анимируется или лежит в своей ноде
        // намеренно, копить НЕЛЬЗЯ, поэтому список материалов явный.
        Hd::Mesh benchMesh;        // доски полка (plankMat), отбрасывают тень
        Hd::Mesh benchMeshNoShadow;// половицы (plankMat), без тени
        Hd::Mesh logMesh;          // балки и обвязка (logMat), с тенью
        // Батчим только доски без наклона. Наклонённые подголовники оставлены
        // отдельными нодами: перенос произвольного кватерниона в HdKit —
        // отдельная задача, а выигрыш от трёх дощечек нулевой.
        auto addBoardBatched = [&](Hd::Mesh& mesh, Material* mat, const Vector3& center,
                                   const Vector3& size, bool shadow, bool uvSwap) -> Node* {
            (void)mat; (void)shadow;
            Hd::AddBox(mesh, center.x_, center.y_, center.z_, size.x_, size.y_, size.z_,
                       0.0f, PLANK_TILE);
            (void)uvSwap;   // HdKit уже считает UV в метрах по каждой стороне
            return nullptr;
        };

        // 5. Пол и потолок. Половицы и доски потолка — со своим UV в метрах,
        // иначе текстура вагонки растягивалась на 6 метров одной доски.
        for (int i = 0; i < 10; ++i) {
            float px = -2.75f + (float)i * 0.61f;
            addBoardBatched(benchMeshNoShadow, plankMat, Vector3(px, -0.05f, 0.15f),
                            Vector3(0.58f, 0.10f, 6.2f), false, true);
        }
        addBoardBatched(logMesh, plankMat, Vector3(0.0f, 3.35f, 0.15f),
                        Vector3(6.6f, 0.18f, 6.4f), true, false);
        {
            Node* beams = banyaScene_->CreateChild("BanyaBeams");
            CustomGeometry* cgBeams = beams->CreateComponent<CustomGeometry>();
            cgBeams->BeginGeometry(0, TRIANGLE_LIST);
            // Пять матиц вместо трёх: на широком потолке три балки давали
            // пролёт больше метра, и потолок читался плоским.
            for (int b = -2; b <= 2; ++b) {
                const float bz = (float)b * 1.42f;
                addLogRun(cgBeams, Vector3(-3.2f, 3.14f, bz), Vector3(3.2f, 3.14f, bz), 0.17f, 12, true);
            }
            cgBeams->Commit();
            cgBeams->SetMaterial(logMat);
            cgBeams->SetCastShadows(true);
        }

        // 6. СРУБ: стены из оцилиндрованных брёвен, собранных «в чашу».
        // Было: плоская подложка-коробка + по одному бревну на венец. Такой сруб
        // читается как обои с нарисованным бревном, особенно на стыках углов.
        // Теперь: брёвна идут с чередованием выноса (нечётные венцы выходят за
        // угол на полдиаметра) — это и есть настоящий замок «в чашу», он даёт
        // характерную ступенчатую тень в углах парной.
        const float logR = BanyaUv::LogRadius();   // радиус бревна ≈ 46 см
        const float logStep = BanyaUv::LogStep();  // шаг венцов (брёвна слегка вжаты)
        const int   logRows = 8;               // венцов до потолка
        const float wallZ = 2.30f;             // ось задней стены
        const float wallX = -2.86f;            // ось левой стены
        const float wallR = 2.86f;             // ось правой стены

        // Три стены = три меша = три draw call на весь сруб. Венцы чередуют
        // вынос в угол: нечётные выходят за ось на полдиаметра — это и есть
        // замок «в чашу», он даёт ступенчатую тень в углу парной.
        CustomGeometry* cgBack  = addLogWall("BanyaLogWallBack",  logMat);
        CustomGeometry* cgLeft  = addLogWall("BanyaLogWallLeft",  logMat);
        CustomGeometry* cgRight = addLogWall("BanyaLogWallRight", logMat);
        for (int r = 0; r < logRows; ++r) {
            const float ry = logR + (float)r * logStep;
            const bool outer = (r % 2) == 1;
            const float oh = outer ? logR * 1.02f : 0.0f;

            // Задняя стена — целиком.
            addLogRun(cgBack, Vector3(-3.12f + oh, ry, wallZ), Vector3(3.12f - oh, ry, wallZ),
                      logR, 16, true);
            // Левая — целиком.
            addLogRun(cgLeft, Vector3(wallX, ry, -3.12f + oh), Vector3(wallX, ry, 3.12f - oh),
                      logR, 16, true);
            // Правая — с вырезом под окно (z ≈ -0.35..1.25) и под дверь (z ≈ -2.58..-1.62).
            addLogRun(cgRight, Vector3(wallR, ry, -3.12f), Vector3(wallR, ry, -2.58f), logR, 10, false);
            addLogRun(cgRight, Vector3(wallR, ry, -1.62f), Vector3(wallR, ry, -0.35f), logR, 10, false);
            addLogRun(cgRight, Vector3(wallR, ry, 1.25f), Vector3(wallR, ry, 3.12f - oh), logR, 10, false);
        }
        cgBack->Commit();
        cgLeft->Commit();
        cgRight->Commit();

        // Пакля в межвенцовых швах: тонкие светлые валики в стыках. Без них
        // сруб читается как монолит, а шов «в чашу» — как щель в стене.
        Material* caulkMat = MakePBR(Color(198, 188, 162), 0.95f, 0.0f);
        for (int r = 0; r < logRows - 1; ++r) {
            const float sy = logR + ((float)r + 0.5f) * logStep;
            addBoard("CaulkBack", caulkMat, Vector3(0.0f, sy, wallZ - logR * 0.80f),
                     Vector3(6.20f, 0.040f, 0.045f), Quaternion::IDENTITY, false);
            addBoard("CaulkLeft", caulkMat, Vector3(wallX + logR * 0.80f, sy, 0.0f),
                     Vector3(0.045f, 0.040f, 6.20f), Quaternion::IDENTITY, false);
            addBoard("CaulkRight", caulkMat, Vector3(wallR - logR * 0.80f, sy, 2.18f),
                     Vector3(0.045f, 0.040f, 1.86f), Quaternion::IDENTITY, false);
        }

        // Вертикальные стойки по краям окна и двери — из того же бревна.
        {
            Node* jambs = banyaScene_->CreateChild("BanyaJambs");
            CustomGeometry* cgJ = jambs->CreateComponent<CustomGeometry>();
            cgJ->BeginGeometry(0, TRIANGLE_LIST);
            addLogRun(cgJ, Vector3(wallR - 0.06f, 0.0f, -0.42f), Vector3(wallR - 0.06f, 3.30f, -0.42f), 0.15f, 12, false);
            addLogRun(cgJ, Vector3(wallR - 0.06f, 0.0f,  1.32f), Vector3(wallR - 0.06f, 3.30f,  1.32f), 0.15f, 12, false);
            cgJ->Commit();
            cgJ->SetMaterial(logMat);
            cgJ->SetCastShadows(true);
        }

        // Приоткрывающаяся банная дверь справа в ближнем углу (для Воздух)
        addObj(nullptr, "DoorFrame", Vector3(2.68f, 1.10f, -1.65f), Vector3(0.18f, 2.25f, 1.05f), boxModel_, logMat);
        banyaDoor3D_ = SharedPtr<Node>(banyaScene_->CreateChild("BanyaDoorPivot"));
        banyaDoor3D_->SetPosition(Vector3(2.60f, 1.10f, -2.10f));
        addObj(banyaDoor3D_.Get(), "DoorLeaf", Vector3(0.0f, 0.0f, 0.45f), Vector3(0.08f, 2.08f, 0.90f), boxModel_, plankMat);
        addObj(banyaDoor3D_.Get(), "DoorHandle", Vector3(-0.08f, -0.05f, 0.78f), Vector3(0.06f, 0.18f, 0.06f), sphereModel_, copperMat);

        // ─── Настоящие детали сруба (а не примитивы) ──────────────────────
        // 1) Подоконник и отлив из доски: окно перестаёт «висеть» в стене.
        addBoard("WinSill", plankMat, Vector3(2.66f, 1.16f, 0.45f), Vector3(0.34f, 0.07f, 1.86f),
                 Quaternion::IDENTITY, true, true);
        // 2) Наличники вокруг окна — вертикальные доски с фаской.
        addBoard("WinCasingF", plankMat, Vector3(2.70f, 1.86f, -0.38f), Vector3(0.10f, 1.46f, 0.14f),
                 Quaternion::IDENTITY, true);
        addBoard("WinCasingB", plankMat, Vector3(2.70f, 1.86f,  1.28f), Vector3(0.10f, 1.46f, 0.14f),
                 Quaternion::IDENTITY, true);
        // 3) Дверная коробка из брёвен-стоек и притолоки — вместо плоской рамы.
        {
            Node* doorFrame = banyaScene_->CreateChild("BanyaDoorJamb");
            CustomGeometry* cgD = doorFrame->CreateComponent<CustomGeometry>();
            cgD->BeginGeometry(0, TRIANGLE_LIST);
            addLogRun(cgD, Vector3(2.70f, 0.0f, -1.58f), Vector3(2.70f, 2.30f, -1.58f), 0.10f, 10, true);
            addLogRun(cgD, Vector3(2.70f, 0.0f, -2.62f), Vector3(2.70f, 2.30f, -2.62f), 0.10f, 10, true);
            addLogRun(cgD, Vector3(2.70f, 2.28f, -2.62f), Vector3(2.70f, 2.28f, -1.58f), 0.11f, 10, false);
            cgD->Commit();
            cgD->SetMaterial(logMat);
            cgD->SetCastShadows(true);
        }
        // 4) Деревянный абажур банного фонаря на стене справа сверху
        addBoard("LampShade", plankMat, Vector3(2.05f, 2.75f, 1.75f), Vector3(0.42f, 0.48f, 0.28f));
        addObj(nullptr, "LampCore",  Vector3(2.02f, 2.75f, 1.75f), Vector3(0.24f, 0.30f, 0.16f), sphereModel_, lampGlow.Get(), Quaternion::IDENTITY, false);

        // 7. Морозное зимнее окно справа с падающими 3D-снежинками
        addObj(nullptr, "NightBackdrop", Vector3(3.35f, 1.85f, 0.45f), Vector3(0.10f, 1.65f, 2.10f), boxModel_, nightMat.Get(), Quaternion::IDENTITY, false);
        addObj(nullptr, "WinGlass",      Vector3(2.78f, 1.85f, 0.45f), Vector3(0.04f, 1.18f, 1.48f), boxModel_, banyaGlassMat_.Get(), Quaternion::IDENTITY, false);
        addObj(nullptr, "WinFrameTop",   Vector3(2.74f, 2.48f, 0.45f), Vector3(0.18f, 0.12f, 1.64f), boxModel_, logMat);
        addObj(nullptr, "WinFrameBot",   Vector3(2.74f, 1.22f, 0.45f), Vector3(0.22f, 0.14f, 1.68f), boxModel_, logMat);
        addObj(nullptr, "WinCrossV",     Vector3(2.74f, 1.85f, 0.45f), Vector3(0.12f, 1.20f, 0.07f), boxModel_, plankMat);
        addObj(nullptr, "WinCrossH",     Vector3(2.74f, 1.85f, 0.45f), Vector3(0.12f, 0.07f, 1.52f), boxModel_, plankMat);
        banyaWindowSnow3D_.Clear();
        SharedPtr<Material> snowMat = MakeHDRGlow(Color(1.4f, 1.7f, 2.1f, 1.0f));
        for (int sf = 0; sf < 14; ++sf) {
            Node* sn = addObj(nullptr, "WinSnowflake", Vector3(2.96f + (sf % 3) * 0.11f, 1.3f + (sf % 5) * 0.22f, -0.20f + (float)sf * 0.095f),
                              Vector3(0.045f, 0.045f, 0.045f), sphereModel_, snowMat.Get(), Quaternion::IDENTITY, false);
            banyaWindowSnow3D_.Push(SharedPtr<Node>(sn));
        }

        // 8. Настенный медный термометр со стрелкой
        addObj(nullptr, "ThermoRim",  Vector3(1.10f, 2.15f, 2.02f), Vector3(0.46f, 0.46f, 0.08f), cylModel_, copperMat, Quaternion(90, 0, 0));
        addObj(nullptr, "ThermoDial", Vector3(1.10f, 2.15f, 1.97f), Vector3(0.38f, 0.38f, 0.04f), cylModel_, dialMat.Get(), Quaternion(90, 0, 0));
        banyaNeedle3D_ = SharedPtr<Node>(banyaScene_->CreateChild("ThermoNeedlePivot"));
        banyaNeedle3D_->SetPosition(Vector3(1.10f, 2.15f, 1.94f));
        addObj(banyaNeedle3D_.Get(), "ThermoNeedle", Vector3(0.0f, 0.075f, 0.0f), Vector3(0.022f, 0.16f, 0.015f), boxModel_, needleMat.Get());

        // 9. Печь-каменка «Царь-Пар» слева: каменный подиум, чугунная топка, угли, 3D огонь, дымоход, 22 камня
        addObj(nullptr, "StoveHearth", Vector3(-1.82f, 0.10f, 0.72f), Vector3(1.65f, 0.20f, 1.55f), boxModel_, stoneMat);
        addObj(nullptr, "StoveBackShield", Vector3(-2.55f, 1.30f, 0.72f), Vector3(0.16f, 2.40f, 1.65f), boxModel_, stoneMat);
        addObj(nullptr, "StoveBody",   Vector3(-1.82f, 0.68f, 0.72f), Vector3(1.12f, 0.96f, 1.06f), boxModel_, ironMat);
        addObj(nullptr, "StoveCollar", Vector3(-1.82f, 1.18f, 0.72f), Vector3(1.20f, 0.10f, 1.14f), boxModel_, copperMat);
        addObj(nullptr, "StovePipe",   Vector3(-2.05f, 2.28f, 1.02f), Vector3(0.28f, 2.15f, 0.28f), cylModel_, copperMat);
        addObj(nullptr, "StoveFlange", Vector3(-2.05f, 3.22f, 1.02f), Vector3(0.56f, 0.06f, 0.56f), cylModel_, ironMat);
        // Топочный зев + светящиеся угли + анимированные лепестки пламени
        addObj(nullptr, "StoveDoorOpen", Vector3(-1.24f, 0.52f, 0.30f), Vector3(0.06f, 0.38f, 0.34f), boxModel_, ironMat, Quaternion(0, -48, 0));
        addObj(nullptr, "EmberBed",    Vector3(-1.55f, 0.36f, 0.72f), Vector3(0.68f, 0.14f, 0.62f), boxModel_, banyaEmberBedMat_.Get(), Quaternion::IDENTITY, false);
        banyaFlamesRoot3D_ = SharedPtr<Node>(banyaScene_->CreateChild("BanyaFlamesRoot"));
        banyaFlamesRoot3D_->SetPosition(Vector3(-1.42f, 0.42f, 0.68f));
        for (int f = 0; f < 5; ++f) {
            float fx = -0.14f + (float)f * 0.07f;
            float fz = ((f % 2) == 0 ? 0.08f : -0.06f);
            addObj(banyaFlamesRoot3D_.Get(), "Flame", Vector3(fx, 0.14f, fz), Vector3(0.11f, 0.28f + (f % 3) * 0.07f, 0.11f),
                   coneModel_, banyaFlameMat_.Get(), Quaternion::IDENTITY, false);
        }
        // Куча из 22 объёмных 3D-камней габбро-диабаза сверху печи (раскаляются от температуры!)
        banyaStoneMats_.Clear();
        for (int st = 0; st < 22; ++st) {
            SharedPtr<Material> smat = stoneMat->Clone();
            banyaStoneMats_.Push(smat);
            int layer = (st < 12) ? 0 : (st < 19 ? 1 : 2);
            float rad = (layer == 0) ? 0.38f : (layer == 1 ? 0.23f : 0.08f);
            float ang = (float)st * 2.39996f;
            float sy  = 1.24f + (float)layer * 0.12f;
            Vector3 sp(-1.72f + cosf(ang) * rad, sy, 0.68f + sinf(ang) * rad * 0.85f);
            Vector3 ss(0.24f + (st % 3) * 0.04f, 0.17f + (st % 2) * 0.04f, 0.22f + ((st + 1) % 3) * 0.03f);
            addObj(nullptr, "BanyaHotStone", sp, ss, sphereModel_, smat.Get(), Quaternion((float)(st * 37), (float)(st * 53), 0.0f));
        }

        // 10. Двухъярусный липовый полок + подголовник + дубовая шайка с водой + медный ковш
        // Полок: настоящий настил из ламелей с зазорами. Раньше это была одна
        // доска 3.15×1.32 — на ней не видно ни швов, ни толщины, поверхность
        // выглядела наклеенной картинкой. Ламели дают швы, которые ловят свет.
        const int   lamellaCount = 11;
        const float benchX0 = -0.92f, benchX1 = 2.18f;
        const float benchLen = benchX1 - benchX0;
        const float lamW = benchLen / (float)lamellaCount;
        for (int L = 0; L < lamellaCount; ++L) {
            const float lx = benchX0 + lamW * ((float)L + 0.5f);
            addBoardBatched(benchMesh, plankMat, Vector3(lx, 0.86f, 1.32f),
                            Vector3(lamW * 0.86f, 0.085f, 1.32f), true, true);
        }
        // Лобовая доска полка + два несущих бруса под настилом (видно издалека).
        addBoardBatched(benchMesh, plankMat, Vector3(0.62f, 0.80f, 0.68f),
                        Vector3(benchLen + 0.04f, 0.20f, 0.07f), true, false);
        for (int bb = 0; bb <= 2; ++bb) {
            const float bx = benchX0 + benchLen * (float)bb / 2.0f;
            addBoardBatched(benchMesh, plankMat, Vector3(bx, 0.62f, 1.32f),
                            Vector3(0.09f, 0.36f, 0.11f), true, true);
        }
        // Подголовник — из трёх отдельных дощечек, как настоящий.
        for (int hp = 0; hp < 3; ++hp) {
            addBoard("HeadrestSlat", plankMat,
                     Vector3(1.58f, 0.955f + (float)hp * 0.052f, 1.32f),
                     Vector3(0.46f, 0.045f, 0.86f - (float)hp * 0.10f),
                     Quaternion((float)(hp - 1) * 4.0f, 0, -14.0f), true, true);
        }
        // Нижняя ступень: тоже из ламелей, но уже и с зазором.
        for (int L = 0; L < 9; ++L) {
            const float lx = -0.60f + 0.325f * ((float)L + 0.5f);
            addBoardBatched(benchMesh, plankMat, Vector3(lx, 0.44f, 0.28f),
                            Vector3(0.325f * 0.84f, 0.075f, 0.82f), true, true);
        }
        addBoardBatched(benchMesh, plankMat, Vector3(-0.58f, 0.22f, 0.28f),
                        Vector3(0.14f, 0.44f, 0.72f), true, true);
        addBoardBatched(benchMesh, plankMat, Vector3( 2.08f, 0.22f, 0.28f),
                        Vector3(0.14f, 0.44f, 0.72f), true, true);

        // Выгрузка батча: три ноды вместо тридцати. Доски полка и половицы
        // мерились сантиметрами, а каждая была отдельным draw call — именно
        // такие вызовы и душат встроенную графику, а не полигоны.
        {
            auto emitBanyaBatch = [this](Hd::Mesh& mesh, Material* mat, const char* name, bool shadow) {
                if (mesh.Empty()) return;
                Node* n = banyaScene_->CreateChild(name);
                CustomGeometry* cg = n->CreateComponent<CustomGeometry>();
                cg->BeginGeometry(0, TRIANGLE_LIST);
                for (const Hd::Vertex& v : mesh.verts) {
                    cg->DefineVertex(Vector3(v.x, v.y, v.z));
                    cg->DefineNormal(Vector3(v.nx, v.ny, v.nz));
                    cg->DefineTexCoord(Vector2(v.u, v.v));
                    cg->DefineTangent(Vector4(v.tx, v.ty, v.tz, v.tw));
                    cg->DefineColor(Color::WHITE);
                }
                cg->Commit();
                cg->SetMaterial(mat ? mat : fallbackMat_);
                cg->SetCastShadows(shadow);
            };
            emitBanyaBatch(benchMesh,         plankMat, "BanyaBenchBatch",        true);
            emitBanyaBatch(benchMeshNoShadow, plankMat, "BanyaFloorBatch",        false);
            emitBanyaBatch(logMesh,           plankMat, "BanyaTimberBatch",       true);
            // Диагностика: сколько вызовов реально ушло в батч. Состав
            // повторяет то, что выше ушло в three меша, плюс динамика, которая
            // обязана остаться отдельной (дверь, ковш, веник, Кочет, пламя).
            Banya::BanyaMergeItem stats[] = {
                {"floor", 0, false, false}, {"lamella", 0, true, false},
                {"bearer", 0, true, false}, {"ceiling", 0, true, false},
                {"door", 1, true, true},    {"ladle", 1, true, true},
                {"venik", 1, true, true},   {"rooster", 1, true, true},
                {"flame", 2, false, true},  {"stones", 2, true, true},
            };
            const Banya::BanyaMergePlan plan = Banya::PlanBanyaMerge(stats, 10);
            banyaBatchSaved_ = plan.before - plan.groups;
        }

        // Контактные тени парной: под печью, под полком и под бочкой. Пол в
        // парной — доски на y=-0.05, пятно кладём на 0.0.
        {
            Hd::Mesh spot;
            AddShadowBlob(spot, -1.82f, 0.72f, 1.15f, 0.0f);   // печь
            AddShadowBlob(spot,  1.80f, 1.32f, 1.55f, 0.0f);   // полок
            AddShadowBlob(spot, -0.35f, 0.20f, 0.45f, 0.0f);   // шайка
            EmitShadowBlobs(banyaScene_.Get(), spot, "BanyaContactShadows");
        }

        // Дубовая шайка на нижнем полке + два медных обруча + вода + подвижный медный ковш
        // Шайка собирается из клёпок: один цилиндр с растянутой текстурой
        // читался как пластиковое ведро. 16 клёпок дают и силуэт, и швы.
        {
            Node* tub = banyaScene_->CreateChild("BanyaTubStaves");
            CustomGeometry* cgT = tub->CreateComponent<CustomGeometry>();
            cgT->BeginGeometry(0, TRIANGLE_LIST);
            const Vector3 tubC(-0.35f, 0.70f, 0.20f);
            const float tubR = 0.28f, tubH = 0.42f;
            const int staves = 16;
            for (int st = 0; st < staves; ++st) {
                const float a0 = (float)st / (float)staves * 2.0f * 3.14159265f;
                const float a1 = (float)(st + 1) / (float)staves * 2.0f * 3.14159265f;
                const Vector3 n0(std::cos(a0), 0.0f, std::sin(a0));
                const Vector3 n1(std::cos(a1), 0.0f, std::sin(a1));
                const float rTop = tubR * 1.06f;   // клёпки расходятся кверху
                auto emit = [&](const Vector3& n, float ang, float y, float r) {
                    cgT->DefineVertex(tubC + n * r + Vector3(0.0f, y, 0.0f));
                    cgT->DefineNormal(n);
                    cgT->DefineTexCoord(Vector2(ang / (2.0f * 3.14159265f), (y + tubH * 0.5f) / PLANK_TILE));
                    cgT->DefineTangent(Vector4(0.0f, 1.0f, 0.0f, 1.0f));
                    cgT->DefineColor(Color::WHITE);
                };
                // Внешняя сторона клёпки (с зазором 6% — шов между клёпками).
                const float gap = 0.04f;
                const Vector3 nA0(std::cos(a0 + gap), 0.0f, std::sin(a0 + gap));
                const Vector3 nA1(std::cos(a1 - gap), 0.0f, std::sin(a1 - gap));
                emit(nA0, a0 + gap, -tubH * 0.5f, tubR);
                emit(nA0, a0 + gap,  tubH * 0.5f, rTop);
                emit(nA1, a1 - gap,  tubH * 0.5f, rTop);
                emit(nA0, a0 + gap, -tubH * 0.5f, tubR);
                emit(nA1, a1 - gap,  tubH * 0.5f, rTop);
                emit(nA1, a1 - gap, -tubH * 0.5f, tubR);
                (void)n0; (void)n1;
            }
            cgT->Commit();
            cgT->SetMaterial(plankMat);
            cgT->SetCastShadows(true);
        }
        addObj(nullptr, "TubHoopT",  Vector3(-0.35f, 0.84f, 0.20f), Vector3(0.59f, 0.05f, 0.59f), cylModel_, copperMat);
        addObj(nullptr, "TubHoopB",  Vector3(-0.35f, 0.56f, 0.20f), Vector3(0.59f, 0.05f, 0.59f), cylModel_, copperMat);
        addObj(nullptr, "TubWater",  Vector3(-0.35f, 0.89f, 0.20f), Vector3(0.49f, 0.03f, 0.49f), cylModel_, banyaWaterMat_.Get(), Quaternion::IDENTITY, false);

        banyaLadle3D_ = SharedPtr<Node>(banyaScene_->CreateChild("BanyaCopperLadle"));
        banyaLadle3D_->SetPosition(Vector3(-0.35f, 0.95f, 0.20f));
        addObj(banyaLadle3D_.Get(), "LadleCup",    Vector3(0.0f, 0.0f, 0.0f),   Vector3(0.20f, 0.12f, 0.20f), cylModel_, copperMat);
        addObj(banyaLadle3D_.Get(), "LadleShaft",  Vector3(0.26f, 0.08f, 0.0f), Vector3(0.46f, 0.032f, 0.032f), boxModel_, copperMat, Quaternion(0, 0, 18));
        addObj(banyaLadle3D_.Get(), "LadleHandle", Vector3(0.49f, 0.16f, 0.0f), Vector3(0.20f, 0.055f, 0.055f), boxModel_, plankMat,  Quaternion(0, 0, 18));

        // 11. 3D Берёзовый веник (ручка + 7 пучков 4K листвы BanyaBirch)
        banyaVenik3D_ = SharedPtr<Node>(banyaScene_->CreateChild("BanyaBirchVenik"));
        banyaVenik3D_->SetPosition(Vector3(-0.38f, 1.88f, 1.88f));
        addObj(banyaVenik3D_.Get(), "VenikHandle", Vector3(0.0f, -0.26f, 0.0f), Vector3(0.07f, 0.28f, 0.07f), cylModel_, plankMat);
        for (int lf = 0; lf < 7; ++lf) {
            float ox = (float)((lf % 3) - 1) * 0.11f;
            float oy = 0.04f + (float)(lf / 3) * 0.14f;
            float oz = ((lf % 2) == 0 ? 0.05f : -0.05f);
            addObj(banyaVenik3D_.Get(), "VenikLeaf", Vector3(ox, oy, oz), Vector3(0.26f, 0.34f, 0.12f),
                   sphereModel_, birchMat, Quaternion((float)(lf * 17 - 30), (float)(lf * 29), (float)(lf * 13 - 25)));
        }

        // 12. Главный герой — 3D КОЧЕТ СМОТРЯЩЕГО на верхнем полке (4K PBR BanyaRooster!)
        banyaRooster3D_ = SharedPtr<Node>(banyaScene_->CreateChild("BanyaRooster3D"));
        banyaRooster3D_->SetPosition(Vector3(0.62f, 1.32f, 1.25f));
        banyaRooster3D_->SetRotation(Quaternion(0.0f, 165.0f, 0.0f));

        addObj(banyaRooster3D_.Get(), "RoosterTorso",  Vector3(0.0f, 0.0f, 0.0f),    Vector3(0.76f, 0.72f, 0.84f), sphereModel_, banyaRoosterBodyMat_.Get());
        addObj(banyaRooster3D_.Get(), "RoosterTowel",  Vector3(0.0f, -0.18f, 0.0f),  Vector3(0.80f, 0.34f, 0.82f), cylModel_,    towelMat.Get());
        addObj(banyaRooster3D_.Get(), "RoosterStripe", Vector3(0.0f, -0.22f, 0.0f),  Vector3(0.82f, 0.06f, 0.84f), cylModel_,    towelTrim.Get());

        banyaRoosterWingL3D_ = SharedPtr<Node>(banyaRooster3D_->CreateChild("WingL"));
        banyaRoosterWingL3D_->SetPosition(Vector3(-0.38f, 0.05f, 0.02f));
        addObj(banyaRoosterWingL3D_.Get(), "WingLMesh", Vector3(-0.08f, -0.06f, 0.0f), Vector3(0.22f, 0.50f, 0.42f), sphereModel_, banyaRoosterBodyMat_.Get(), Quaternion(0, 0, 18));

        banyaRoosterWingR3D_ = SharedPtr<Node>(banyaRooster3D_->CreateChild("WingR"));
        banyaRoosterWingR3D_->SetPosition(Vector3(0.38f, 0.05f, 0.02f));
        addObj(banyaRoosterWingR3D_.Get(), "WingRMesh", Vector3(0.08f, -0.06f, 0.0f), Vector3(0.22f, 0.50f, 0.42f), sphereModel_, banyaRoosterBodyMat_.Get(), Quaternion(0, 0, -18));

        banyaRoosterTail3D_ = SharedPtr<Node>(banyaRooster3D_->CreateChild("TailFan"));
        banyaRoosterTail3D_->SetPosition(Vector3(0.0f, 0.16f, -0.44f));
        for (int tf = -2; tf <= 2; ++tf) {
            addObj(banyaRoosterTail3D_.Get(), "TailFeather", Vector3((float)tf * 0.09f, 0.18f - fabsf((float)tf) * 0.04f, -0.14f),
                   Vector3(0.11f, 0.48f, 0.18f), coneModel_, banyaRoosterBodyMat_.Get(), Quaternion(-38.0f, (float)tf * 14.0f, 0.0f));
        }

        banyaRoosterHead3D_ = SharedPtr<Node>(banyaRooster3D_->CreateChild("Head"));
        banyaRoosterHead3D_->SetPosition(Vector3(0.0f, 0.46f, 0.22f));
        addObj(banyaRoosterHead3D_.Get(), "Skull",  Vector3(0.0f, 0.0f, 0.0f),     Vector3(0.46f, 0.44f, 0.46f), sphereModel_, banyaRoosterBodyMat_.Get());
        addObj(banyaRoosterHead3D_.Get(), "BeakU",  Vector3(0.0f, -0.03f, 0.27f),  Vector3(0.12f, 0.09f, 0.24f), coneModel_,   beakMat.Get(), Quaternion(95, 0, 0));
        addObj(banyaRoosterHead3D_.Get(), "WattleL",Vector3(-0.06f, -0.16f, 0.18f),Vector3(0.07f, 0.14f, 0.07f), sphereModel_, banyaCombMat_.Get());
        addObj(banyaRoosterHead3D_.Get(), "WattleR",Vector3( 0.06f, -0.16f, 0.18f),Vector3(0.07f, 0.14f, 0.07f), sphereModel_, banyaCombMat_.Get());
        // 3-зубцовый красный гребень
        addObj(banyaRoosterHead3D_.Get(), "Comb1", Vector3(0.0f, 0.25f, 0.06f),  Vector3(0.09f, 0.19f, 0.12f), sphereModel_, banyaCombMat_.Get());
        addObj(banyaRoosterHead3D_.Get(), "Comb2", Vector3(0.0f, 0.27f, -0.04f), Vector3(0.09f, 0.22f, 0.12f), sphereModel_, banyaCombMat_.Get());
        addObj(banyaRoosterHead3D_.Get(), "Comb3", Vector3(0.0f, 0.22f, -0.14f), Vector3(0.08f, 0.17f, 0.11f), sphereModel_, banyaCombMat_.Get());
        // Живые глаза и веки
        addObj(banyaRoosterHead3D_.Get(), "EyeL", Vector3(-0.14f, 0.06f, 0.19f), Vector3(0.075f, 0.075f, 0.06f), sphereModel_, eyeDarkMat.Get());
        addObj(banyaRoosterHead3D_.Get(), "EyeR", Vector3( 0.14f, 0.06f, 0.19f), Vector3(0.075f, 0.075f, 0.06f), sphereModel_, eyeDarkMat.Get());
        banyaRoosterEyeL3D_ = SharedPtr<Node>(addObj(banyaRoosterHead3D_.Get(), "EyelidL", Vector3(-0.14f, 0.10f, 0.19f), Vector3(0.088f, 0.01f, 0.07f), sphereModel_, banyaRoosterBodyMat_.Get()));
        banyaRoosterEyeR3D_ = SharedPtr<Node>(addObj(banyaRoosterHead3D_.Get(), "EyelidR", Vector3( 0.14f, 0.10f, 0.19f), Vector3(0.088f, 0.01f, 0.07f), sphereModel_, banyaRoosterBodyMat_.Get()));

        // Банная войлочная шапочка + золотая корона Смотрящего
        banyaRoosterCap3D_ = SharedPtr<Node>(banyaRoosterHead3D_->CreateChild("BanyaFeltCap"));
        banyaRoosterCap3D_->SetPosition(Vector3(0.0f, 0.14f, -0.02f));
        addObj(banyaRoosterCap3D_.Get(), "CapBell", Vector3(0.0f, 0.06f, 0.0f),  Vector3(0.50f, 0.34f, 0.50f), coneModel_, feltCapMat.Get());
        addObj(banyaRoosterCap3D_.Get(), "CapBrim", Vector3(0.0f, -0.08f, 0.0f), Vector3(0.54f, 0.08f, 0.54f), cylModel_,  feltCapMat.Get());

        banyaRoosterCrown3D_ = SharedPtr<Node>(banyaRoosterHead3D_->CreateChild("BanyaStewardCrown"));
        banyaRoosterCrown3D_->SetPosition(Vector3(0.0f, 0.34f, 0.0f));
        addObj(banyaRoosterCrown3D_.Get(), "CrownRing", Vector3(0.0f, 0.0f, 0.0f), Vector3(0.32f, 0.09f, 0.32f), cylModel_, copperMat);
        for (int cp = 0; cp < 5; ++cp) {
            float ca = (float)cp * 1.2566f;
            addObj(banyaRoosterCrown3D_.Get(), "CrownTip", Vector3(cosf(ca) * 0.12f, 0.08f, sinf(ca) * 0.12f),
                   Vector3(0.06f, 0.12f, 0.06f), coneModel_, copperMat);
        }
        banyaRoosterCrown3D_->SetEnabled(false);

        // 13. Кольцевой пул из 48 3D частиц (0 аллокаций в рантайме!)
        banya3DFxPool_.Clear();
        banya3DFxCursor_ = 0;
        for (int i = 0; i < 48; ++i) {
            Banya3DFxMote m;
            m.mat_ = MakeBanyaAlphaMat(Color(1.0f, 1.0f, 1.0f, 0.0f), false);
            m.node_ = SharedPtr<Node>(banyaScene_->CreateChild("BanyaFxMote"));
            m.node_->SetEnabled(false);
            StaticModel* sm = m.node_->CreateComponent<StaticModel>();
            sm->SetModel(sphereModel_ ? sphereModel_ : boxModel_);
            sm->SetMaterial(m.mat_.Get());
            sm->SetCastShadows(false);
            banya3DFxPool_.Push(m);
        }
    }

    void SpawnBanya3DParticle(const Vector3& pos, const Vector3& vel, float ttl, float sz, int kind) {
        if (banya3DFxPool_.Empty()) return;
        Banya3DFxMote& m = banya3DFxPool_[banya3DFxCursor_];
        banya3DFxCursor_ = (banya3DFxCursor_ + 1) % (int)banya3DFxPool_.Size();

        m.pos_ = pos;
        m.vel_ = vel;
        m.life_ = 0.0f;
        m.ttl_ = Max(0.2f, ttl);
        m.baseScale_ = sz;
        m.spin_ = (float)((RandMod(160)) - 80);
        m.kind_ = kind;
        m.active_ = true;

        if (m.node_) {
            m.node_->SetPosition(pos);
            m.node_->SetScale(Vector3::ONE * sz);
            m.node_->SetEnabled(true);
        }
    }

    void CreateBanyaPanel() {
        if (banyaPanel_) return;
        RefreshUIScale();
        auto* ui = GetSubsystem<UI>();
        auto* gfx = GetSubsystem<Graphics>();
        if (!ui || !gfx) return;
        UIElement* root = ui->GetRoot();
        int sw = gfx->GetWidth(), sh = gfx->GetHeight();

        banyaPanel_ = root->CreateChild<UIElement>("BanyaPanel");
        banyaPanel_->SetSize(sw, sh);
        banyaPanel_->SetPriority(700);

        // Прозрачный контейнер поверх реальной 3D PBR сцены парной
        banyaSceneBox_ = banyaPanel_->CreateChild<UIElement>("BanyaSceneOverlay");
        banyaSceneBox_->SetSize(sw, sh);

        // Тонкие полноэкранные эффекты опасности/концовок (alpha=0 в норме)
        banyaColdWash_ = banyaSceneBox_->CreateChild<BorderImage>();
        banyaColdWash_->SetSize(sw, sh);
        banyaColdWash_->SetColor(Color(0.55f, 0.82f, 0.98f, 0.0f));

        banyaHeatWash_ = banyaSceneBox_->CreateChild<BorderImage>();
        banyaHeatWash_->SetSize(sw, sh);
        banyaHeatWash_->SetColor(Color(1.0f, 0.24f, 0.05f, 0.0f));

        banyaAirWash_ = banyaSceneBox_->CreateChild<BorderImage>();
        banyaAirWash_->SetSize(sw, sh);
        banyaAirWash_->SetColor(Color(0.03f, 0.06f, 0.03f, 0.0f));

        banyaEndTint_ = banyaSceneBox_->CreateChild<BorderImage>();
        banyaEndTint_->SetSize(sw, sh);
        banyaEndTint_->SetColor(Color(0.0f, 0.0f, 0.0f, 0.0f));

        // Верхняя компактная плашка CHIKENGUN 2.5
        BorderImage* topStrip = banyaPanel_->CreateChild<BorderImage>();
        topStrip->SetPosition(0, 0);
        topStrip->SetSize(sw, S(36));
        topStrip->SetColor(Color(0.08f, 0.04f, 0.02f, 0.78f));

        banyaBadgeText_ = topStrip->CreateChild<Text>();
        banyaBadgeText_->SetFont(font_, SF(14));
        banyaBadgeText_->SetPosition(S(18), S(8));
        banyaBadgeText_->SetColor(Color(1.0f, 0.86f, 0.62f, 1.0f));
        StyleCrispText(banyaBadgeText_);

        // Полупрозрачная карточка термометра и 4 шкал слева сверху
        BorderImage* hudCard = banyaSceneBox_->CreateChild<BorderImage>();
        hudCard->SetPosition(S(18), S(50));
        hudCard->SetSize(S(230), S(182));
        hudCard->SetColor(Color(0.09f, 0.05f, 0.03f, 0.74f));

        banyaTempText_ = hudCard->CreateChild<Text>();
        banyaTempText_->SetFont(font_, SF(28));
        banyaTempText_->SetPosition(S(14), S(8));
        banyaTempText_->SetColor(Color(1.0f, 0.87f, 0.68f, 1.0f));
        StyleCrispText(banyaTempText_, true);

        banyaMoodText_ = hudCard->CreateChild<Text>();
        banyaMoodText_->SetFont(font_, SF(13));
        banyaMoodText_->SetPosition(S(14), S(46));
        banyaMoodText_->SetColor(Color(0.96f, 0.90f, 0.80f, 0.92f));
        StyleCrispText(banyaMoodText_);

        const char* barNames[4] = { "ПАР", "ПЕЧЬ", "ВОЗДУХ", "КОЧЕТ" };
        Color barCols[4] = {
            Color(1.0f, 0.74f, 0.45f, 1.0f),
            Color(1.0f, 0.38f, 0.16f, 1.0f),
            Color(0.42f, 0.80f, 0.94f, 1.0f),
            Color(0.45f, 0.82f, 0.42f, 1.0f)
        };
        SharedPtr<BorderImage>* barTargets[4] = { &banyaBarSteam_, &banyaBarFire_, &banyaBarAir_, &banyaBarLife_ };
        for (int i = 0; i < 4; ++i) {
            Text* lbl = hudCard->CreateChild<Text>();
            lbl->SetFont(font_, SF(11));
            lbl->SetText(barNames[i]);
            lbl->SetPosition(S(14), S(74 + i * 24));
            lbl->SetColor(Color(0.92f, 0.84f, 0.72f, 0.88f));
            StyleCrispText(lbl);

            BorderImage* trk = hudCard->CreateChild<BorderImage>();
            trk->SetPosition(S(78), S(79 + i * 24));
            trk->SetSize(S(134), S(8));
            trk->SetColor(Color(1.0f, 1.0f, 1.0f, 0.16f));

            BorderImage* fill = trk->CreateChild<BorderImage>();
            fill->SetSize(S(60), S(8));
            fill->SetColor(barCols[i]);
            *(barTargets[i]) = SharedPtr<BorderImage>(fill);
        }

        // Таймер 3:00 по центру сверху
        BorderImage* clockCard = banyaSceneBox_->CreateChild<BorderImage>();
        clockCard->SetPosition(sw / 2 - S(105), S(48));
        clockCard->SetSize(S(210), S(54));
        clockCard->SetColor(Color(0.09f, 0.05f, 0.03f, 0.74f));

        banyaClockText_ = clockCard->CreateChild<Text>();
        banyaClockText_->SetFont(font_, SF(16));
        banyaClockText_->SetTextAlignment(HA_CENTER);
        banyaClockText_->SetPosition(S(8), S(7));
        banyaClockText_->SetWidth(S(194));
        banyaClockText_->SetColor(Color(1.0f, 0.91f, 0.78f, 1.0f));
        StyleCrispText(banyaClockText_);

        BorderImage* timeTrk = clockCard->CreateChild<BorderImage>();
        timeTrk->SetPosition(S(18), S(36));
        timeTrk->SetSize(S(174), S(7));
        timeTrk->SetColor(Color(1.0f, 1.0f, 1.0f, 0.16f));
        banyaBarTime_ = timeTrk->CreateChild<BorderImage>();
        banyaBarTime_->SetSize(S(174), S(7));
        banyaBarTime_->SetColor(Color(1.0f, 0.78f, 0.42f, 1.0f));

        // Кнопка Статистика [6] справа сверху
        banyaStatsBtnBg_ = banyaSceneBox_->CreateChild<BorderImage>();
        banyaStatsBtnBg_->SetPosition(sw - S(178), S(50));
        banyaStatsBtnBg_->SetSize(S(160), S(38));
        banyaStatsBtnBg_->SetColor(Color(0.16f, 0.09f, 0.04f, 0.82f));
        Text* stLbl = banyaStatsBtnBg_->CreateChild<Text>();
        stLbl->SetFont(font_, SF(13));
        stLbl->SetText("Статистика");
        stLbl->SetTextAlignment(HA_CENTER);
        stLbl->SetPosition(S(6), S(9));
        stLbl->SetWidth(S(148));
        stLbl->SetColor(Color(1.0f, 0.89f, 0.74f, 1.0f));
        StyleCrispText(stLbl);

        // Живая карточка загадки смотрящего
        int rW = Min(sw - S(40), S(680));
        banyaRiddleBox_ = banyaSceneBox_->CreateChild<BorderImage>();
        banyaRiddleBox_->SetPosition((sw - rW) / 2, sh - S(308));
        banyaRiddleBox_->SetSize(rW, S(196));
        static_cast<BorderImage*>(banyaRiddleBox_.Get())->SetColor(Color(0.12f, 0.06f, 0.03f, 0.90f));
        banyaRiddleBox_->SetVisible(false);

        Text* rKick = banyaRiddleBox_->CreateChild<Text>();
        rKick->SetFont(font_, SF(12));
        rKick->SetText("Загадка");
        rKick->SetPosition(S(14), S(8));
        rKick->SetColor(Color(0.96f, 0.82f, 0.62f, 0.88f));
        StyleCrispText(rKick);

        banyaRiddleTime_ = banyaRiddleBox_->CreateChild<Text>();
        banyaRiddleTime_->SetFont(font_, SF(13));
        banyaRiddleTime_->SetPosition(rW - S(64), S(8));
        banyaRiddleTime_->SetColor(Color(1.0f, 0.85f, 0.55f, 1.0f));
        StyleCrispText(banyaRiddleTime_);

        banyaRiddleQ_ = banyaRiddleBox_->CreateChild<Text>();
        banyaRiddleQ_->SetFont(font_, SF(15));
        banyaRiddleQ_->SetPosition(S(14), S(29));
        banyaRiddleQ_->SetWidth(rW - S(28));
        banyaRiddleQ_->SetWordwrap(true);
        banyaRiddleQ_->SetColor(Color(1.0f, 0.95f, 0.87f, 1.0f));
        StyleCrispText(banyaRiddleQ_);

        static const char* optKeys[4] = { "[Q] ", "[W] ", "[E] ", "[R] " };
        int optW = (rW - S(36)) / 2;
        for (int i = 0; i < 4; ++i) {
            BorderImage* ob = banyaRiddleBox_->CreateChild<BorderImage>();
            ob->SetPosition(S(14) + (i % 2) * (optW + S(8)), S(76) + (i / 2) * S(38));
            ob->SetSize(optW, S(33));
            ob->SetColor(Color(0.28f, 0.17f, 0.09f, 0.92f));
            banyaRiddleOptBg_[i] = SharedPtr<BorderImage>(ob);

            Text* ot = ob->CreateChild<Text>();
            ot->SetFont(font_, SF(13));
            ot->SetPosition(S(8), S(7));
            ot->SetWidth(optW - S(16));
            ot->SetText(optKeys[i]);
            ot->SetColor(Color(1.0f, 0.92f, 0.80f, 1.0f));
            StyleCrispText(ot);
            banyaRiddleOptTxt_[i] = SharedPtr<Text>(ot);
        }

        BorderImage* rTrk = banyaRiddleBox_->CreateChild<BorderImage>();
        rTrk->SetPosition(S(14), S(156));
        rTrk->SetSize(rW - S(28), S(5));
        rTrk->SetColor(Color(1.0f, 1.0f, 1.0f, 0.16f));
        banyaRiddleTimerBar_ = rTrk->CreateChild<BorderImage>();
        banyaRiddleTimerBar_->SetSize(rW - S(28), S(5));
        banyaRiddleTimerBar_->SetColor(Color(1.0f, 0.72f, 0.32f, 1.0f));

        banyaRiddleFb_ = banyaRiddleBox_->CreateChild<Text>();
        banyaRiddleFb_->SetFont(font_, SF(12));
        banyaRiddleFb_->SetPosition(S(14), S(165));
        banyaRiddleFb_->SetWidth(rW - S(28));
        banyaRiddleFb_->SetColor(Color(0.85f, 0.95f, 0.78f, 1.0f));
        StyleCrispText(banyaRiddleFb_);

        // Строка реплик и 5 кнопок действий в нижней полосе
        banyaCaptionText_ = banyaSceneBox_->CreateChild<Text>();
        banyaCaptionText_->SetFont(font_, SF(16));
        banyaCaptionText_->SetTextAlignment(HA_CENTER);
        banyaCaptionText_->SetPosition(S(40), sh - S(104));
        banyaCaptionText_->SetWidth(sw - S(80));
        banyaCaptionText_->SetColor(Color(1.0f, 0.94f, 0.84f, 0.98f));
        StyleCrispText(banyaCaptionText_, true);

        const char* actLabels[5] = {
            "Пар",
            "Веник",
            "Вода",
            "Воздух",
            "Загадка"
        };
        int btnW = S(186), btnGap = S(10);
        int totalBtnsW = btnW * 5 + btnGap * 4;
        int btnStartX = (sw - totalBtnsW) / 2;
        int btnY = sh - S(74);
        for (int i = 0; i < 5; ++i) {
            BorderImage* b = banyaPanel_->CreateChild<BorderImage>();
            b->SetPosition(btnStartX + i * (btnW + btnGap), btnY);
            b->SetSize(btnW, S(40));
            b->SetColor(Color(0.20f, 0.11f, 0.05f, 0.86f));
            banyaActBtnBg_[i] = SharedPtr<BorderImage>(b);

            Text* bt = b->CreateChild<Text>();
            bt->SetFont(font_, SF(14));
            bt->SetText(actLabels[i]);
            bt->SetTextAlignment(HA_CENTER);
            bt->SetPosition(S(6), S(10));
            bt->SetWidth(btnW - S(12));
            bt->SetColor(Color(1.0f, 0.91f, 0.78f, 1.0f));
            StyleCrispText(bt);
        }

        Text* foot = banyaPanel_->CreateChild<Text>();
        foot->SetFont(font_, SF(12));
        foot->SetTextAlignment(HA_CENTER);
        foot->SetPosition(S(20), sh - S(26));
        foot->SetWidth(sw - S(40));
        foot->SetColor(Color(0.92f, 0.84f, 0.72f, 0.82f));
        foot->SetText("3 минуты · 3 загадки");
        StyleCrispText(foot);

        // Оверлей концовки (14 концовок)
        banyaEndBox_ = banyaPanel_->CreateChild<BorderImage>();
        int eW = S(580), eH = S(360);
        banyaEndBox_->SetPosition((sw - eW) / 2, (sh - eH) / 2);
        banyaEndBox_->SetSize(eW, eH);
        static_cast<BorderImage*>(banyaEndBox_.Get())->SetColor(Color(0.14f, 0.08f, 0.04f, 0.96f));
        banyaEndBox_->SetVisible(false);

        banyaEndTitle_ = banyaEndBox_->CreateChild<Text>();
        banyaEndTitle_->SetFont(font_, SF(28));
        banyaEndTitle_->SetTextAlignment(HA_CENTER);
        banyaEndTitle_->SetPosition(S(20), S(18));
        banyaEndTitle_->SetWidth(eW - S(40));
        banyaEndTitle_->SetColor(Color(1.0f, 0.85f, 0.55f, 1.0f));
        StyleCrispText(banyaEndTitle_, true);

        banyaEndText_ = banyaEndBox_->CreateChild<Text>();
        banyaEndText_->SetFont(font_, SF(15));
        banyaEndText_->SetPosition(S(24), S(66));
        banyaEndText_->SetWidth(eW - S(48));
        banyaEndText_->SetWordwrap(true);
        banyaEndText_->SetColor(Color(0.94f, 0.87f, 0.78f, 1.0f));
        StyleCrispText(banyaEndText_);

        banyaEndHint_ = banyaEndBox_->CreateChild<Text>();
        banyaEndHint_->SetFont(font_, SF(13));
        banyaEndHint_->SetPosition(S(24), S(148));
        banyaEndHint_->SetWidth(eW - S(48));
        banyaEndHint_->SetWordwrap(true);
        banyaEndHint_->SetColor(Color(0.86f, 0.78f, 0.66f, 0.92f));
        StyleCrispText(banyaEndHint_);

        banyaEndStats_ = banyaEndBox_->CreateChild<Text>();
        banyaEndStats_->SetFont(font_, SF(14));
        banyaEndStats_->SetTextAlignment(HA_CENTER);
        banyaEndStats_->SetPosition(S(20), S(208));
        banyaEndStats_->SetWidth(eW - S(40));
        banyaEndStats_->SetColor(Color(1.0f, 0.88f, 0.58f, 1.0f));
        StyleCrispText(banyaEndStats_);

        auto mkEndBtn = [&](int bx, const char* lbl, const Color& bgCol) -> SharedPtr<BorderImage> {
            BorderImage* bb = banyaEndBox_->CreateChild<BorderImage>();
            bb->SetPosition(bx, eH - S(58));
            bb->SetSize(S(168), S(40));
            bb->SetColor(bgCol);
            Text* tt = bb->CreateChild<Text>();
            tt->SetFont(font_, SF(14));
            tt->SetText(lbl);
            tt->SetTextAlignment(HA_CENTER);
            tt->SetPosition(S(6), S(10));
            tt->SetWidth(S(156));
            tt->SetColor(Color(1.0f, 0.94f, 0.84f, 1.0f));
            StyleCrispText(tt);
            return SharedPtr<BorderImage>(bb);
        };
        banyaEndBtnRestart_ = mkEndBtn(S(26),  "[ENTER] Ещё раз",  Color(0.36f, 0.21f, 0.10f, 0.98f));
        banyaEndBtnStats_   = mkEndBtn(S(206), "[6] Статистика",   Color(0.24f, 0.15f, 0.08f, 0.95f));
        banyaEndBtnBack_    = mkEndBtn(S(386), "[ESC] В Чикенган", Color(0.14f, 0.34f, 0.24f, 0.98f));

        // Двухколоночная панель статистики [6]
        banyaStatsBox_ = banyaPanel_->CreateChild<BorderImage>();
        int sW = S(640), sH = S(420);
        banyaStatsBox_->SetPosition((sw - sW) / 2, (sh - sH) / 2);
        banyaStatsBox_->SetSize(sW, sH);
        static_cast<BorderImage*>(banyaStatsBox_.Get())->SetColor(Color(0.14f, 0.08f, 0.04f, 0.96f));
        banyaStatsBox_->SetVisible(false);

        Text* stHead = banyaStatsBox_->CreateChild<Text>();
        stHead->SetFont(font_, SF(22));
        stHead->SetText("Статистика");
        stHead->SetPosition(S(22), S(16));
        stHead->SetColor(Color(1.0f, 0.86f, 0.56f, 1.0f));
        StyleCrispText(stHead, true);

        banyaStatsCloseBtn_ = banyaStatsBox_->CreateChild<BorderImage>();
        banyaStatsCloseBtn_->SetPosition(sW - S(128), S(14));
        banyaStatsCloseBtn_->SetSize(S(106), S(32));
        banyaStatsCloseBtn_->SetColor(Color(0.32f, 0.19f, 0.10f, 0.95f));
        Text* clTxt = banyaStatsCloseBtn_->CreateChild<Text>();
        clTxt->SetFont(font_, SF(13));
        clTxt->SetText("Закрыть");
        clTxt->SetTextAlignment(HA_CENTER);
        clTxt->SetPosition(S(4), S(7));
        clTxt->SetWidth(S(98));
        clTxt->SetColor(Color(1.0f, 0.92f, 0.80f, 1.0f));
        StyleCrispText(clTxt);

        banyaStatsRunText_ = banyaStatsBox_->CreateChild<Text>();
        banyaStatsRunText_->SetFont(font_, SF(13));
        banyaStatsRunText_->SetPosition(S(22), S(62));
        banyaStatsRunText_->SetWidth(sW / 2 - S(30));
        banyaStatsRunText_->SetColor(Color(0.95f, 0.89f, 0.80f, 1.0f));
        StyleCrispText(banyaStatsRunText_);

        banyaStatsAllText_ = banyaStatsBox_->CreateChild<Text>();
        banyaStatsAllText_->SetFont(font_, SF(13));
        banyaStatsAllText_->SetPosition(sW / 2 + S(12), S(62));
        banyaStatsAllText_->SetWidth(sW / 2 - S(30));
        banyaStatsAllText_->SetColor(Color(0.95f, 0.89f, 0.80f, 1.0f));
        StyleCrispText(banyaStatsAllText_);
    }

    void OpenBanyaSimulator(bool fromMenu) {
        banyaFromMenu_ = fromMenu;
        banyaOpen_ = true;
        banyaRewardApplied_ = false;
        banyaSim_.Seed((uint32_t)(timeAcc_ * 1000.0f) ^ (uint32_t)g_gameRng.Next() ^ 0xC0C4E7u);
        banyaSim_.Reset();
        banyaVenikAnim_ = 0.0f;
        banyaLadleAnim_ = 0.0f;
        banyaDoorTimer_ = 0.0f;
        for (unsigned i = 0; i < (unsigned)banya3DFxPool_.Size(); ++i) {
            banya3DFxPool_[i].active_ = false;
            if (banya3DFxPool_[i].node_) banya3DFxPool_[i].node_->SetEnabled(false);
        }

        CreateBanyaScene3D();
        if (!banyaPanel_) CreateBanyaPanel();
        if (banyaPanel_) banyaPanel_->SetVisible(true);
        if (mainMenuPanel_) mainMenuPanel_->SetVisible(false);
        SetGameHudVisible(false);

        SyncMouseLock();
        SyncActiveViewport();
        SetBanyaCaption("", 6.0f);
        SyncBanyaVisuals(0.0f);
    }

    void CloseBanyaSimulator() {
        banyaOpen_ = false;
        banyaSim_.SetPaused(false);
        if (banyaPanel_) banyaPanel_->SetVisible(false);
        if (banyaStatsBox_) banyaStatsBox_->SetVisible(false);

        if (banyaFromMenu_) {
            ShowMainMenu(true);
        } else {
            SetGameHudVisible(!photoMode_);
            SyncMouseLock();
            SyncActiveViewport();
            UpdateHealthDisplay();
            UpdateScoreDisplay();
            UpdateDashAndBuffHUD();
        }
    }

    void ApplyBanyaEndingRewards() {
        if (banyaRewardApplied_ || banyaSim_.phase != Banya::PHASE_OVER) return;
        banyaRewardApplied_ = true;

        int pts = banyaSim_.CurrentScore();
        int cr  = Banya::ComputeCreditsReward(pts, banyaSim_.ending);
        int tier = Banya::BuffTierForEnding(banyaSim_.ending);

        if (banyaFromMenu_) banyaBonusCredits_ += cr;
        else                credits_ += cr;

        player_.score_ += pts;
        if (player_.score_ > highScore_) highScore_ = player_.score_;

        if (tier > banyaBuffTier_) banyaBuffTier_ = tier;
        if (!banyaFromMenu_ && tier > 0) {
            float addHp  = (tier >= 2) ? 50.0f : 25.0f;
            float addArm = (tier >= 2) ? 50.0f : 25.0f;
            player_.maxHealth_ = Max(player_.maxHealth_, 100.0f + addHp + 25.0f * (float)perkHpLvl_);
            player_.health_    = Min(player_.maxHealth_, player_.health_ + 60.0f);
            player_.armor_     = Min(player_.maxArmor_,  player_.armor_ + addArm);
            if (tier >= 2) orbitalCharge_ = Min(100.0f, orbitalCharge_ + 35.0f);
        }

        if (banyaSim_.ending == Banya::END_WIN || banyaSim_.ending == Banya::END_STEWARD)
            UnlockAchievement(12, "С ЛЁГКИМ ПАРОМ! (ЗАЧЁТ В БАНЬКЕ)");
        if (banyaSim_.ending == Banya::END_STEWARD)
            UnlockAchievement(13, "СМОТРЯЩИЙ ЗА БАНЕЙ (КОВШ И 6+ ЗАГАДОК)");

        MarkSettingsDirty();
    }

    void RefreshBanyaStatsTexts() {
        if (!banyaStatsRunText_ || !banyaStatsAllText_) return;
        const auto& R = banyaSim_.run;
        const auto& L = banyaSim_.lifetime;
        int runTot = R.correct + R.wrong + R.missed;
        String runAcc = runTot > 0 ? (String((R.correct * 100) / runTot) + "%") : String("—");
        int allTot = L.correct + L.wrong;
        String allAcc = allTot > 0 ? (String((L.correct * 100) / allTot) + "%") : String("—");

        String sRun = "ЭТОТ ЗАХОД\n\n"
            "Время в бане:  " + FormatBanyaClock(Min(banyaSim_.elapsed, Banya::DURATION)) + " / 3:00\n"
            "Диапазон жара: " + String((int)lroundf(R.minTemp)) + "–" + String((int)lroundf(R.maxTemp)) + " °C\n"
            "В середине:    " + FormatBanyaClock(R.secComfort) + "\n"
            "Красная зона:  " + FormatBanyaClock(R.secHot) + "\n"
            "На холоде:     " + FormatBanyaClock(R.secCold) + "\n"
            "Поддач пару:   " + String(R.pours) + "\n"
            "Веником:       " + String(R.veniks) + "\n"
            "Окатился:      " + String(R.rinses) + "\n"
            "Проветрил:     " + String(R.vents) + "\n"
            "Загадок:       " + String(R.asked) + " (верно " + String(R.correct) + ")\n"
            "Точность:      " + runAcc + " (серия " + String(R.bestStreak) + ")\n"
            "Мин. воздух:   " + String((int)lroundf(R.minAir)) + "%\n"
            "Очков:         " + String(banyaSim_.CurrentScore());

        String sAll = "ЗА ВСЁ ВРЕМЯ\n\n"
            "Заходов:       " + String(L.runs) + "\n"
            "Побед:         " + String(L.wins) + "\n"
            "Лучший счёт:   " + String(L.bestScore) + "\n"
            "Верных загадок:" + String(L.correct) + "\n"
            "Промахов:      " + String(L.wrong) + "\n"
            "Точность:      " + allAcc + "\n"
            "Лучшая серия:  " + String(L.bestStreak) + "\n"
            "Всего в парной:" + FormatBanyaClock((float)L.totalSeconds) + "\n"
            "Рекорд загадок:" + String(L.bestRiddles) + "\n"
            "Открыто конц.: " + String(Banya::CountSeenEndings(L.seenEndingsMask)) + " из 14\n"
            "Бафф Арены:    " + String(banyaBuffTier_ >= 2 ? "Ковш Смотрящего" : (banyaBuffTier_ == 1 ? "Банный закал" : "нет"));

        banyaStatsRunText_->SetText(sRun);
        banyaStatsAllText_->SetText(sAll);
    }

    void ToggleBanyaStats() {
        if (!banyaStatsBox_) return;
        bool open = !banyaStatsBox_->IsVisible();
        banyaStatsBox_->SetVisible(open);
        banyaSim_.SetPaused(open);
        if (open) RefreshBanyaStatsTexts();
        PlayUISound();
    }

    void TriggerBanyaAction(int actIdx) {
        if (banyaSim_.paused) return;
        if (actIdx == 4) {
            if (banyaSim_.OpenRiddle(false)) {
                PlayUISound();
                SetBanyaCaption("", 3.4f);
            }
            return;
        }
        if (banyaSim_.phase != Banya::PHASE_PLAY) return;

        if (actIdx == 0) {
            if (banyaSim_.ActSteam()) {
                banyaLadleAnim_ = 1.2f;
                PlayBanyaSound(banyaSteamSound_ ? banyaSteamSound_ : barrelBoomSound_, 0.85f);
                for (int i = 0; i < 14; ++i)
                    SpawnBanya3DParticle(Vector3(-1.70f + ((RandMod(100)) - 50) * 0.005f, 1.38f, 0.65f + ((RandMod(100)) - 50) * 0.004f),
                                         Vector3(((RandMod(100)) - 50) * 0.008f, 0.85f + (RandMod(60)) * 0.01f, ((RandMod(100)) - 50) * 0.006f),
                                         1.9f, 0.34f, 0);
                if (banyaSim_.phase == Banya::PHASE_PLAY)
                    SetBanyaCaption("");
            }
        } else if (actIdx == 1) {
            if (banyaSim_.ActVenik()) {
                banyaVenikAnim_ = 1.6f;
                PlayBanyaSound(banyaVenikSound_ ? banyaVenikSound_ : wingSlapSound_, 0.88f);
                for (int i = 0; i < 10; ++i)
                    SpawnBanya3DParticle(Vector3(0.62f + ((RandMod(100)) - 50) * 0.006f, 1.85f, 1.18f + ((RandMod(100)) - 50) * 0.004f),
                                         Vector3(((RandMod(100)) - 50) * 0.012f, -0.45f - (RandMod(40)) * 0.01f, ((RandMod(100)) - 50) * 0.01f),
                                         1.5f, 0.11f, 3);
                if (banyaSim_.phase == Banya::PHASE_PLAY)
                    SetBanyaCaption("");
            }
        } else if (actIdx == 2) {
            bool wasCold = false;
            if (banyaSim_.ActWater(&wasCold)) {
                banyaLadleAnim_ = 1.2f;
                PlayBanyaSound(banyaSplashSound_ ? banyaSplashSound_ : armorPickupSound_, 0.85f);
                for (int i = 0; i < 14; ++i)
                    SpawnBanya3DParticle(Vector3(0.45f + ((RandMod(100)) - 50) * 0.005f, 1.75f, 1.10f),
                                         Vector3(((RandMod(100)) - 40) * 0.014f, 0.65f + (RandMod(60)) * 0.01f, ((RandMod(100)) - 50) * 0.01f),
                                         1.05f, 0.07f, 2);
                if (banyaSim_.phase == Banya::PHASE_PLAY)
                    SetBanyaCaption(wasCold ? "Слишком холодно" : "");
            }
        } else if (actIdx == 3) {
            bool wasCold = false;
            if (banyaSim_.ActVent(&wasCold)) {
                banyaDoorTimer_ = 2.6f;
                PlayBanyaSound(banyaDoorSound_ ? banyaDoorSound_ : dashSound_, 0.80f);
                for (int i = 0; i < 16; ++i)
                    SpawnBanya3DParticle(Vector3(2.45f, 1.2f + (RandMod(100)) * 0.01f, -1.65f + (RandMod(80)) * 0.01f),
                                         Vector3(-1.35f - (RandMod(50)) * 0.01f, -0.18f, 0.45f),
                                         1.8f, 0.06f, 4);
                if (banyaSim_.phase == Banya::PHASE_PLAY)
                    SetBanyaCaption(wasCold ? "Слишком холодно" : "");
            }
        }
    }

    void AnswerBanyaRiddleUI(int optIdx) {
        if (!banyaSim_.riddle.active || banyaSim_.riddle.settled) return;
        if (banyaSim_.AnswerRiddle(optIdx)) {
            bool ok = (optIdx == banyaSim_.riddle.correctIdx);
            PlayBanyaSound(ok ? comboSound_ : emptyClickSound_, 0.85f);
            for (int i = 0; i < 12; ++i)
                SpawnBanya3DParticle(Vector3(0.62f, 1.80f, 1.25f),
                                     Vector3(((RandMod(100)) - 50) * 0.018f, 0.7f + (RandMod(60)) * 0.01f, ((RandMod(100)) - 50) * 0.015f),
                                     1.15f, 0.08f, ok ? 6 : 1);
        }
    }

    void HandleBanyaKey(int key) {
        if (key == KEY_6) { ToggleBanyaStats(); return; }
        if (key == KEY_ESCAPE) {
            if (banyaStatsBox_ && banyaStatsBox_->IsVisible()) { ToggleBanyaStats(); return; }
            PlayUISound();
            CloseBanyaSimulator();
            return;
        }
        if (banyaSim_.paused) return;

        if (banyaSim_.phase == Banya::PHASE_OVER) {
            if (key == KEY_RETURN || key == KEY_SPACE || key == KEY_R) {
                PlayUISound();
                banyaRewardApplied_ = false;
                banyaSim_.Reset();
                if (banyaEndBox_) banyaEndBox_->SetVisible(false);
                SetBanyaCaption("", 5.0f);
                SyncBanyaVisuals(0.0f);
            }
            return;
        }

        if (key >= (int)KEY_1 && key <= (int)KEY_5) { TriggerBanyaAction(key - (int)KEY_1); return; }
        if (banyaSim_.riddle.active && !banyaSim_.riddle.settled) {
            if (key == KEY_Q) { AnswerBanyaRiddleUI(0); return; }
            if (key == KEY_W) { AnswerBanyaRiddleUI(1); return; }
            if (key == KEY_E) { AnswerBanyaRiddleUI(2); return; }
            if (key == KEY_R) { AnswerBanyaRiddleUI(3); return; }
        }
    }

    static bool HitUIElement(UIElement* el, const IntVector2& mp) {
        if (!el || !el->IsVisible()) return false;
        IntVector2 p = el->GetScreenPosition();
        IntVector2 s = el->GetSize();
        return mp.x_ >= p.x_ && mp.x_ <= p.x_ + s.x_ && mp.y_ >= p.y_ && mp.y_ <= p.y_ + s.y_;
    }

    void HandleBanyaClick() {
        auto* input = GetSubsystem<Input>();
        if (!input) return;
        IntVector2 mp = input->GetMousePosition();

        if (banyaStatsBox_ && banyaStatsBox_->IsVisible()) {
            if (HitUIElement(banyaStatsCloseBtn_.Get(), mp) || !HitUIElement(banyaStatsBox_.Get(), mp))
                ToggleBanyaStats();
            return;
        }
        if (HitUIElement(banyaStatsBtnBg_.Get(), mp)) { ToggleBanyaStats(); return; }

        if (banyaSim_.phase == Banya::PHASE_OVER && banyaEndBox_ && banyaEndBox_->IsVisible()) {
            if (HitUIElement(banyaEndBtnRestart_.Get(), mp)) {
                PlayUISound();
                banyaRewardApplied_ = false;
                banyaSim_.Reset();
                banyaEndBox_->SetVisible(false);
                SetBanyaCaption("", 5.0f);
                SyncBanyaVisuals(0.0f);
            } else if (HitUIElement(banyaEndBtnStats_.Get(), mp)) {
                ToggleBanyaStats();
            } else if (HitUIElement(banyaEndBtnBack_.Get(), mp)) {
                PlayUISound();
                CloseBanyaSimulator();
            }
            return;
        }

        if (banyaSim_.riddle.active && !banyaSim_.riddle.settled) {
            for (int i = 0; i < 4; ++i) {
                if (HitUIElement(banyaRiddleOptBg_[i].Get(), mp)) {
                    AnswerBanyaRiddleUI(i);
                    return;
                }
            }
        }
        for (int i = 0; i < 5; ++i) {
            if (HitUIElement(banyaActBtnBg_[i].Get(), mp)) {
                TriggerBanyaAction(i);
                return;
            }
        }
        if (banyaSim_.riddle.active) return;
        Node* hit = PickMiniObject(banyaScene_, banyaCamNode_, mp);
        for (Node* n = hit; n && n != banyaScene_; n = n->GetParent()) {
            String name = n->GetName();
            if (name.Contains("Stove") || name.Contains("Ladle")) { TriggerBanyaAction(0); return; }
            if (name.Contains("Venik")) { TriggerBanyaAction(1); return; }
            if (name.Contains("Tub")) { TriggerBanyaAction(2); return; }
            if (name.Contains("Door")) { TriggerBanyaAction(3); return; }
        }
    }

    void SyncBanyaVisuals(float dt) {
        if (!banyaPanel_ || !banyaSceneBox_) return;

        // 1. Кэшированное обновление HUD (без перерисовки шрифтовых глифов, пока значения не изменились!)
        int wallet = banyaFromMenu_ ? (100 + banyaBonusCredits_) : credits_;
        String badgeStr = String(wallet) + " ¤";
        if (banyaBadgeText_ && badgeStr != lastBanyaBadge_) {
            lastBanyaBadge_ = badgeStr;
            banyaBadgeText_->SetText(badgeStr);
        }

        String tempStr = String((int)lroundf(banyaSim_.temp)) + " °C";
        if (banyaTempText_ && tempStr != lastBanyaTemp_) {
            lastBanyaTemp_ = tempStr;
            banyaTempText_->SetText(tempStr);
            banyaTempText_->SetColor(banyaSim_.temp > 100.0f ? Color(1.0f, 0.52f, 0.36f, 1.0f) : Color(1.0f, 0.87f, 0.68f, 1.0f));
        }
        String moodStr = banyaSim_.CurrentMood();
        if (banyaMoodText_ && moodStr != lastBanyaMood_) {
            lastBanyaMood_ = moodStr;
            banyaMoodText_->SetText(moodStr);
        }
        String clockStr = FormatBanyaClock(banyaSim_.left) + "   |   ✓ " + String(banyaSim_.riddles) + "/3";
        if (banyaClockText_ && clockStr != lastBanyaClock_) {
            lastBanyaClock_ = clockStr;
            banyaClockText_->SetText(clockStr);
        }

        auto setBarCached = [&](BorderImage* b, int idx, float ratio, int fullW) {
            if (!b) return;
            int w = Clamp((int)(fullW * Clamp(ratio, 0.0f, 1.0f)), 0, fullW);
            if (idx >= 0 && idx < 5) {
                if (lastBanyaBarW_[idx] == w) return;
                lastBanyaBarW_[idx] = w;
            }
            b->SetSize(w, b->GetHeight());
        };
        setBarCached(banyaBarSteam_.Get(), 0, banyaSim_.steam, S(134));
        setBarCached(banyaBarFire_.Get(),  1, banyaSim_.fire / 100.0f, S(134));
        setBarCached(banyaBarAir_.Get(),   2, banyaSim_.air  / 100.0f, S(134));
        setBarCached(banyaBarLife_.Get(),  3, banyaSim_.life / 100.0f, S(134));
        setBarCached(banyaBarTime_.Get(),  4, banyaSim_.left / Banya::DURATION, S(174));

        // 2. Живая 3D-анимация парной, Кочета, каменки, ковша, веника и окна!
        float pbr = (gfxQualityIdx_ >= 2) ? 6.5f : 1.15f;
        if (banyaScene_) {
            // Туман-пар в 3D-сцене в зависимости от влажности steam и воздуха
            if (banyaZone_) {
                float steamDen = Clamp(banyaSim_.steam, 0.0f, 1.0f);
                float fogStart = 7.0f - steamDen * 5.2f;
                float fogEnd   = 18.0f - steamDen * 11.5f;
                banyaZone_->SetFogStart(fogStart);
                banyaZone_->SetFogEnd(Max(fogStart + 1.5f, fogEnd));
                banyaZone_->SetFogColor(Color(0.24f + 0.30f * steamDen, 0.18f + 0.30f * steamDen, 0.14f + 0.30f * steamDen));
            }
            // Живая камера (плавное дыхание + наезд при загадке Смотрящего)
            if (banyaCamNode_) {
                bool focusRooster = banyaSim_.riddle.active && banyaSim_.phase == Banya::PHASE_PLAY;
                Vector3 camPos = focusRooster
                    ? Vector3(0.32f + sinf(timeAcc_ * 0.7f) * 0.05f, 1.72f + sinf(timeAcc_ * 1.1f) * 0.02f, -2.65f)
                    : Vector3(0.08f + sinf(timeAcc_ * 0.45f) * 0.08f, 1.80f + sinf(timeAcc_ * 0.8f) * 0.025f, -3.45f);
                Vector3 lookAtPos = focusRooster ? Vector3(0.55f, 1.58f, 1.15f) : Vector3(0.05f, 1.38f, 1.05f);
                camPos = lookAtPos + Quaternion(0, miniOrbit_, 0) * (camPos - lookAtPos);
                banyaCamNode_->SetPosition(banyaCamNode_->GetPosition().Lerp(camPos, Clamp(dt * 4.5f, 0.05f, 1.0f)));
                banyaCamNode_->LookAt(lookAtPos);
            }
            // Стрелка настенного термометра (-115°..+115° по циферблату)
            if (banyaNeedle3D_) {
                float tNorm = Clamp((banyaSim_.temp - 40.0f) / 85.0f, 0.0f, 1.0f);
                float angle = 115.0f - tNorm * 230.0f;
                banyaNeedle3D_->SetRotation(Quaternion(0.0f, 0.0f, angle));
            }
            // Мерцающий огонь печи-каменки + свечение камней габбро-диабаза
            float fireNorm = Clamp(banyaSim_.fire / 100.0f, 0.05f, 1.0f);
            float flicker = 0.85f + 0.15f * sinf(timeAcc_ * 13.7f) + 0.08f * cosf(timeAcc_ * 23.1f);
            if (banyaFireLight_) {
                banyaFireLight_->SetBrightness((0.6f + 2.2f * fireNorm) * flicker * pbr);
            }
            if (banyaEmberBedMat_) {
                banyaEmberBedMat_->SetShaderParameter("MatDiffColor", Variant(Color(1.0f + 2.2f * fireNorm, 0.28f + 0.55f * fireNorm, 0.06f, 1.0f)));
            }
            if (banyaFlamesRoot3D_) {
                float fsc = Clamp(0.25f + fireNorm * 1.15f * flicker, 0.15f, 1.5f);
                banyaFlamesRoot3D_->SetScale(Vector3(0.85f + 0.25f * fireNorm, fsc, 0.85f + 0.25f * fireNorm));
            }
            float hot = Clamp((banyaSim_.temp - 80.0f) / 34.0f, 0.0f, 1.0f);
            for (unsigned st = 0; st < (unsigned)banyaStoneMats_.Size(); ++st) {
                if (banyaStoneMats_[st]) {
                    float stGlow = hot * (0.45f + 0.55f * ((st % 3) * 0.35f + 0.2f));
                    banyaStoneMats_[st]->SetShaderParameter("MatEmissiveColor", Variant(Color(stGlow * 1.15f, stGlow * 0.24f, 0.02f)));
                }
            }
            // Медный ковш: взлетает при поддаче / окачивании
            if (banyaLadle3D_) {
                if (banyaLadleAnim_ > 0.0f) {
                    float u = 1.0f - banyaLadleAnim_ / 1.2f;
                    float arc = sinf(u * 3.14159f);
                    banyaLadle3D_->SetPosition(Vector3(-0.35f - arc * 1.05f, 0.95f + arc * 0.62f, 0.20f + arc * 0.42f));
                    banyaLadle3D_->SetRotation(Quaternion(0.0f, 0.0f, arc * 58.0f));
                } else {
                    banyaLadle3D_->SetPosition(Vector3(-0.35f, 0.95f, 0.20f));
                    banyaLadle3D_->SetRotation(Quaternion::IDENTITY);
                }
            }
            // Берёзовый веник: подлетает и парит Кочета при [2]
            if (banyaVenik3D_) {
                if (banyaVenikAnim_ > 0.0f) {
                    float u = 1.0f - banyaVenikAnim_ / 1.6f;
                    float arch = sinf(u * 3.14159f);
                    float slap = sinf(u * 18.85f);
                    banyaVenik3D_->SetPosition(Vector3(-0.38f + arch * 0.95f, 1.88f - arch * 0.28f + slap * 0.14f, 1.88f - arch * 0.72f));
                    banyaVenik3D_->SetRotation(Quaternion(slap * 35.0f, arch * 25.0f, -slap * 22.0f));
                } else {
                    banyaVenik3D_->SetPosition(Vector3(-0.38f, 1.88f, 1.88f));
                    banyaVenik3D_->SetRotation(Quaternion(0.0f, 0.0f, 18.0f));
                }
            }
            // Дверь приоткрывается при проветривании [4]
            if (banyaDoor3D_) {
                float openAng = (banyaDoorTimer_ > 0.0f) ? Min(34.0f, banyaDoorTimer_ * 22.0f) : 0.0f;
                banyaDoor3D_->SetRotation(Quaternion(0.0f, -openAng, 0.0f));
                if (banyaWindowLight_) {
                    banyaWindowLight_->SetBrightness((banyaDoorTimer_ > 0.0f ? 2.4f : 1.35f) * pbr);
                }
            }
            // Снежинки за зимним окном
            for (unsigned sf = 0; sf < (unsigned)banyaWindowSnow3D_.Size(); ++sf) {
                Node* sn = banyaWindowSnow3D_[sf].Get();
                if (!sn) continue;
                float y = 2.48f - fmodf(timeAcc_ * (0.32f + (float)(sf % 3) * 0.14f) + (float)sf * 0.37f, 1.28f);
                float z = -0.25f + fmodf((float)sf * 0.11f + sinf(timeAcc_ * 1.2f + (float)sf) * 0.06f + 2.0f, 1.45f);
                sn->SetPosition(Vector3(2.96f + (float)(sf % 3) * 0.10f, y, z));
            }
            // 3D Кочет Смотрящего: дыхание, покачивание, цвет от температуры, веки и Корона Смотрящего
            if (banyaRooster3D_) {
                float breath = 1.0f + 0.025f * sinf(timeAcc_ * 2.4f);
                float sway = (banyaSim_.blissRemaining > 0.0f) ? (sinf(timeAcc_ * 3.0f) * 6.0f)
                           : (banyaSim_.ventRemaining  > 0.0f) ? (sinf(timeAcc_ * 24.0f) * 3.0f) : 0.0f;
                banyaRooster3D_->SetScale(Vector3(breath, 1.0f, breath));
                banyaRooster3D_->SetRotation(Quaternion(0.0f, 165.0f + sway, 0.0f));

                if (banyaRoosterWingL3D_ && banyaRoosterWingR3D_) {
                    float flap = (banyaVenikAnim_ > 0.0f) ? (sinf(timeAcc_ * 16.0f) * 18.0f)
                               : (banyaSim_.blissRemaining > 0.0f ? -8.0f : 0.0f);
                    banyaRoosterWingL3D_->SetRotation(Quaternion(0.0f, 0.0f,  flap));
                    banyaRoosterWingR3D_->SetRotation(Quaternion(0.0f, 0.0f, -flap));
                }
                if (banyaRoosterHead3D_) {
                    float lookYaw = banyaSim_.riddle.active ? -18.0f : sinf(timeAcc_ * 0.9f) * 8.0f;
                    float tiltX = (banyaSim_.blissRemaining > 0.0f) ? -12.0f : 0.0f;
                    banyaRoosterHead3D_->SetRotation(Quaternion(tiltX, lookYaw, 0.0f));
                }
                bool closeEyes = (banyaSim_.blissRemaining > 0.0f) || (banyaSim_.phase == Banya::PHASE_OVER &&
                                  banyaSim_.ending != Banya::END_WIN && banyaSim_.ending != Banya::END_STEWARD);
                float lidY = closeEyes ? 0.088f : 0.01f;
                if (banyaRoosterEyeL3D_) banyaRoosterEyeL3D_->SetScale(Vector3(0.088f, lidY, 0.07f));
                if (banyaRoosterEyeR3D_) banyaRoosterEyeR3D_->SetScale(Vector3(0.088f, lidY, 0.07f));

                bool hasCrown = (banyaSim_.phase == Banya::PHASE_OVER && banyaSim_.ending == Banya::END_STEWARD) || (banyaBuffTier_ >= 2);
                if (banyaRoosterCrown3D_) banyaRoosterCrown3D_->SetEnabled(hasCrown);
                if (banyaRoosterCap3D_)   banyaRoosterCap3D_->SetEnabled(!hasCrown);

                if (banyaRoosterBodyMat_) {
                    Color tint(1.0f, 1.0f, 1.0f, 1.0f);
                    if (banyaSim_.phase == Banya::PHASE_OVER) {
                        if (banyaSim_.ending == Banya::END_FROZEN) tint = Color(0.55f, 0.85f, 1.0f, 1.0f);
                        else if (banyaSim_.ending == Banya::END_BURNED || banyaSim_.ending == Banya::END_FIRE || banyaSim_.ending == Banya::END_BLAST)
                            tint = Color(0.32f, 0.18f, 0.12f, 1.0f);
                        else if (banyaSim_.ending == Banya::END_VAPOR || banyaSim_.ending == Banya::END_ESCAPE)
                            tint = Color(0.95f, 0.95f, 0.95f, 0.25f);
                    } else if (banyaSim_.temp > 100.0f) {
                        tint = Color(1.0f, 0.65f, 0.56f, 1.0f);
                    } else if (banyaSim_.temp < 60.0f) {
                        tint = Color(0.76f, 0.88f, 1.0f, 1.0f);
                    }
                    banyaRoosterBodyMat_->SetShaderParameter("MatDiffColor", Variant(tint));
                }
            }
        }

        // 3. Лёгкие экранные индикаторы жара / духоты / холода
        if (banyaHeatWash_) {
            float ha = banyaSim_.temp > 100.0f ? Clamp((banyaSim_.temp - 100.0f) / 18.0f, 0.0f, 0.36f) : 0.0f;
            banyaHeatWash_->SetColor(Color(1.0f, 0.24f, 0.05f, ha));
        }
        if (banyaAirWash_) {
            float aa = banyaSim_.air < 30.0f ? Clamp((30.0f - banyaSim_.air) / 30.0f, 0.0f, 0.48f) : 0.0f;
            banyaAirWash_->SetColor(Color(0.03f, 0.06f, 0.03f, aa));
        }
        if (banyaColdWash_) {
            float ca = banyaSim_.ventRemaining > 0.0f ? 0.14f : 0.0f;
            banyaColdWash_->SetColor(Color(0.62f, 0.84f, 0.96f, ca));
        }

        // 4. Карточка загадки (только при смене состояния/текста)
        if (banyaRiddleBox_) {
            bool showR = banyaSim_.riddle.active && banyaSim_.phase == Banya::PHASE_PLAY;
            banyaRiddleBox_->SetVisible(showR);
            if (showR) {
                const auto& rd = banyaSim_.riddle;
                if (lastBanyaRiddleQ_ != rd.q) {
                    lastBanyaRiddleQ_ = rd.q;
                    banyaRiddleQ_->SetText(rd.q);
                }
                String rtStr = String(rd.timeLeft, 1) + "с";
                if (rtStr != lastBanyaRiddleTime_) {
                    lastBanyaRiddleTime_ = rtStr;
                    banyaRiddleTime_->SetText(rtStr);
                }
                int rBarFull = banyaRiddleBox_->GetWidth() - S(28);
                setBarCached(banyaRiddleTimerBar_.Get(), -1, rd.timeLeft / 15.0f, rBarFull);
                static const char* kPref[4] = { "[Q] ", "[W] ", "[E] ", "[R] " };
                for (int i = 0; i < 4; ++i) {
                    banyaRiddleOptTxt_[i]->SetText(String(kPref[i]) + rd.opts[i]);
                    if (!rd.settled) {
                        banyaRiddleOptBg_[i]->SetColor(Color(0.28f, 0.17f, 0.09f, 0.92f));
                    } else if (i == rd.correctIdx) {
                        banyaRiddleOptBg_[i]->SetColor(Color(0.20f, 0.52f, 0.22f, 0.95f));
                    } else if (i == rd.chosenIdx) {
                        banyaRiddleOptBg_[i]->SetColor(Color(0.58f, 0.18f, 0.14f, 0.95f));
                    } else {
                        banyaRiddleOptBg_[i]->SetColor(Color(0.22f, 0.14f, 0.08f, 0.70f));
                    }
                }
                String fb;
                if (rd.settled) {
                    bool ok = (rd.chosenIdx == rd.correctIdx);
                    fb = ok ? (String("Верно! ") + rd.explanation)
                            : (String(rd.chosenIdx < 0 ? "Молчание! " : "Мимо! ") + "Правильно: «" + rd.opts[rd.correctIdx] + "». " + rd.explanation);
                    if (fb != lastBanyaRiddleFb_) {
                        lastBanyaRiddleFb_ = fb;
                        banyaRiddleFb_->SetText(fb);
                        banyaRiddleFb_->SetColor(ok ? Color(0.75f, 0.95f, 0.68f, 1.0f) : Color(1.0f, 0.74f, 0.66f, 1.0f));
                    }
                } else if (!lastBanyaRiddleFb_.Empty()) {
                    lastBanyaRiddleFb_.Clear();
                    banyaRiddleFb_->SetText("");
                }
            }
        }

        // 5. Карточка концовки
        if (banyaEndBox_) {
            bool over = (banyaSim_.phase == Banya::PHASE_OVER);
            bool wasVisible = banyaEndBox_->IsVisible();
            banyaEndBox_->SetVisible(over);
            if (over && !wasVisible) {
                ApplyBanyaEndingRewards();
                const auto& ei = Banya::GetEndingInfo(banyaSim_.ending);
                int pts = banyaSim_.CurrentScore();
                int cr  = Banya::ComputeCreditsReward(pts, banyaSim_.ending);
                int tier = Banya::BuffTierForEnding(banyaSim_.ending);
                banyaEndTint_->SetColor(Color(ei.tintR, ei.tintG, ei.tintB, ei.tintA));
                banyaEndTitle_->SetText(ei.title);
                banyaEndText_->SetText(ei.text);
                banyaEndHint_->SetText(String("Совет: ") + ei.hint);
                String rewardLine = "Награда Чикенган: +" + String(cr) + "¤";
                if (tier >= 2)      rewardLine += "  •  ◆ БАФФ «КОВШ СМОТРЯЩЕГО» (+50 HP/Брони, +15% Урона, +35% Орбиты)!";
                else if (tier == 1) rewardLine += "  •  • БАФФ «БАННЫЙ ЗАКАЛ» (+25 HP/Брони)!";
                banyaEndStats_->SetText(
                    "Продержался " + FormatBanyaClock(Min(banyaSim_.elapsed, Banya::DURATION)) + " из 3:00  •  загадок " +
                    String(banyaSim_.riddles) + "  •  очков " + String(pts) + "\n" +
                    "Открыто концовок: " + String(Banya::CountSeenEndings(banyaSim_.lifetime.seenEndingsMask)) + " из 14\n" +
                    rewardLine);
            } else if (!over && wasVisible) {
                banyaEndTint_->SetColor(Color(0.0f, 0.0f, 0.0f, 0.0f));
            }
        }

        // 6. Кольцевой пул 3D-частиц пара/воды/листьев/искр (без аллокаций!)
        if (dt > 0.0f) {
            if (banyaSim_.phase == Banya::PHASE_PLAY && !banyaSim_.paused) {
                banyaSteamAcc_ += dt * (2.2f + banyaSim_.steam * 8.0f);
                while (banyaSteamAcc_ >= 1.0f) {
                    banyaSteamAcc_ -= 1.0f;
                    SpawnBanya3DParticle(
                        Vector3(-1.72f + ((RandMod(100)) - 50) * 0.005f, 1.38f, 0.68f + ((RandMod(100)) - 50) * 0.004f),
                        Vector3(((RandMod(100)) - 50) * 0.004f, 0.55f + (RandMod(50)) * 0.008f, ((RandMod(100)) - 50) * 0.003f),
                        2.1f, 0.24f + banyaSim_.steam * 0.22f, 0);
                }
            }
            for (unsigned i = 0; i < (unsigned)banya3DFxPool_.Size(); ++i) {
                Banya3DFxMote& m = banya3DFxPool_[i];
                if (!m.active_) continue;
                m.life_ += dt;
                if (m.life_ >= m.ttl_) {
                    m.active_ = false;
                    if (m.node_) m.node_->SetEnabled(false);
                    continue;
                }
                if (m.kind_ == 2) m.vel_.y_ -= 2.4f * dt; // капли воды падают
                if (m.kind_ == 0) m.vel_.x_ += sinf(timeAcc_ * 1.5f + (float)i) * 0.15f * dt;
                m.pos_ += m.vel_ * dt;
                float u = m.life_ / m.ttl_;
                float alpha = Clamp((1.0f - u) * (m.kind_ == 0 ? 0.34f : 0.88f), 0.0f, 1.0f);
                float sc = m.baseScale_ * (m.kind_ == 0 ? (0.8f + u * 1.6f) : (1.0f - u * 0.3f));

                Color col(1.0f, 1.0f, 1.0f, alpha);
                if (m.kind_ == 1)      col = Color(0.24f, 0.18f, 0.14f, alpha); // smoke
                else if (m.kind_ == 2) col = Color(0.55f, 0.88f, 1.00f, alpha); // water drop
                else if (m.kind_ == 3) col = Color(0.42f, 0.65f, 0.24f, alpha); // birch leaf
                else if (m.kind_ == 4) col = Color(0.92f, 0.97f, 1.00f, alpha); // snow
                else if (m.kind_ == 5) col = Color(1.00f, 0.56f, 0.14f, alpha); // ember
                else if (m.kind_ == 6) col = Color(1.00f, 0.88f, 0.42f, alpha); // spark

                if (m.mat_) m.mat_->SetShaderParameter("MatDiffColor", Variant(col));
                if (m.node_) {
                    m.node_->SetPosition(m.pos_);
                    m.node_->SetScale(Vector3::ONE * sc);
                    if (m.kind_ == 3) m.node_->SetScale(Vector3(sc * 1.4f, sc * 0.4f, sc));
                    m.node_->Rotate(Quaternion(m.spin_ * dt, m.spin_ * 0.6f * dt, 0.0f));
                }
            }
        }
    }

    void UpdateBanyaSimulator(float dt) {
        if (banyaVenikAnim_ > 0.0f) banyaVenikAnim_ = Max(0.0f, banyaVenikAnim_ - dt);
        if (banyaLadleAnim_ > 0.0f) banyaLadleAnim_ = Max(0.0f, banyaLadleAnim_ - dt);
        if (banyaDoorTimer_ > 0.0f) banyaDoorTimer_ = Max(0.0f, banyaDoorTimer_ - dt);
        if (banyaCaptionTimer_ > 0.0f) {
            banyaCaptionTimer_ -= dt;
            if (banyaCaptionTimer_ <= 0.0f && banyaCaptionText_)
                banyaCaptionText_->SetOpacity(0.0f);
        }

        bool wasRiddle = banyaSim_.riddle.active;
        banyaSim_.Step(dt);
        if (!wasRiddle && banyaSim_.riddle.active) {
            PlayUISound();
            SetBanyaCaption("", 3.5f);
        }

        // Предупреждения состояния парной
        if (banyaSim_.phase == Banya::PHASE_PLAY && !banyaSim_.paused && (timeAcc_ - banyaLastWarnTime_) > 7.0f) {
            if (banyaSim_.fire > 82.0f)       SetBanyaCaption("Перегрев печи");
            else if (banyaSim_.air < 26.0f)   SetBanyaCaption("Нужен воздух");
            else if (banyaSim_.temp > 103.0f) SetBanyaCaption("Нужно охладиться");
            else if (banyaSim_.temp < 60.0f)  SetBanyaCaption("Нужно согреться");
            else if (banyaSim_.steamMax > 10.0f) SetBanyaCaption("Слишком много пара");
            else if (banyaSim_.life < 32.0f)  SetBanyaCaption("Мало сил");
        }

        SyncBanyaVisuals(dt);
    }

    // =========================================================================
    // PIXEL ARCADE [K] — 4 ЛОКАЛЬНЫЕ АРКАДНЫЕ ИГРЫ В НАТИВНОМ C++ КЛИЕНТЕ
    // =========================================================================

    void ResetMiniAppUIPointers() {
        arcadePanel_ = nullptr; arcadeCanvas_ = nullptr;
        arcadeTitleText_ = nullptr; arcadeScoreText_ = nullptr; arcadeHintText_ = nullptr; arcadeOverlayText_ = nullptr;
        arcadeRectPool_.Clear();
        arcadeGameTabs_.Clear();
    }

    int GetMiniAppWallet(bool fromMenu) const {
        return fromMenu ? (100 + banyaBonusCredits_) : credits_;
    }

    void SetMiniAppWallet(bool fromMenu, int newVal) {
        newVal = Max(0, newVal);
        if (fromMenu) banyaBonusCredits_ = Max(-100, newVal - 100);
        else credits_ = newVal;
    }

    void CreateArcadePanel() {
        if (arcadePanel_) return;
        RefreshUIScale();
        auto* ui = GetSubsystem<UI>();
        auto* gfx = GetSubsystem<Graphics>();
        if (!ui || !gfx) return;
        UIElement* root = ui->GetRoot();
        int sw = gfx->GetWidth(), sh = gfx->GetHeight();

        arcadePanel_ = root->CreateChild<UIElement>("ArcadePanel");
        arcadePanel_->SetSize(sw, sh);
        arcadePanel_->SetPriority(710);

        BorderImage* bg = arcadePanel_->CreateChild<BorderImage>();
        bg->SetSize(sw, sh);
        bg->SetColor(Color(0.03f, 0.02f, 0.08f, 0.96f));

        int pw = Min(sw - S(40), S(860)), ph = Min(sh - S(40), S(620));
        int px = (sw - pw) / 2, py = (sh - ph) / 2;

        BorderImage* frame = arcadePanel_->CreateChild<BorderImage>();
        frame->SetPosition(px, py);
        frame->SetSize(pw, ph);
        frame->SetColor(Color(0.06f, 0.05f, 0.16f, 0.98f));

        arcadeTitleText_ = arcadePanel_->CreateChild<Text>();
        arcadeTitleText_->SetFont(font_, SF(22));
        arcadeTitleText_->SetPosition(px + S(20), py + S(14));
        arcadeTitleText_->SetColor(Color(1.0f, 0.34f, 0.72f, 1.0f));
        StyleCrispText(arcadeTitleText_, true);

        arcadeScoreText_ = arcadePanel_->CreateChild<Text>();
        arcadeScoreText_->SetFont(font_, SF(18));
        arcadeScoreText_->SetPosition(px + pw - S(340), py + S(16));
        arcadeScoreText_->SetColor(Color(0.32f, 0.96f, 0.92f, 1.0f));
        StyleCrispText(arcadeScoreText_);

        // 6 вкладок выбора игры ([1..6]) + кнопки Рестарт [R] и Назад [ESC]
        static const char* kTabs[8] = {
            "Змейка", "Арканоид", "Куро-ран", "Pong",
            "Flappy", "Тетрис", "Заново", "Назад"
        };
        int tabW = (pw - S(40) - S(35)) / 8;
        for (int i = 0; i < 8; ++i) {
            BorderImage* tb = arcadePanel_->CreateChild<BorderImage>();
            tb->SetPosition(px + S(20) + i * (tabW + S(5)), py + S(52));
            tb->SetSize(tabW, S(34));
            tb->SetColor(Color(0.14f, 0.12f, 0.32f, 0.95f));
            Text* tt = tb->CreateChild<Text>();
            tt->SetFont(font_, SF(12));
            tt->SetText(kTabs[i]);
            tt->SetAlignment(HA_CENTER, VA_CENTER);
            tt->SetColor(Color(0.95f, 0.95f, 1.0f, 1.0f));
            StyleCrispText(tt);
            arcadeGameTabs_.Push(SharedPtr<BorderImage>(tb));
        }

        // Игровое поле 480x320 масштабируем под окно
        int cw = pw - S(40), ch = ph - S(165);
        BorderImage* canvasBg = arcadePanel_->CreateChild<BorderImage>();
        canvasBg->SetPosition(px + S(20), py + S(98));
        canvasBg->SetSize(cw, ch);
        canvasBg->SetColor(Color(0.02f, 0.02f, 0.06f, 1.0f));

        arcadeCanvas_ = arcadePanel_->CreateChild<UIElement>("ArcadeCanvas");
        arcadeCanvas_->SetPosition(px + S(20), py + S(98));
        arcadeCanvas_->SetSize(cw, ch);
        arcadeCanvas_->SetClipChildren(true);

        arcadeOverlayText_ = arcadePanel_->CreateChild<Text>();
        arcadeOverlayText_->SetFont(font_, SF(26));
        arcadeOverlayText_->SetTextAlignment(HA_CENTER);
        arcadeOverlayText_->SetPosition(px + S(40), py + S(240));
        arcadeOverlayText_->SetWidth(pw - S(80));
        arcadeOverlayText_->SetColor(Color(1.0f, 0.86f, 0.25f, 1.0f));
        StyleCrispText(arcadeOverlayText_, true);

        arcadeHintText_ = arcadePanel_->CreateChild<Text>();
        arcadeHintText_->SetFont(font_, SF(14));
        arcadeHintText_->SetPosition(px + S(20), py + ph - S(44));
        arcadeHintText_->SetColor(Color(0.75f, 0.85f, 0.98f, 1.0f));
        StyleCrispText(arcadeHintText_);
    }

    void SyncArcadeUI() {
        if (!arcadePanel_ || !arcadeCanvas_) return;
        for (unsigned i = 0; i < 6u && i < (unsigned)arcadeGameTabs_.Size(); ++i) {
            bool act = ((int)i == (int)arcadeSim_.kind);
            arcadeGameTabs_[i]->SetColor(act ? Color(0.86f, 0.22f, 0.58f, 0.98f) : Color(0.14f, 0.12f, 0.32f, 0.95f));
        }
        if (arcadeTitleText_)
            arcadeTitleText_->SetText(String() + Arcade::PixelArcadeSim::GameTitle(arcadeSim_.kind));
        if (arcadeScoreText_) {
            int hi = arcadeSim_.highScores[(size_t)arcadeSim_.kind];
            arcadeScoreText_->SetText("СЧЕТ: " + String(arcadeSim_.score) + "  |  РЕК: " + String(hi) +
                                      "  |  " + String(GetMiniAppWallet(arcadeFromMenu_)) + " ¤");
        }
        if (arcadeHintText_)
            arcadeHintText_->SetText(String(Arcade::PixelArcadeSim::GameControls(arcadeSim_.kind)));

        if (arcadeOverlayText_) {
            if (arcadeSim_.over) {
                int bonus = Arcade::PixelArcadeSim::ComputeCreditsReward(arcadeSim_.score, arcadeSim_.won);
                arcadeOverlayText_->SetText((arcadeSim_.won ? "ПОБЕДА! " : "ИГРА ОКОНЧЕНА! ") +
                                            String("СЧЕТ: ") + String(arcadeSim_.score) +
                                            (bonus > 0 ? (" (+" + String(bonus) + " ¤)") : String()) +
                                            "");
                arcadeOverlayText_->SetVisible(true);
            } else if (arcadeSim_.paused) {
                arcadeOverlayText_->SetText("Пауза");
                arcadeOverlayText_->SetVisible(true);
            } else {
                arcadeOverlayText_->SetVisible(false);
            }
        }

        // Отрисовка виртуального кадра через пул BorderImage
        auto rects = arcadeSim_.BuildDrawRects();
        float sx = (float)arcadeCanvas_->GetWidth() / Arcade::PixelArcadeSim::VIEW_W;
        float sy = (float)arcadeCanvas_->GetHeight() / Arcade::PixelArcadeSim::VIEW_H;
        while ((unsigned)arcadeRectPool_.Size() < (unsigned)rects.size()) {
            BorderImage* ri = arcadeCanvas_->CreateChild<BorderImage>();
            arcadeRectPool_.Push(SharedPtr<BorderImage>(ri));
        }
        static const Color kPal[6] = {
            Color(0.24f, 0.96f, 0.92f, 1.0f), // cyan
            Color(1.00f, 0.25f, 0.65f, 1.0f), // pink
            Color(1.00f, 0.88f, 0.22f, 1.0f), // gold
            Color(0.24f, 0.96f, 0.48f, 1.0f), // green
            Color(1.00f, 0.24f, 0.26f, 1.0f), // red
            Color(0.98f, 0.98f, 1.00f, 1.0f)  // white
        };
        for (unsigned i = 0; i < (unsigned)arcadeRectPool_.Size(); ++i) {
            BorderImage* ri = arcadeRectPool_[i].Get();
            if (!ri) continue;
            if (i < (unsigned)rects.size()) {
                const auto& r = rects[i];
                ri->SetVisible(true);
                ri->SetPosition((int)(r.x * sx), (int)(r.y * sy));
                ri->SetSize(Max(2, (int)(r.w * sx)), Max(2, (int)(r.h * sy)));
                ri->SetColor(kPal[r.colorTag % 6u]);
            } else {
                ri->SetVisible(false);
            }
        }
    }

    void OpenArcade(bool fromMenu) {
        arcadeFromMenu_ = fromMenu;
        arcadeOpen_ = true;
        arcadeSim_.rng ^= (uint32_t)(timeAcc_ * 1000.0f) ^ 0xA2Cu;
        arcadeSim_.Reset(arcadeSim_.kind);
        if (!arcadePanel_) CreateArcadePanel();
        if (arcadePanel_) arcadePanel_->SetVisible(true);
        if (mainMenuPanel_) mainMenuPanel_->SetVisible(false);
        SetGameHudVisible(false);
        SyncMouseLock();
        SyncActiveViewport();
        SyncArcadeUI();
        PlayUISound();
    }

    void CloseArcade() {
        arcadeOpen_ = false;
        if (arcadePanel_) arcadePanel_->SetVisible(false);
        MarkSettingsDirty();
        if (arcadeFromMenu_) {
            ShowMainMenu(true);
        } else {
            SetGameHudVisible(!photoMode_);
            SyncMouseLock();
            SyncActiveViewport();
            UpdateScoreDisplay();
        }
    }

    void HandleArcadeKey(int key) {
        if (key == KEY_ESCAPE || key == KEY_K) { CloseArcade(); return; }
        if (key >= (int)KEY_1 && key <= (int)KEY_6) {
            arcadeSim_.Reset((Arcade::ArcadeGameKind)(key - (int)KEY_1));
            PlayUISound();
            SyncArcadeUI();
            return;
        }
        if (key == KEY_R) { arcadeSim_.Reset(arcadeSim_.kind); PlayUISound(); SyncArcadeUI(); return; }
        if (key == KEY_SPACE) {
            if (arcadeSim_.kind == Arcade::GAME_DINO && !arcadeSim_.over) {
                // В Куро-Ране SPACE — прыжок!
            } else if (arcadeSim_.kind == Arcade::GAME_FLAPPY && !arcadeSim_.over) {
                arcadeSim_.FlappyFlap();
                return;
            } else if (arcadeSim_.kind == Arcade::GAME_TETRIS && !arcadeSim_.over && !arcadeSim_.paused) {
                arcadeSim_.TetrisHardDrop();
                PlayUISound();
                SyncArcadeUI();
                return;
            } else {
                arcadeSim_.paused = !arcadeSim_.paused;
                PlayUISound();
                SyncArcadeUI();
                return;
            }
        }
        if (arcadeSim_.kind == Arcade::GAME_FLAPPY && !arcadeSim_.over) {
            if (key == KEY_W || key == KEY_UP) {
                arcadeSim_.FlappyFlap();
                return;
            }
        }
        // Дискретные ходы в Кибер-Тетрисе
        if (arcadeSim_.kind == Arcade::GAME_TETRIS) {
            if (key == KEY_LEFT || key == KEY_A) { arcadeSim_.TetrisMove(-1); SyncArcadeUI(); return; }
            if (key == KEY_RIGHT || key == KEY_D) { arcadeSim_.TetrisMove(1); SyncArcadeUI(); return; }
            if (key == KEY_UP || key == KEY_W) { arcadeSim_.TetrisRotate(); PlayUISound(); SyncArcadeUI(); return; }
        }
        // Повороты змейки фиксируем мгновенно по нажатию клавиши
        if (arcadeSim_.kind == Arcade::GAME_SNAKE) {
            if (key == KEY_LEFT || key == KEY_A) arcadeSim_.SetSnakeDir(-1, 0);
            else if (key == KEY_RIGHT || key == KEY_D) arcadeSim_.SetSnakeDir(1, 0);
            else if (key == KEY_UP || key == KEY_W) arcadeSim_.SetSnakeDir(0, -1);
            else if (key == KEY_DOWN || key == KEY_S) arcadeSim_.SetSnakeDir(0, 1);
        }
    }

    void HandleArcadeClick() {
        auto* input = GetSubsystem<Input>();
        if (!input) return;
        IntVector2 mp = input->GetMousePosition();
        for (unsigned i = 0; i < (unsigned)arcadeGameTabs_.Size(); ++i) {
            if (HitUIElement(arcadeGameTabs_[i].Get(), mp)) {
                if (i < 6u) { arcadeSim_.Reset((Arcade::ArcadeGameKind)i); PlayUISound(); SyncArcadeUI(); }
                else if (i == 6u) { arcadeSim_.Reset(arcadeSim_.kind); PlayUISound(); SyncArcadeUI(); }
                else if (i == 7u) { CloseArcade(); }
                return;
            }
        }
        if (arcadeSim_.kind == Arcade::GAME_FLAPPY && HitUIElement(arcadeCanvas_.Get(), mp)) {
            arcadeSim_.FlappyFlap();
        }
    }

    void UpdateArcadeOverlay(float dt) {
        auto* input = GetSubsystem<Input>();
        int mx = 0, my = 0;
        bool jump = false;
        if (input) {
            if (input->GetKeyDown(KEY_LEFT) || KeyHeld(input, 'a')) mx -= 1;
            if (input->GetKeyDown(KEY_RIGHT) || KeyHeld(input, 'd')) mx += 1;
            if (input->GetKeyDown(KEY_UP) || KeyHeld(input, 'w')) my -= 1;
            if (input->GetKeyDown(KEY_DOWN) || KeyHeld(input, 's')) my += 1;
            jump = KeyHeld(input, ' ') || KeyHeld(input, 'w') || input->GetKeyDown(KEY_UP);
        }
        bool wasOver = arcadeSim_.over;
        arcadeSim_.Step(dt, mx, my, jump);
        if (!wasOver && arcadeSim_.over) {
            int bonus = Arcade::PixelArcadeSim::ComputeCreditsReward(arcadeSim_.score, arcadeSim_.won);
            if (bonus > 0 && !arcadeSim_.rewardClaimed) {
                arcadeSim_.rewardClaimed = true;
                int wallet = GetMiniAppWallet(arcadeFromMenu_) + bonus;
                SetMiniAppWallet(arcadeFromMenu_, wallet);
                MarkSettingsDirty();
                PlayBanyaSound(achievementSound_, 0.85f);
            } else {
                PlayUISound();
            }
        }
        SyncArcadeUI();
    }
};

// ============================================================================
// На Linux проверяем именно тот SDL, который использует Urho3D, до создания
// Engine (его Audio-конструктор инициализируется ещё до Setup()).
// ============================================================================
#if defined(__linux__) && !defined(__ANDROID__)
int RunApplication() {
    bool diagnose = false;
    bool noSound = false;
    const Vector<String>& arguments = GetArguments();
    for (unsigned i = 0; i < (unsigned)arguments.Size(); ++i) {
        const String option = arguments[i].ToLower();
        if (option == "--diagnose-sdl") diagnose = true;
        else if (option == "-nosound") noSound = true;
    }
    const DesktopSDL::Result startup = DesktopSDL::Prepare(diagnose, noSound);
    if (!startup.run) return startup.exitCode;
    SharedPtr<Context> context(new Context());
    SharedPtr<MyApp> application(new MyApp(context, startup.disableAudio));
    return application->Run();
}
URHO3D_DEFINE_MAIN(RunApplication())
#else
URHO3D_DEFINE_APPLICATION_MAIN(MyApp)
#endif
