#!/usr/bin/env bash
# ============================================================================
# CHIKENGUN doctor — быстрая диагностика лаунчеров (build.sh / run.sh).
#
# Отвечает на вопрос «почему ./run.sh падает на разборе скрипта», без сборки,
# без Urho3D и без сети. Ничего не пишет в репозиторий, только читает.
#
#   ./tools/doctor.sh
#
# Код возврата: 0 — проблем нет, 1 — есть проблемы (подсказки в выводе).
# ============================================================================
if [ -z "${BASH_VERSION:-}" ]; then exec bash "$0" "$@"; fi
set -uo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 1

problems=0
warnings=0

say()  { printf '%s\n' "$*"; }
head2() { printf '\n=== %s ===\n' "$*"; }
bad()  { printf '  [ПРОБЛЕМА] %s\n' "$*"; problems=$((problems + 1)); }
warn() { printf '  [внимание] %s\n' "$*"; warnings=$((warnings + 1)); }
ok()   { printf '  ok         %s\n' "$*"; }

say "[doctor] CHIKENGUN: диагностика лаунчеров в $ROOT"

# ---- 1. Оболочка -----------------------------------------------------------
head2 "1. Оболочка"
say "  bash: ${BASH_VERSINFO[0]}.${BASH_VERSINFO[1]}.${BASH_VERSINFO[2]} ($(command -v bash || echo 'не найден'))"
case "$(uname -s)" in
    Linux|Darwin|MINGW*|MSYS*|CYGWIN*) ok "платформа $(uname -s) поддерживается" ;;
    *) warn "неизвестная платформа $(uname -s); ожидаются Linux/macOS/MSYS2" ;;
esac

# ---- 2. Синтаксис всех шелл-скриптов ---------------------------------------
head2 "2. Синтаксис скриптов (bash -n)"
scripts=(build.sh run.sh)
while IFS= read -r extra; do
    scripts+=("$extra")
done < <(find tools tests -maxdepth 1 -name '*.sh' -type f 2>/dev/null | sort)
for s in "${scripts[@]}"; do
    if [ ! -f "$s" ]; then
        bad "$s отсутствует — восстановите его из репозитория (см. вывод ниже)"
        continue
    fi
    if err="$(bash -n "$s" 2>&1)"; then
        ok "$s"
    else
        line="$(printf '%s' "$err" | sed -n 's/.*line \([0-9][0-9]*\).*/\1/p' | head -1)"
        bad "$s не разбирается: $err"
        if [ -n "$line" ]; then
            say "             строка $line: $(sed -n "${line}p" "$s" | cut -c1-100)"
        fi
    fi
done

# ---- 3. Конфликтные маркеры (самая частая причина ошибки про <<<) ----------
head2 "3. Маркеры незавершённого merge"
markers="$(grep -rnE '^(<<<<<<<|=======|>>>>>>>)( |$)' \
    --include='*.sh' --include='*.ps1' --include='*.cpp' --include='*.h' \
    --include='*.yml' --include='*.nix' . 2>/dev/null | head -10)"
if [ -n "$markers" ]; then
    bad "найдены маркеры конфликта — bash видит в них оператор <<<:"
    printf '%s\n' "$markers" | sed 's/^/             /'
    say "             Исправление: уберите маркеры или верните файл из git (см. блок 6)."
else
    ok "конфликтных маркеров нет"
fi

# ---- 4. Перевод строк CRLF и «here-string» в POSIX-скриптах ---------------
head2 "4. Кодировка и подозрительные конструкции"
for s in "${scripts[@]}"; do
    [ -f "$s" ] || continue
    if grep -qU $'\r' "$s" 2>/dev/null; then
        bad "$s с переводами строк CRLF — под bash это даёт '$'\\r': command not found'"
        say "             Исправление: sed -i 's/\\r$//' '$s'  (или git config core.autocrlf input)"
    fi
    if [ "$s" = "build.sh" ] || [ "$s" = "run.sh" ]; then
        # Настоящий here-string: <<<, не входящий в маркер конфликта <<<<<<<
        # и не закомментированный. Именно он ломает разбор в POSIX sh.
        if hits="$(grep -nE '(^|[^<])<<<([^<]|$)' "$s" | grep -vE ':[0-9]+:[[:space:]]*#' | head -5)"; then
            bad "$s содержит '<<<' (в bash это here-string, а в sh — синтаксическая ошибка):"
            printf '%s\n' "$hits" | sed 's/^/             /'
        fi
        shebang="$(head -1 "$s")"
        case "$shebang" in
            '#!/usr/bin/env bash'|'#!/bin/bash') ok "$s: корректный shebang" ;;
            *) warn "$s: shebang '$shebang' — ожидается '#!/usr/bin/env bash'" ;;
        esac
    fi
done

# ---- 5. Соответствие репозиторию (если это git-копия) ----------------------
head2 "5. Версия файлов"
if git -C "$ROOT" rev-parse --git-dir >/dev/null 2>&1; then
    branch="$(git -C "$ROOT" rev-parse --abbrev-ref HEAD 2>/dev/null)"
    commit="$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null)"
    ok "это git-копия: ветка $branch, коммит $commit"
    dirty="$(git -C "$ROOT" status --porcelain -- build.sh run.sh 2>/dev/null)"
    if [ -n "$dirty" ]; then
        if printf '%s' "$dirty" | grep -qE '^(UU|AA|DD|U.|.U)'; then
            bad "незавершённый merge в build.sh/run.sh — файл содержит маркеры конфликта:"
            printf '%s\n' "$dirty" | sed 's/^/             /'
        else
            warn "build.sh/run.sh изменены локально (это нормально для своих правок):"
            printf '%s\n' "$dirty" | sed 's/^/             /'
            say "             Если правок не делали — вернуть эталон:"
            say "               git checkout origin/main -- build.sh run.sh"
        fi
    else
        ok "build.sh и run.sh совпадают с коммитом"
    fi
    if origin="$(git -C "$ROOT" rev-parse --short origin/main 2>/dev/null)"; then
        if [ "$(git -C "$ROOT" rev-parse HEAD)" = "$(git -C "$ROOT" rev-parse origin/main)" ]; then
            ok "HEAD совпадает с origin/main ($origin)"
        else
            warn "HEAD ($commit) != origin/main ($origin): возможно, копия устарела"
        fi
    else
        warn "origin/main не найден локально — выполните: git fetch origin"
    fi
else
    warn "это не git-копия ($ROOT/.git отсутствует) — версию файлов не с чем сравнить"
fi

# ---- 6. Что делать -------------------------------------------------------
head2 "Как исправить"
if [ "$problems" -eq 0 ]; then
    say "  Проблем в лаунчерах не найдено."
    say "  Если ./run.sh всё равно падает — покажите вывод: bash -x ./run.sh 2>&1 | tail -40"
else
    say "  Вариант A (копия из git, своих правок в скриптах нет):"
    say "      git fetch origin && git checkout origin/main -- build.sh run.sh"
    say "  Вариант B (свои правки есть — сохраните их и обновите файлы):"
    say "      git stash push build.sh run.sh && git checkout origin/main -- build.sh run.sh"
    say "  Вариант C (это не git-копия или она сильно устарела — свежий клон):"
    say "      cd .. && mv '$ROOT' '${ROOT}.old' \\"
    say "        && git clone https://github.com/rapemaster1488/CHIKENGUN2.1.git '$ROOT'"
    say "  Проверка после исправления:  ./tools/doctor.sh && ./run.sh"
fi

printf '\n[doctor] проблем: %d, предупреждений: %d\n' "$problems" "$warnings"
[ "$problems" -eq 0 ]
