#!/usr/bin/env bash
# Build the distribution whose Qt libraries are loaded from ./lib.
set -euo pipefail

if [[ $# != 2 ]]; then
    echo "Usage: $0 /path/to/WeatherDiary /path/to/dist/linux" >&2
    exit 2
fi
app="$(realpath -e -- "$1")"
out="$(realpath -m -- "$2")"
if [[ ! -x "$app" || -e "$out" ]]; then
    echo 'Pass an executable and a new output directory.' >&2
    exit 2
fi
qtpaths="${QTPATHS:-qtpaths6}"
qtlibs="${QT_LIB_DIRECTORY:-$("$qtpaths" --query QT_INSTALL_LIBS)}"
qtplugs="${QT_PLUGIN_DIRECTORY:-$("$qtpaths" --query QT_INSTALL_PLUGINS)}"
qtdocs="${QT_DEBIAN_DOC_DIRECTORY:-/usr/share/doc}"
if [[ ! -d "$qtlibs" || ! -d "$qtplugs" ]]; then
    echo 'Qt SDK library or plugin directory not found.' >&2
    exit 2
fi

mkdir -p "$out"/{bin,lib,licenses}
install -m 755 "$app" "$out/bin/WeatherDiary"
copy_plugin() {
    local relative=$1
    [[ -f "$qtplugs/$relative" ]] || return 1
    mkdir -p "$out/plugins/$(dirname "$relative")"
    install -m 644 "$qtplugs/$relative" "$out/plugins/$relative"
}
for p in platforms/libqxcb.so platforms/libqoffscreen.so sqldrivers/libqsqlite.so; do
    copy_plugin "$p"
done
for p in platforms/libqminimal.so imageformats/libqgif.so imageformats/libqico.so \
    imageformats/libqjpeg.so imageformats/libqsvg.so iconengines/libqsvgicon.so \
    tls/libqcertonlybackend.so tls/libqopensslbackend.so \
    xcbglintegrations/libqxcb-glx-integration.so xcbglintegrations/libqxcb-egl-integration.so; do
    copy_plugin "$p" || :
done
cat > "$out/bin/qt.conf" <<'CONF'
[Paths]
Prefix = ..
Plugins = plugins
Libraries = lib
CONF
cat > "$out/run.sh" <<'RUN'
#!/bin/sh
set -eu
here="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
export LD_LIBRARY_PATH="$here/lib"
export QT_PLUGIN_PATH="$here/plugins"
exec "$here/bin/WeatherDiary" "$@"
RUN
chmod +x "$out/run.sh"

# Copy the library files under their SONAMEs (not symlinks).
# Keep system display, GL, SSL, SQLite, font and C-runtime libraries with the OS.
deps="$(LD_LIBRARY_PATH="$qtlibs${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" ldd "$app")"
while IFS= read -r -d '' p; do
    deps+=$'\n'"$(LD_LIBRARY_PATH="$qtlibs${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" ldd "$p")"
done < <(find "$out/plugins" -type f -name '*.so' -print0)
if grep -q 'not found' <<< "$deps"; then
    echo 'Missing a runtime dependency in the build environment:' >&2
    grep 'not found' <<< "$deps" >&2
    exit 1
fi
while IFS= read -r soname; do
    [[ -f "$qtlibs/$soname" ]] || { echo "Qt library not in SDK: $soname" >&2; exit 1; }
    install -m 644 "$qtlibs/$soname" "$out/lib/$soname"
done < <(awk '/^[[:space:]]*libQt6.* => / { print $1 }' <<< "$deps" | sort -u)

for license in LGPL-3 GPL-3 GPL-2; do
    if [[ -f "/usr/share/common-licenses/$license" ]]; then
        cp "/usr/share/common-licenses/$license" "$out/licenses/$license.txt"
    fi
done
# Debian Qt copyright notices include upstream and packaging credits.
for package in libqt6core6t64 libqt6svg6 libqt6sql6-sqlite qt6-qpa-plugins; do
    if [[ -f "$qtdocs/$package/copyright" ]]; then
        cp --dereference "$qtdocs/$package/copyright" "$out/licenses/$package-copyright.txt"
    fi
done
cp "$(dirname "$0")/README-linux.txt" "$out/README.txt"

# Verify clean-environment resolution via the same library directory as run.sh.
while IFS= read -r -d '' p; do
    links="$(env -i PATH=/usr/bin:/bin LD_LIBRARY_PATH="$out/lib" ldd "$p")"
    if grep -q 'not found' <<< "$links"; then
        printf '%s\n' "$p" "$links" >&2; exit 1
    fi
    if ! awk -v folder="$out/lib/" '/^[[:space:]]*libQt6.* => / && index($3,folder)!=1 {bad=1} END{exit bad+0}' <<< "$links"; then
        echo "A Qt library would load from outside the bundle: $p" >&2
        exit 1
    fi
done < <(find "$out/bin" "$out/plugins" -type f \( -name WeatherDiary -o -name '*.so' \) -print0)
printf 'Linux distribution: %s\n' "$out"
