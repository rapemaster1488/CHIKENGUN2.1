# Источники контента CHIKENGUN 2.5.6

Корневая лицензия проекта — MIT (`/LICENSE`), но она распространяется на **код**
и на собственный контент. Часть файлов в `Data/` — не наши, и у них свои условия.
Этот файл фиксирует происхождение каждого «чужого» ассета, чтобы MIT в корне не
читался как «весь контент тоже MIT».

## Собственный контент (MIT, © CHIKENGUN Contributors)

| Что | Где |
|---|---|
| Все PBR-текстуры, генерируемые сборкой | `tools/gen_textures_4k.cpp` → `build/Data/Textures` |
| Звуки интерфейса, оружия, казино, бани | `tools/gen_sounds.py` → `Data/Sounds` |
| Заставка, свечение, атлас фишек | `tools/gen_splash_*.py`, `tools/gen_chip_atlas.py` |
| Модели-примитивы сцены | `Data/Models/{Box,Sphere,Cone,Cylinder,Plane}.mdl` (Urho3D, MIT) |

## Сторонние ассеты

| Ассет | Лицензия | Примечание |
|---|---|---|
| Движок Urho3D 1.9.0 (`CoreData/`) | MIT, © Urho3D project | Собирается из исходников; см. `tools/patch_urho_apple_cpu.py` о локальных патчах |
| Шрифт **Anonymous Pro** (`Data/Fonts/`) | SIL Open Font License 1.1 | Текст лицензии рядом: `Data/Fonts/OFL.txt` |
| Модель и текстуры **Mutant** (`Data/Models/Mutant/`) | MIT, © Urho3D sample | Демонстрационный ассет движка, в игре не используется |
| Модель **Kachujin** (`Data/Models/Kachujin/`) | MIT, © Urho3D sample | То же: демо-ассет движка |
| Сцена и звуки **NinjaSnowWar** (`Data/Models/NinjaSnowWar/`, `Data/Music/Ninja Gods.ogg`) | MIT, © Urho3D sample | Демо-контент движка |

Все перечисленные файлы приходят из репозитория Urho3D 1.9.0, который распространяется
под MIT с сохранением copyright-нотиса. Исходная нотиса — в `CoreData/` и в
`Data/Fonts/read_me.html`.

> **Важно:** начиная с 2.5.6 сборка не кладёт демо-контент движка в поставку
> (`Scripts/`, `Urho2D/`, `Models/Mutant`, `Models/Kachujin`, `Models/NinjaSnowWar`,
> `Music/Ninja Gods.ogg`), потому что игра собрана без AngelScript и Urho2D и эти
> файлы невозможно загрузить. Для отладки: `CHIKENGUN_KEEP_ENGINE_DEMOS=1 ./build.sh`.

## Если вы добавляете контент

Добавьте строку в таблицу выше: имя файла, лицензия, ссылка на источник и автор.
Без этого PR с новыми ассетами не должен попадать в `main` — иначе проект
распространяет контент, права на который не подтверждены.
