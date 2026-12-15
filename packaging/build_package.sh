#!/usr/bin/env bash
# Сборка установочного пакета из рабочей копии без изменения основных build-каталогов.
set -Eeuo pipefail
export LC_ALL=C

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
PACKAGING="$ROOT/packaging"
OUT="${PAGING_DIST_DIR:-$ROOT/dist}"
VERSION="${PAGING_VERSION:-1.0.0}"
MAINTAINER="${PAGING_MAINTAINER:-PagingAlgorithms maintainer <maintainer@localhost>}"
JOBS="${PAGING_JOBS:-$(nproc)}"

fail() { printf 'Ошибка: %s\n' "$*" >&2; exit 1; }
step() { printf '\n==> %s\n' "$*"; }
for cmd in cmake cpack go gcc g++ dpkg dpkg-deb dpkg-query dpkg-shlibdeps readelf ldd; do
    command -v "$cmd" >/dev/null || fail "не найдена команда $cmd"
done
[[ $(uname -s) == Linux ]] || fail 'сборка предназначена для Linux'
[[ $(dpkg --print-architecture) == amd64 && $(go env GOARCH) == amd64 && $(go env GOOS) == linux ]] || fail 'требуется нативная сборка Linux amd64'
[[ "$JOBS" =~ ^[1-9][0-9]*$ ]] || fail 'PAGING_JOBS должно быть положительным целым числом'
[[ -f "$ROOT/server/go.mod" && -f "$ROOT/client/CMakeLists.txt" && -d "$ROOT/dll_api/api_headers" ]] || fail 'неполная структура проекта; распакуйте архив в корень репозитория'

# Используем системный Qt из APT: пакет не должен зависеть от /opt/Qt SDK.
if command -v qmake6 >/dev/null; then
    QT_PLUGINS="$(qmake6 -query QT_INSTALL_PLUGINS)"
elif command -v qtpaths6 >/dev/null; then
    QT_PLUGINS="$(qtpaths6 --query QT_INSTALL_PLUGINS)"
else
    fail 'не найдены qtpaths6 или qmake6; установите qt6-base-dev'
fi
[[ -d "$QT_PLUGINS/platforms" ]] || fail "каталог платформенных плагинов не найден: $QT_PLUGINS"
plugin_owner() {
    local file="$1" line
    line="$(dpkg-query -S "$file" 2>/dev/null | head -n 1)" || return 1
    [[ -n "$line" ]] || return 1
    printf '%s\n' "${line%%:*}"
}
QPA_OWNER="$(plugin_owner "$QT_PLUGINS/platforms/libqxcb.so")" || fail 'плагин XCB не принадлежит системному DEB-пакету; нужен Qt из APT'
# XCB обязателен; при наличии системного Wayland-плагина добавляем его пакет.
QT_DEPENDS="$QPA_OWNER"
for plugin in "$QT_PLUGINS"/platforms/libqwayland*.so; do
    [[ -f "$plugin" ]] || continue
    if owner="$(plugin_owner "$plugin")"; then
        case ", $QT_DEPENDS, " in
            *", $owner, "*) ;;
            *) QT_DEPENDS+=", $owner" ;;
        esac
    fi
done
step "Пакеты платформенных плагинов Qt: $QT_DEPENDS"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/paging-package.XXXXXXXX")"
cleanup() {
    local status=$?
    if [[ $status != 0 || ${PAGING_KEEP_BUILD:-0} == 1 ]]; then
        printf '\nПромежуточные файлы оставлены в %s\n' "$WORK" >&2
    else
        rm -rf -- "$WORK"
    fi
}
trap cleanup EXIT
mkdir -p "$WORK/server" "$WORK/dll_api" "$WORK/bin" "$WORK/lib/paging-algorithms" "$WORK/out" "$OUT"

step 'Сборка библиотеки C++ (Release)'
cmake -S "$ROOT" -B "$WORK/build" -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_TESTING=OFF -DCMAKE_DISABLE_FIND_PACKAGE_Doxygen=TRUE
cmake --build "$WORK/build" --config Release --target Paging_Algorithm_lib --parallel "$JOBS"
LIB="$WORK/build/libPaging_Algorithm_lib.so"
[[ -f "$LIB" ]] || fail "библиотека не найдена: $LIB"
cp -- "$LIB" "$WORK/lib/paging-algorithms/"

step 'Сборка Go-сервера с cgo и относительным RUNPATH'
# Существующий binding.go ищет заголовки и библиотеку относительно SRCDIR.
# Временная структура воспроизводит эти пути, не меняя binding.go.
cp -a -- "$ROOT/server/cmd" "$ROOT/server/internal" "$ROOT/server/go.mod" "$WORK/server/"
if [[ -f "$ROOT/server/go.sum" ]]; then cp -- "$ROOT/server/go.sum" "$WORK/server/"; fi
cp -a -- "$ROOT/dll_api/api_headers" "$WORK/dll_api/"
(
    cd "$WORK/server"
    CGO_ENABLED=1 go build -trimpath -buildvcs=false \
        -ldflags '-linkmode=external -extldflags=-Wl,-rpath,$ORIGIN/../lib/paging-algorithms' \
        -o "$WORK/bin/paging-server" ./cmd/server
)
readelf -d "$WORK/bin/paging-server" | grep -E '(RUNPATH|RPATH)' | grep -F '$ORIGIN/../lib/paging-algorithms' >/dev/null || fail 'не удалось установить RUNPATH'

step 'Сборка Qt-клиента (Release)'
cmake -S "$ROOT/client" -B "$WORK/client-build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$WORK/client-build" --config Release --target PagingDesktopClient --parallel "$JOBS"
[[ -x "$WORK/client-build/PagingDesktopClient" ]] || fail 'Qt-клиент не найден'
cp -- "$WORK/client-build/PagingDesktopClient" "$WORK/bin/paging-client"

step 'Проверка динамических зависимостей'
for binary in "$WORK/bin/paging-server" "$WORK/bin/paging-client" "$LIB"; do
    # Не используем LD_LIBRARY_PATH из окружения разработчика.
    deps="$(env -u LD_LIBRARY_PATH ldd "$binary")" || fail "ldd завершился ошибкой: $binary"
    printf '%s\n%s\n' "$binary" "$deps"
    [[ "$deps" != *'not found'* ]] || fail "не найдена динамическая зависимость: $binary"
done

step 'Создание DEB через CPack'
cmake -S "$PACKAGING" -B "$WORK/package" \
    -DPAGING_SERVER="$WORK/bin/paging-server" \
    -DPAGING_CLIENT="$WORK/bin/paging-client" \
    -DPAGING_LIBRARY="$LIB" \
    -DPAGING_QT_DEPENDS="$QT_DEPENDS" \
    -DPAGING_VERSION="$VERSION" \
    -DPAGING_MAINTAINER="$MAINTAINER"
(cd "$WORK/package" && cpack -G DEB -B "$WORK/out")
shopt -s nullglob
packages=("$WORK/out/"*.deb)
[[ ${#packages[@]} == 1 ]] || fail 'ожидался один DEB-пакет'
package="${packages[0]}"
# Проверяем метаданные и содержимое до публикации файла.
dpkg-deb -I "$package"
dpkg-deb -c "$package"
install -m 0644 -- "$package" "$OUT/"
printf '\nГотовый пакет: %s/%s\n' "$(cd "$OUT" && pwd -P)" "$(basename "$package")"
