#!/usr/bin/env bash
# Builds a self-contained Debian/Ubuntu package for JCam.
#
# Usage: packaging/linux/build-deb.sh [version] [build-dir] [qt-dir] [out-dir]
#   version    package version (default: 1.0.0)
#   build-dir  CMake build directory containing the Linux `jcam` binary (default: build)
#   qt-dir     Qt prefix containing lib/ and plugins/ (default: detected via qmake6/qtpaths6)
#   out-dir    output folder for the .deb (default: packages)
#
# The package installs to /opt/jcam with a /usr/bin/jcam symlink, bundles the Qt
# libraries/plugins needed at runtime, and derives its Depends field from ldd.
set -euo pipefail

version="${1:-1.0.0}"
build_dir="${2:-build}"
qt_dir="${3:-}"
out_dir="${4:-packages}"

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$script_dir/../.." && pwd)"

cd "$root"
build_dir="$(cd "$build_dir" && pwd)"
mkdir -p "$out_dir"
out_dir="$(cd "$out_dir" && pwd)"

if [ -z "$qt_dir" ]; then
    if command -v qmake6 >/dev/null 2>&1; then
        qt_dir="$(qmake6 -query QT_INSTALL_PREFIX)"
    elif command -v qtpaths6 >/dev/null 2>&1; then
        qt_dir="$(qtpaths6 --query QT_INSTALL_PREFIX)"
    else
        echo "qt-dir not given and neither qmake6 nor qtpaths6 is on PATH." >&2
        exit 1
    fi
fi
qt_dir="$(cd "$qt_dir" && pwd)"
qt_lib="$qt_dir/lib"
qt_plugins="$qt_dir/plugins"

binary="$build_dir/jcam"
if [ ! -x "$binary" ]; then
    echo "Linux binary not found: $binary (build the project first)." >&2
    exit 1
fi
if [ ! -d "$qt_lib" ] || [ ! -d "$qt_plugins" ]; then
    echo "Qt prefix does not look right: $qt_dir" >&2
    exit 1
fi

for tool in dpkg-deb dpkg patchelf ldd gzip; do
    command -v "$tool" >/dev/null 2>&1 || { echo "Missing tool: $tool" >&2; exit 1; }
done

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

stage="$work/jcam_${version}_amd64"
appdir="$stage/opt/jcam"
libdir="$appdir/lib"
plugdir="$appdir/plugins"
mkdir -p "$appdir/bin" "$libdir" "$plugdir" "$stage/DEBIAN" \
         "$stage/usr/bin" "$stage/usr/share/applications" \
         "$stage/usr/share/metainfo" \
         "$stage/usr/share/icons/hicolor/512x512/apps" \
         "$stage/usr/share/doc/jcam"

# ---------------------------------------------------------------- executable
install -Dm755 "$binary" "$appdir/bin/jcam"

cat > "$appdir/bin/qt.conf" <<'EOF'
[Paths]
Prefix=..
Libraries=lib
Plugins=plugins
EOF

# ------------------------------------------------------------------ Qt libs
# Only the Qt/FFmpeg libraries actually needed by the executable and the
# curated plugins below are bundled. They are discovered iteratively with ldd.

