#!/bin/bash
# Run ./build.sh and ./scripts/assets.sh scene first. This packages the existing
# binary and assets for local use. It neither compiles nor launches the app.
set -euo pipefail
cd "$(dirname "$0")/.."
export LC_ALL=C
if [[ -x /Library/Developer/CommandLineTools/usr/bin/otool ]]; then
    export DEVELOPER_DIR=/Library/Developer/CommandLineTools
    export PATH="$DEVELOPER_DIR/usr/bin:$PATH"
    export CODESIGN_ALLOCATE="$DEVELOPER_DIR/usr/bin/codesign_allocate"
fi
fail() { echo "$*" >&2; exit 1; }
[[ -x build/perth ]] || fail 'Missing build/perth. Run ./build.sh first.'
[[ -s data/geo.bin ]] || fail 'Install the scene with ./scripts/assets.sh scene.'
identifier=com.github.elcronos.Perth
output='build/release/Perth.app'
mkdir -p build/release
stage=$(mktemp -d build/release/.perth.XXXXXXXX)
trap 'rm -rf "$stage"' EXIT
app="$stage/Perth.app"
contents="$app/Contents"
exe="$contents/MacOS/Perth"
libs="$contents/Frameworks"
res="$contents/Resources"
notices="$res/Licenses"
plist="$contents/Info.plist"
mkdir -p "$contents/MacOS" "$libs" "$notices" "$res"/{data,src,portable,geo,landmarks,streets,references/materials,docs/images}
cp -X docs/images/{swan,foreshore-cruise}.jpg "$res/docs/images/"
cp -X build/perth "$exe"

# Mirror the relative paths read by the native renderer and driving world.
# The aerial film's WAV tracks and intermediate scene inputs are unused.
cp -X data/{geo.bin,ground.jpg,life.bin,sky.rgba16,wakes.txt} \
      data/tree{0..11}.{bin,inst} "$res/data/"
if [[ -s data/detail.bin ]]; then cp -X data/detail.bin "$res/data/"; fi
cp -X landmarks/footprints.json "$res/landmarks/"
cp -X src/{perth,street}.metal "$res/src/"
cp -X streets/*.gz streets/*.jpg streets/README.md streets/LICENSE-*.txt "$res/streets/"
cp -X portable/{drive.gz,minimap.jpg,credits.txt,CDLA-Permissive-2.0.txt} "$res/portable/"
python3 landmarks/upgrade.py data/landmarks.bin "$res/data/landmarks.bin"
cp -X references/materials/*.jpg "$res/references/materials/"
cp -X references/{*.jpg,photos.json,ATTRIBUTION.md} "$res/references/"
cp -X geo/{street.json.gz,street-cover.gz,perth-trees.json.gz,parking-bays.json,CDLA-Permissive-2.0.txt} "$res/geo/"
cp -X LICENSE CREDITS.md "$res/"
cat > "$notices/Third-party software.txt" <<'NOTICES'
Perth uses SDL and libjpeg-turbo supplied by Homebrew.
This software is based in part on the work of the Independent JPEG Group.
The accompanying files contain the library authors' notices and licences.
See ../CREDITS.md and ../portable/credits.txt for map and scene credits.
NOTICES

# Use the actual linked Homebrew kegs. The SDL2 compatibility build can also
# pull in SDL3. Resolve that dependency before signing either library.
dependencies() {
    otool -arch arm64 -L "$1" | sed -n $'s/^\t\\(.*\\) (compatibility version .*/\\1/p'
}
prefix='@executable_path/../Frameworks'
embed() {
    local image=$1 dep name origin target
    local changes=()
    if [[ "$image" != "$exe" ]]; then
        changes+=(-id "$prefix/${image##*/}")
    fi
    while IFS= read -r dep; do
        case "$dep" in
            /System/Library/*|/usr/lib/*) continue ;;
            /*/lib/libSDL[23]*.dylib|/*/lib/libturbojpeg.*.dylib) ;;
            *) fail "Unrecognized dependency of $image: $dep" ;;
        esac
        name=${dep##*/}
        origin=${dep%/lib/*}
        target="$libs/$name"
        # otool -L includes each dylib's own install name.
        if [[ "$image" == "$target" ]]; then continue; fi
        changes+=(-change "$dep" "$prefix/$name")
        if [[ -f "$target" ]]; then continue; fi
        cp -LX "$dep" "$target"
        chmod 755 "$target"
        case "$name" in
            libSDL*) cp -X "$origin/LICENSE.txt" "$notices/$name-LICENSE.txt" ;;
            libturbojpeg*)
                cp -X "$origin/LICENSE.md" "$notices/libjpeg-turbo-LICENSE.md"
                cp -X "$origin/share/doc/libjpeg-turbo/README.ijg" "$notices/"
                ;;
        esac
        embed "$target"
    done < <(dependencies "$image")
    codesign --remove-signature "$image"
    install_name_tool "${changes[@]}" "$image"
}
embed "$exe"
minos=$(otool -arch arm64 -l "$exe" | awk '$1=="minos" {print $2}')
[[ "$minos" =~ ^[0-9.]+$ ]] || fail "Could not determine minimum macOS version."
cat > "$plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleIdentifier</key><string>$identifier</string>
    <key>CFBundleName</key><string>Perth</string>
    <key>CFBundleDisplayName</key><string>Perth</string>
    <key>CFBundleExecutable</key><string>Perth</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
    <key>CFBundleVersion</key><string>1</string>
    <key>CFBundleShortVersionString</key><string>1.0.0</string>
    <key>LSMinimumSystemVersion</key><string>$minos</string>
    <key>NSHighResolutionCapable</key><true/>
    <key>NSPrincipalClass</key><string>NSApplication</string>
    <key>NSHumanReadableCopyright</key><string>© 2026 elcronos and contributors. Map data © OpenStreetMap contributors.</string>
</dict>
</plist>
PLIST
if [[ -s build/motor/DrivePerth.icns ]]; then
    cp -X build/motor/DrivePerth.icns "$res/"
    plutil -insert CFBundleIconFile -string DrivePerth.icns "$plist"
fi
plutil -lint "$plist"

# Accept only system paths and files physically present inside the app.
for image in "$exe" "$libs"/*.dylib; do
    lipo -verify_arch arm64 "$image"
    links=$(dependencies "$image")
    while IFS= read -r dep; do
        case "$dep" in
            /System/Library/*|/usr/lib/*) ;;
            "$prefix"/*) [[ -f "$libs/${dep##*/}" ]] || fail "Missing $dep" ;;
            *) fail "Unresolved dependency in $image: $dep" ;;
        esac
    done <<< "$links"
done
for lib in "$libs"/*.dylib; do
    codesign --sign - --timestamp=none "$lib"
done
codesign --sign - --timestamp=none "$app"
codesign --verify --deep --strict --verbose=2 "$app"

# Publish only after verification. Never remove sibling release artifacts.
if [[ -e "$output" ]]; then
    [[ $(plutil -extract CFBundleIdentifier raw "$output/Contents/Info.plist") == "$identifier" ]] ||
        fail "An unrelated app already exists at $output."
    mv "$output" "$stage/previous.app"
fi
if ! mv "$app" "$output"; then
    if [[ -d "$stage/previous.app" ]]; then mv "$stage/previous.app" "$output"; fi
    fail "Could not publish $output."
fi
echo "Packaged $output for arm64 macOS $minos or later (local ad-hoc signature)."
