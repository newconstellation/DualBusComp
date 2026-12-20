#!/usr/bin/env bash
# Builds the signed, notarized macOS installer (.pkg) for Dual Bus (AU + VST3).
#
#   packaging/build_installer.sh                # build, sign, notarize, staple
#   packaging/build_installer.sh --no-build     # package what's already in build-release
#   packaging/build_installer.sh --no-notarize  # signed only, for checking the packaging
#
# Runs on a Mac whose keychain holds the Developer ID Application and Developer
# ID Installer certificates, plus notary credentials stored once with:
#   xcrun notarytool store-credentials dualbus-notary
#
# Overrides, through environment variables:
#   DBC_SIGN_APP, DBC_SIGN_INSTALLER   identity names (default: found in the keychain)
#   DBC_NOTARY_PROFILE                 keychain profile (default: dualbus-notary)
#   DBC_JUCE_PATH                      local JUCE checkout (default: fetched by CMake)
set -euo pipefail

cd "$(dirname "$0")/.."
ROOT="$(pwd)"
BUILD_DIR="$ROOT/build-release"
OUT_DIR="$ROOT/dist"
NAME="Dual Bus"
ID_BASE="com.newconstellation.dualbus"
PROFILE="${DBC_NOTARY_PROFILE:-dualbus-notary}"
VERSION="$(sed -nE 's/^project\(DualBus VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)"
[[ -n "$VERSION" ]] || { echo "no version found in CMakeLists.txt" >&2; exit 1; }

BUILD=1
NOTARIZE=1
for arg in "$@"; do
    case "$arg" in
        --no-build) BUILD=0 ;;
        --no-notarize) NOTARIZE=0 ;;
        *) echo "unknown option: $arg" >&2; exit 2 ;;
    esac
done

# First identity in the keychain of the given kind.
find_identity() {
    security find-identity -v | sed -nE "s/.*\"($1: [^\"]+)\".*/\1/p" | sort -u | sed -n 1p
}
SIGN_APP="${DBC_SIGN_APP:-$(find_identity "Developer ID Application")}"
SIGN_INSTALLER="${DBC_SIGN_INSTALLER:-$(find_identity "Developer ID Installer")}"
[[ -n "$SIGN_APP" ]] || { echo "no Developer ID Application certificate in the keychain" >&2; exit 1; }
[[ -n "$SIGN_INSTALLER" ]] || { echo "no Developer ID Installer certificate in the keychain" >&2; exit 1; }

# Check the notary credentials before spending time on a build.
if [[ $NOTARIZE == 1 ]] && ! xcrun notarytool history --keychain-profile "$PROFILE" >/dev/null; then
    echo "notary profile '$PROFILE' does not work; create it with:" >&2
    echo "  xcrun notarytool store-credentials $PROFILE" >&2
    exit 1
fi

if [[ $BUILD == 1 ]]; then
    CMAKE="$(command -v cmake || true)"
    [[ -z "$CMAKE" && -x /Applications/CMake.app/Contents/bin/cmake ]] && CMAKE=/Applications/CMake.app/Contents/bin/cmake
    [[ -n "$CMAKE" ]] || { echo "cmake not found (install it or CMake.app)" >&2; exit 1; }
    GEN=(-G Xcode)
    command -v ninja >/dev/null && GEN=(-G Ninja -DCMAKE_BUILD_TYPE=Release)
    "$CMAKE" -S . -B "$BUILD_DIR" "${GEN[@]}" \
        -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
        -DDBC_JUCE_PATH="${DBC_JUCE_PATH:-}" -DDBC_BUILD_TESTS=ON
    "$CMAKE" --build "$BUILD_DIR" --config Release --target DualBus_AU DualBus_VST3 DualBusTests
    "$BUILD_DIR/DualBusTests_artefacts/Release/DualBusTests"
fi