# Copy a curated set of runtime plugins (no VNC/EGLFS/GStreamer extras).
copy_plugins() {
    local dir="$1"
    shift
    local src="$qt_plugins/$dir"
    [ -d "$src" ] || return 0
    local dest="$plugdir/$dir"
    mkdir -p "$dest"
    for f in "$src"/*.so; do
        [ -f "$f" ] || continue
        cp -a "$f" "$dest/"
    done
}

copy_plugins platforms
# Drop platform plugins that are not useful for a desktop preview app.
for unwanted in libqeglfs.so libqlinuxfb.so libqvnc.so libqvkkhrdisplay.so; do
    rm -f "$plugdir/platforms/$unwanted"
done
copy_plugins xcbglintegrations
copy_plugins wayland-decoration-client
copy_plugins wayland-graphics-integration-client
copy_plugins wayland-shell-integration
copy_plugins imageformats
copy_plugins iconengines

mkdir -p "$plugdir/multimedia"
if [ -f "$qt_plugins/multimedia/libffmpegmediaplugin.so" ]; then
    cp -a "$qt_plugins/multimedia/libffmpegmediaplugin.so" "$plugdir/multimedia/"
else
    echo "Warning: Qt FFmpeg multimedia plugin not found in $qt_plugins/multimedia" >&2
fi

# Copy any dependency that lives inside the Qt prefix (Qt modules, FFmpeg,
# ICU, ...). Searching $libdir first and then the Qt kit lets every staged ELF
# reveal its still-missing libraries.
for pass in 1 2 3 4 5 6; do
    changed=0
    while IFS= read -r -d '' elf; do
        while read -r line; do
            soname="$(awk '{print $1}' <<<"$line")"
            dep="$(awk '{for (i = 1; i <= NF; i++) if ($i == "=>") { print $(i + 1); exit }}' <<<"$line")"
            [ -n "$dep" ] || continue
            case "$dep" in
                "$stage"/*) continue ;;
                "$qt_dir"/*)
                    if [ ! -e "$libdir/$soname" ]; then
                        cp -L "$dep" "$libdir/$soname"
                        changed=1
                    fi
                    ;;
            esac
        done < <(LD_LIBRARY_PATH="$libdir:$qt_lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" ldd "$elf" 2>/dev/null || true)
    done < <(find "$appdir" -type f \( -name '*.so*' -o -name 'jcam' \) -print0)
    [ "$changed" -eq 0 ] && break
done

# Point every staged ELF at the bundled library directory.
while IFS= read -r -d '' elf; do
    if [ "$(head -c 4 "$elf" | tr -d '\0')" = $'\x7fELF' ]; then
        patchelf --set-rpath '/opt/jcam/lib' "$elf"
    fi
done < <(find "$appdir" -type f \( -name '*.so*' -o -name 'jcam' \) -print0)

# Verify that every dependency resolves.
missing=0
while IFS= read -r -d '' elf; do
    if [ "$(head -c 4 "$elf" | tr -d '\0')" = $'\x7fELF' ]; then
        while read -r line; do
            if [[ "$line" == *"not found"* ]]; then
                echo "Unresolved dependency in $elf: $line" >&2
                missing=1
            fi
        done < <(LD_LIBRARY_PATH="$libdir${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" ldd "$elf" 2>/dev/null || true)
    fi
done < <(find "$appdir" -type f \( -name '*.so*' -o -name 'jcam' \) -print0)
if [ "$missing" -ne 0 ]; then
    echo "Refusing to build a package with unresolved libraries." >&2
    exit 1
fi

# ----------------------------------------------------- desktop integration
ln -s /opt/jcam/bin/jcam "$stage/usr/bin/jcam"
install -Dm644 packaging/linux/jcam.desktop "$stage/usr/share/applications/jcam.desktop"
install -Dm644 packaging/flatpak/dev.jcam.JCam.metainfo.xml "$stage/usr/share/metainfo/dev.jcam.JCam.metainfo.xml"
install -Dm644 resources/icons/jcam.png "$stage/usr/share/icons/hicolor/512x512/apps/jcam.png"
install -Dm644 LICENSE "$stage/usr/share/doc/jcam/LICENSE"

cat > "$stage/usr/share/doc/jcam/copyright" <<EOF
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: JCam
Source: https://github.com/Yzedeka/Jcam

Files: *
Copyright: 2026 JetArndt
License: GPL-2.0-only
 On Debian systems, the complete text of the GNU General Public License
 version 2 can be found in "/usr/share/common-licenses/GPL-2".
 The full license text is also installed as /usr/share/doc/jcam/LICENSE.
EOF

printf 'jcam (%s) stable; urgency=medium\n\n  * Release %s.\n\n -- JetArndt <JetArndt@users.noreply.github.com>  Wed, 30 Dec 2026 12:00:00 +0000\n' \
    "$version" "$version" | gzip -9n > "$stage/usr/share/doc/jcam/changelog.Debian.gz"

# ------------------------------------------------------------- dependencies
deps_file="$work/depends.txt"
: > "$deps_file"
while IFS= read -r -d '' elf; do
    if [ "$(head -c 4 "$elf" | tr -d '\0')" = $'\x7fELF' ]; then
        while read -r line; do
            dep="$(awk '{for (i = 1; i <= NF; i++) if ($i == "=>") { print $(i + 1); exit }}' <<<"$line")"
            [ -n "$dep" ] || continue
            case "$dep" in
                "$stage"/*|/opt/jcam/*) continue ;;
            esac
            real="$(readlink -f "$dep" 2>/dev/null || echo "$dep")"
            pkg="$(dpkg -S "$real" 2>/dev/null | head -n1 | cut -d: -f1 || true)"
            if [ -z "$pkg" ]; then
                pkg="$(dpkg -S "$dep" 2>/dev/null | head -n1 | cut -d: -f1 || true)"
            fi
            if [ -n "$pkg" ]; then
                echo "$pkg" >> "$deps_file"
            fi
        done < <(LD_LIBRARY_PATH="$libdir${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" ldd "$elf" 2>/dev/null || true)
    fi
done < <(find "$appdir" -type f \( -name '*.so*' -o -name 'jcam' \) -print0)

deps_extra="$(sort -u "$deps_file" | grep -Ev '^(libc6|libgcc-s1|libstdc\+\+6|jcam)$' | paste -sd ',' - | sed 's/,/, /g' || true)"
depends="libc6, libgcc-s1, libstdc++6"
if [ -n "$deps_extra" ]; then
    depends="$depends, $deps_extra"
fi

installed_size="$(du -sk "$appdir" "$stage/usr" | awk '{s += $1} END {print s}')"

cat > "$stage/DEBIAN/control" <<EOF
Package: jcam
Version: $version
Section: video
Priority: optional
Architecture: amd64
Depends: $depends
Installed-Size: $installed_size
Maintainer: JetArndt <JetArndt@users.noreply.github.com>
Homepage: https://github.com/Yzedeka/Jcam
Description: simple cross-platform webcam viewer
 JCam lists the webcams attached to your computer and opens a live preview when
 you click a camera. It is a small Qt 6 application without recording, accounts
 or background services.
EOF

chmod 0644 "$stage/DEBIAN/control"

out_file="$out_dir/JCam-${version}-amd64.deb"
dpkg-deb --root-owner-group --build "$stage" "$out_file" >/dev/null
echo "Built $out_file"
