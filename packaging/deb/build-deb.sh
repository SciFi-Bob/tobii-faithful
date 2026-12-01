#!/bin/bash
set -euo pipefail
SRC="$(cd "${1:?usage: build-deb.sh SRC VERSION RELEASE URL OUTDIR [DEPS]}" && pwd)"
VERSION="${2:?}"
RELEASE="${3:?}"
URL="${4:?}"
OUTDIR="${5:?}"
DEPS="${6:-}"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
ROOT="$WORK/debian/tobii-faithful"

cmake -S "$SRC" -B "$WORK/build" -G Ninja \
    ${DEPS:+-C "$DEPS/deps.cmake"} \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_INSTALL_LIBDIR=lib \
    -DBUILD_SHARED_LIBS=OFF \
    -DBUILD_TESTING=OFF \
    -DTOBII_REQUIRE_BRIDGE=ON \
    -DTOBII_INSTALL_UDEV_RULES=OFF \
    -DTOBII_SYSTEMD_USER_UNIT_DIR=/usr/lib/systemd/user \
    -DTOBII_PROJECT_URL="$URL" \
    -DTOBII_VERSION="$VERSION" >/dev/null
cmake --build "$WORK/build"
DESTDIR="$ROOT" cmake --install "$WORK/build" >/dev/null

install -Dm0644 "$SRC/configs/udev/60-tobii-eyetracker5.rules" \
    "$ROOT/usr/lib/udev/rules.d/60-tobii-eyetracker5.rules"
lic="$ROOT/usr/share/licenses/tobii-faithful"
install -Dm0644 -t "$lic" "$SRC/LICENSE" "$SRC/THIRD-PARTY-NOTICES.md" \
    "$SRC/third_party/imgui/LICENSE.txt"
install -Dm0644 -t "$lic/licenses" "$SRC"/licenses/*

find "$ROOT/usr/bin" "$ROOT/usr/lib/tobii-faithful" -type f -print0 \
    | while IFS= read -r -d '' f; do
          if file -b "$f" | grep -q '^ELF'; then strip --strip-unneeded "$f"; fi
      done

mkdir -p "$ROOT/DEBIAN"
printf 'Source: tobii-faithful\n\nPackage: tobii-faithful\nArchitecture: amd64\n' \
    > "$WORK/debian/control"
elfs=()
while IFS= read -r -d '' f; do
    file -b "$f" | grep -q '^ELF' && elfs+=("-e$f")
done < <(find "$ROOT/usr/bin" "$ROOT/usr/lib/tobii-faithful" -type f -print0)
shlibs="$(cd "$WORK" && dpkg-shlibdeps -O -l"$ROOT/usr/lib/tobii-faithful" "${elfs[@]}" \
          | sed -n 's/^shlibs:Depends=//p')"
[ -n "$shlibs" ] || { echo "build-deb: dpkg-shlibdeps found no dependencies" >&2; exit 1; }

size_kb="$(du -sk --exclude=DEBIAN "$ROOT" | cut -f1)"
cat > "$ROOT/DEBIAN/control" <<CONTROL
Package: tobii-faithful
Version: $VERSION-$RELEASE
Architecture: amd64
Maintainer: tobii-faithful <$URL>
Installed-Size: $size_kb
Depends: $shlibs, systemd, udev, x11-xserver-utils, hicolor-icon-theme
Recommends: xwayland
Suggests: wine
Section: misc
Priority: optional
Homepage: $URL
Description: Linux runtime for the Tobii Eye Tracker 5
 Head tracking and gaze for games, from the Tobii Eye Tracker 5 over USB.
 Games that ship Tobii's own integration DLL, run under Wine or Proton, get
 head pose and gaze as they would on Windows.
CONTROL
install -m0755 "$HERE/postinst" "$HERE/prerm" "$ROOT/DEBIAN/"

mkdir -p "$OUTDIR"
dpkg-deb --root-owner-group -Zxz --build "$ROOT" \
    "$OUTDIR/tobii-faithful_${VERSION}-${RELEASE}_amd64.deb" >/dev/null
echo "build-deb: $OUTDIR/tobii-faithful_${VERSION}-${RELEASE}_amd64.deb"
