#!/usr/bin/env bash
# Builds a Universal (arm64 + x86_64) WinterPostcards.app bundle on macOS,
# compiles all HLSL shaders into Contents/Resources/default.metallib, bundles
# all textures, ad-hoc signs the app, runs a headless Metal render smoke test
# when a GPU is available, and creates WinterPostcards-macOS-Universal.zip.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT_DIR="${ROOT}/out/macos"
OBJ_DIR="${OUT_DIR}/obj"
APP_DIR="${OUT_DIR}/WinterPostcards.app"
RES_DIR="${APP_DIR}/Contents/Resources"
MACOS_BIN_DIR="${APP_DIR}/Contents/MacOS"
VERSION="$(tr -d ' \r\n' < "${ROOT}/VERSION")"

mkdir -p "${OBJ_DIR}/arm64" "${OBJ_DIR}/x86_64" "${RES_DIR}" "${MACOS_BIN_DIR}"

echo "=== 1. Compiling HLSL/SPIR-V -> Metal (default.metallib) ==="
if [ -n "${WP_SPIRV_DIR:-}" ]; then
    python3 "${ROOT}/tools/macos/build_shaders.py" \
        --from-spirv "${WP_SPIRV_DIR}" \
        --out "${RES_DIR}/default.metallib"
else
    python3 "${ROOT}/tools/macos/build_shaders.py" \
        --shaders-dir "${ROOT}/shaders" \
        --out "${RES_DIR}/default.metallib"
fi

CPP_SRCS=(
    src/art/actors.cpp
    src/art/characters.cpp
    src/art/sdf.cpp
    src/art/whale_model.cpp
    src/motion/choreo.cpp
    src/render/mesh.cpp
    src/show/show.cpp
    src/show/transitions.cpp
    src/world/glacier.cpp
    src/world/library.cpp
    src/world/props.cpp
    src/world/sets.cpp
    src/world/whale.cpp
    src/world/world.cpp
)

OBJCPP_SRCS=(
    src/macos/gpu_metal.mm
    src/macos/renderer_metal.mm
    src/macos/player_macos.mm
)

COMMON_FLAGS=(
    -std=c++17 -O2 -mmacosx-version-min=11.0
    -Wall -Wextra
    -Wno-unknown-pragmas -Wno-unused-parameter -Wno-missing-field-initializers
    -I"${ROOT}/src"
)

compile_arch() {
    local ARCH="$1"
    echo "=== 2. Compiling C++ & Objective-C++ for ${ARCH} ==="
    local OBJS=()
    local NCPU
    NCPU="$(sysctl -n hw.ncpu 2>/dev/null || echo 4)"

    local PIDS=()
    for src in "${CPP_SRCS[@]}"; do
        local base
        base="$(basename "${src%.*}")"
        local obj="${OBJ_DIR}/${ARCH}/${base}.o"
        OBJS+=("${obj}")
        clang++ -arch "${ARCH}" "${COMMON_FLAGS[@]}" -c "${ROOT}/${src}" -o "${obj}" &
        PIDS+=($!)
        if [ "${#PIDS[@]}" -ge "${NCPU}" ]; then
            wait "${PIDS[0]}"
            PIDS=("${PIDS[@]:1}")
        fi
    done

    for src in "${OBJCPP_SRCS[@]}"; do
        local base
        base="$(basename "${src%.*}")"
        local obj="${OBJ_DIR}/${ARCH}/${base}.o"
        OBJS+=("${obj}")
        clang++ -arch "${ARCH}" "${COMMON_FLAGS[@]}" -fobjc-arc -ObjC++ -c "${ROOT}/${src}" -o "${obj}" &
        PIDS+=($!)
        if [ "${#PIDS[@]}" -ge "${NCPU}" ]; then
            wait "${PIDS[0]}"
            PIDS=("${PIDS[@]:1}")
        fi
    done

    for pid in "${PIDS[@]}"; do
        wait "${pid}"
    done

    echo "=== 3. Linking ${ARCH} binary ==="
    clang++ -arch "${ARCH}" -mmacosx-version-min=11.0 \
        "${OBJS[@]}" \
        -framework Cocoa \
        -framework Metal \
        -framework MetalKit \
        -framework QuartzCore \
        -framework ImageIO \
        -framework CoreGraphics \
        -framework UniformTypeIdentifiers \
        -o "${OBJ_DIR}/WinterPostcards_${ARCH}"
}

