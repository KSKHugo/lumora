#!/bin/zsh
# Baut „Lumora Sync.app“ für macOS: Universal-App (Apple Silicon und Intel), signiert mit einem
# „Developer ID Application“-Zertifikat, von Apple notarisiert und „gestapelt“ – damit öffnet sie sich
# nach dem Download per Doppelklick, ohne Warnung von Gatekeeper.
#
# Aufruf: tools/lumora-sync/macos/build_app.sh <zielordner> <version>
#
# Braucht nur auf dem Mac, der das Release baut (nichts davon landet im Repository):
#   - ein „Developer ID Application“-Zertifikat im Schlüsselbund
#   - Zugangsdaten für die Notarisierung als Schlüsselbund-Profil, einmalig angelegt mit
#       xcrun notarytool store-credentials lumora-notarize --apple-id <apple-id> --team-id <team-id>
#     (mit einem app-spezifischen Passwort von appleid.apple.com, nie dem Apple-ID-Passwort)
#
# Umgebung: DEVELOPER_ID (SHA-1 des Zertifikats), NOTARY_PROFILE (Profilname),
#           LUMORA_UNSIGNED=1 – ohne Zertifikat nur lokal signieren (zum Ausprobieren, nicht zum Verteilen)
set -euo pipefail
HERE=${0:A:h}
ROOT=${HERE:h:h:h}
DEST=${1:?Zielordner fehlt}
VER=${2:?Version fehlt}
APP="$DEST/Lumora Sync.app"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

# ---------------------------------------------------------------- 1. Programm (universal)
for arch in arm64 x86_64; do
  swiftc -O -target $arch-apple-macos11 "$HERE/main.swift" -o "$WORK/ls-$arch"
done
lipo -create "$WORK/ls-arm64" "$WORK/ls-x86_64" -output "$WORK/Lumora Sync"

# ---------------------------------------------------------------- 2. App-Paket
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources/Lumora Sync/assets/third-party"
sed "s/@VERSION@/$VER/g" "$HERE/Info.plist" > "$APP/Contents/Info.plist"
printf 'APPL????' > "$APP/Contents/PkgInfo"
cp "$WORK/Lumora Sync" "$APP/Contents/MacOS/"
cp -R "$HERE"/*.lproj "$APP/Contents/Resources/"
swift "$HERE/make_icon.swift" "$ROOT/assets/brand/lumora-mark.svg" "$WORK/AppIcon.iconset"
iconutil -c icns "$WORK/AppIcon.iconset" -o "$APP/Contents/Resources/AppIcon.icns"
R="$APP/Contents/Resources/Lumora Sync"
cp "$ROOT/tools/lumora-sync/lumora_sync.py" "$ROOT/tools/lumora-sync/lumora_sync_gui.py" "$R/"
cp -R "$ROOT/tools/lumora-sync/web" "$R/"
cp -R "$ROOT/assets/brand" "$ROOT/assets/consoles" "$R/assets/"
cp -R "$ROOT/assets/third-party/systems" "$ROOT/assets/third-party/sony" "$R/assets/third-party/"
find "$APP" -name .DS_Store -delete
find "$APP" -name __pycache__ -prune -exec rm -rf {} +
xattr -cr "$APP"

# ---------------------------------------------------------------- 3. Signieren
# Von mehreren Developer-ID-Zertifikaten (ein erneuertes trägt denselben Namen) das am längsten gültige
newest_developer_id() {
  local hash end
  for hash in $(security find-identity -v -p codesigning | grep '"Developer ID Application' | awk '{ print $2 }'); do
    end="$(security find-certificate -a -Z -p -c "Developer ID Application" \
      | awk -v h="$hash" '/^SHA-1 hash:/ { on = ($3 == h) } on && /BEGIN CERTIFICATE/ { p = 1 } p { print } /END CERTIFICATE/ { p = 0 }' \
      | openssl x509 -noout -enddate | cut -d= -f2)"
    echo "$(LC_ALL=C date -j -f "%b %e %T %Y %Z" "$end" +%s 2>/dev/null || echo 0) $hash"
  done | sort -rn | head -1 | awk '{ print $2 }'
}

if [[ ${LUMORA_UNSIGNED:-} == 1 ]]; then
  codesign --force --sign - "$APP"
  print "== Lumora Sync.app gebaut (nur lokal signiert, NICHT zum Verteilen)"
  exit 0
fi

DEVELOPER_ID="${DEVELOPER_ID:-$(newest_developer_id)}"
[[ -n $DEVELOPER_ID ]] || { echo "Kein „Developer ID Application“-Zertifikat im Schlüsselbund (oder LUMORA_UNSIGNED=1)." >&2; exit 1; }
codesign --force --options runtime --timestamp --sign "$DEVELOPER_ID" "$APP"
codesign --verify --strict --deep "$APP"

# ---------------------------------------------------------------- 4. Notarisieren
# Das Profil ist nur ein Schlüsselbund-Name für dieselben Zugangsdaten – eines einer anderen App
# desselben Teams funktioniert genauso.
if [[ -z ${NOTARY_PROFILE:-} ]]; then
  for candidate in lumora-notarize hybrid-notarize lightcraft-notarize; do
    if xcrun notarytool history --keychain-profile "$candidate" >/dev/null 2>&1; then
      NOTARY_PROFILE=$candidate
      break
    fi
  done
fi
[[ -n ${NOTARY_PROFILE:-} ]] || { echo "Keine Zugangsdaten für die Notarisierung (siehe Kopf dieses Skripts)." >&2; exit 1; }

ditto -c -k --keepParent "$APP" "$WORK/notarize.zip"
xcrun notarytool submit "$WORK/notarize.zip" --keychain-profile "$NOTARY_PROFILE" --wait | tee "$WORK/notary.log"
grep -q "status: Accepted" "$WORK/notary.log" || { echo "Notarisierung abgelehnt (siehe oben)." >&2; exit 1; }
xcrun stapler staple "$APP"
xcrun stapler validate "$APP"
spctl --assess --type execute --verbose=2 "$APP"
print "== Lumora Sync.app gebaut, signiert und notarisiert"