ART="$BUILD_DIR/DualBus_artefacts/Release"
AU="$ART/AU/$NAME.component"
VST3="$ART/VST3/$NAME.vst3"
for b in "$AU" "$VST3"; do [[ -d "$b" ]] || { echo "missing $b" >&2; exit 1; }; done

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK/au/root" "$WORK/au/scripts" "$WORK/vst3/root" "$WORK/pkgs" "$OUT_DIR"
ditto "$AU" "$WORK/au/root/$NAME.component"
ditto "$VST3" "$WORK/vst3/root/$NAME.vst3"
# Drop extended attributes, so the payload has no "._" AppleDouble files.
xattr -cr "$WORK/au/root" "$WORK/vst3/root"

# Sign with the hardened runtime and a secure timestamp; notarization needs both.
for b in "$WORK/au/root/$NAME.component" "$WORK/vst3/root/$NAME.vst3"; do
    codesign --force --options runtime --timestamp --sign "$SIGN_APP" "$b"
    codesign --verify --deep --strict --verbose=2 "$b"
    ARCHS=" $(lipo -archs "$b/Contents/MacOS/$NAME") "
    [[ "$ARCHS" == *" arm64 "* && "$ARCHS" == *" x86_64 "* ]] || { echo "not universal: $b ($ARCHS)" >&2; exit 1; }
done

# Refresh the Audio Unit cache after installing, so hosts see the new version.
cat > "$WORK/au/scripts/postinstall" <<'EOF'
#!/bin/sh
killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true
exit 0
EOF
chmod +x "$WORK/au/scripts/postinstall"

# Keep the bundles where we put them, even if an older copy sits elsewhere.
component_pkg() {
    local kind=$1 location=$2 extra=("${@:3}")
    pkgbuild --analyze --root "$WORK/$kind/root" "$WORK/$kind/components.plist" >/dev/null
    plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/$kind/components.plist"
    pkgbuild --root "$WORK/$kind/root" \
        --component-plist "$WORK/$kind/components.plist" \
        --identifier "$ID_BASE.$kind" --version "$VERSION" \
        --install-location "$location" ${extra[@]+"${extra[@]}"} \
        "$WORK/pkgs/$kind.pkg"
}
component_pkg au "/Library/Audio/Plug-Ins/Components" --scripts "$WORK/au/scripts"
component_pkg vst3 "/Library/Audio/Plug-Ins/VST3"

sed -e "s/@VERSION@/$VERSION/g" -e "s/@ID@/$ID_BASE/g" packaging/distribution.xml > "$WORK/distribution.xml"

# Built under a temporary name: dist/ only ever gets the finished installer.
PKG="$WORK/DualBus-$VERSION-macOS.pkg"
productbuild --distribution "$WORK/distribution.xml" \
    --package-path "$WORK/pkgs" \
    --resources packaging/resources \
    --sign "$SIGN_INSTALLER" --timestamp "$PKG"
pkgutil --check-signature "$PKG"

if [[ $NOTARIZE == 1 ]]; then
    # notarytool can exit 0 for a rejected submission, so read the status.
    xcrun notarytool submit "$PKG" --keychain-profile "$PROFILE" --wait \
        --output-format plist > "$WORK/notary.plist" || { cat "$WORK/notary.plist" >&2; exit 1; }
    STATUS="$(plutil -extract status raw "$WORK/notary.plist")"
    SUBMISSION="$(plutil -extract id raw "$WORK/notary.plist")"
    echo "Notarization $SUBMISSION: $STATUS"
    if [[ "$STATUS" != Accepted ]]; then
        xcrun notarytool log "$SUBMISSION" --keychain-profile "$PROFILE" >&2
        exit 1
    fi
    xcrun stapler staple "$PKG"
    xcrun stapler validate "$PKG"
    spctl --assess --type install --verbose=2 "$PKG"
    FINAL="$OUT_DIR/DualBus-$VERSION-macOS.pkg"
else
    FINAL="$OUT_DIR/DualBus-$VERSION-macOS-not-notarized.pkg"
fi
mv -f "$PKG" "$FINAL"
echo "Built $FINAL"