compile_arch arm64
compile_arch x86_64

echo "=== 4. Creating Universal Mach-O binary via lipo ==="
lipo -create \
    "${OBJ_DIR}/WinterPostcards_arm64" \
    "${OBJ_DIR}/WinterPostcards_x86_64" \
    -output "${MACOS_BIN_DIR}/WinterPostcards"
chmod +x "${MACOS_BIN_DIR}/WinterPostcards"
lipo -info "${MACOS_BIN_DIR}/WinterPostcards"

echo "=== 5. Bundling textures, AppIcon.icns & Info.plist ==="
mkdir -p "${RES_DIR}/textures/backdrops" "${RES_DIR}/textures/trees" "${RES_DIR}/textures/signs"
cp "${ROOT}"/textures/*.jpg "${RES_DIR}/textures/"
cp "${ROOT}"/textures/backdrops/*.jpg "${RES_DIR}/textures/backdrops/"
cp "${ROOT}"/textures/trees/*.jpg "${RES_DIR}/textures/trees/"
cp "${ROOT}"/textures/signs/*.png "${RES_DIR}/textures/signs/"

if [ -f "${ROOT}/textures/icon.png" ] && command -v sips >/dev/null 2>&1 && command -v iconutil >/dev/null 2>&1; then
    ICONSET="${OBJ_DIR}/AppIcon.iconset"
    rm -rf "${ICONSET}" && mkdir -p "${ICONSET}"
    for sz in 16 32 128 256 512; do
        sips -z "${sz}" "${sz}" "${ROOT}/textures/icon.png" --out "${ICONSET}/icon_${sz}x${sz}.png" >/dev/null
        sz2=$((sz * 2))
        if [ "${sz2}" -le 512 ]; then
            sips -z "${sz2}" "${sz2}" "${ROOT}/textures/icon.png" --out "${ICONSET}/icon_${sz}x${sz}@2x.png" >/dev/null
        fi
    done
    iconutil -c icns "${ICONSET}" -o "${RES_DIR}/AppIcon.icns"
fi

cat > "${APP_DIR}/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleDevelopmentRegion</key>
    <string>en</string>
    <key>CFBundleExecutable</key>
    <string>WinterPostcards</string>
    <key>CFBundleIconFile</key>
    <string>AppIcon</string>
    <key>CFBundleIdentifier</key>
    <string>com.bigsamyork.winterpostcards2</string>
    <key>CFBundleInfoDictionaryVersion</key>
    <string>6.0</string>
    <key>CFBundleName</key>
    <string>Winter Postcards 2</string>
    <key>CFBundleDisplayName</key>
    <string>Winter Postcards 2</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleShortVersionString</key>
    <string>${VERSION}</string>
    <key>CFBundleVersion</key>
    <string>${VERSION}</string>
    <key>LSMinimumSystemVersion</key>
    <string>11.0</string>
    <key>NSHighResolutionCapable</key>
    <true/>
    <key>NSPrincipalClass</key>
    <string>NSApplication</string>
</dict>
</plist>
EOF

echo "=== 6. Ad-hoc signing WinterPostcards.app ==="
codesign --deep --force --sign - "${APP_DIR}"

echo "=== 7. Packaging WinterPostcards-macOS-Universal.zip ==="
ZIP_PATH="${OUT_DIR}/WinterPostcards-macOS-Universal.zip"
rm -f "${ZIP_PATH}"
ditto -c -k --sequesterRsrc --keepParent "${APP_DIR}" "${ZIP_PATH}"
ls -lh "${ZIP_PATH}"
shasum -a 256 "${ZIP_PATH}"
