#!/usr/bin/env bash
# Builds the native Linux x86_64 WinterPostcards executable (SDL2 + OpenGL 4.5 Core),
# converts the 17 DXC SPIR-V shaders into GLSL 4.50, bundles shaders + textures into
# WinterPostcards-Linux-x86_64/, and packages WinterPostcards-Linux-x86_64.tar.gz.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT_DIR="${ROOT}/out/linux"
OBJ_DIR="${OUT_DIR}/obj"
STAGE_DIR="${OUT_DIR}/WinterPostcards-Linux-x86_64"
SPIRV_DIR="${WP_SPIRV_DIR:-${ROOT}/out/spirv}"
SPIRV_CROSS="${SPIRV_CROSS:-spirv-cross}"

mkdir -p "${OBJ_DIR}" "${STAGE_DIR}/shaders_gl" \
         "${STAGE_DIR}/textures/backdrops" "${STAGE_DIR}/textures/trees" "${STAGE_DIR}/textures/signs"

echo "=== 1. Translating 17 SPIR-V shaders -> GLSL 4.50 Core ==="
ENTRIES=(
    VS_Mesh PS_Mesh PS_DepthClip VS_Shadow VS_Sky PS_Sky VS_Snow PS_Snow VS_Part PS_Part
    VS_Full PS_Prefilter PS_Down PS_Up PS_Dof PS_Composite PS_Blend
)
for entry in "${ENTRIES[@]}"; do
    "${SPIRV_CROSS}" --version 450 --no-es --remove-unused-variables \
        --output "${STAGE_DIR}/shaders_gl/${entry}.glsl" \
        "${SPIRV_DIR}/${entry}.spv"
done
echo "Generated ${#ENTRIES[@]} GLSL 4.50 shaders in ${STAGE_DIR}/shaders_gl"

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
    src/linux/gpu_gl.cpp
    src/linux/renderer_gl.cpp
    src/linux/player_linux.cpp
)

SDL_CFLAGS="$(pkg-config --cflags sdl2)"
SDL_LIBS="$(pkg-config --libs sdl2)"

echo "=== 2. Compiling C++17 sources for Linux x86_64 ==="
NCPU="$(nproc 2>/dev/null || echo 4)"
OBJS=()
PIDS=()
for src in "${CPP_SRCS[@]}"; do
    base="$(basename "${src%.*}")"
    obj="${OBJ_DIR}/${base}.o"
    OBJS+=("${obj}")
    # shellcheck disable=SC2086
    g++ -std=c++17 -O2 -Wall -Wextra \
        -Wno-unknown-pragmas -Wno-unused-parameter -Wno-missing-field-initializers \
        -I"${ROOT}/src" ${SDL_CFLAGS} \
        -c "${ROOT}/${src}" -o "${obj}" &
    PIDS+=($!)
    if [ "${#PIDS[@]}" -ge "${NCPU}" ]; then
        wait "${PIDS[0]}"
        PIDS=("${PIDS[@]:1}")
    fi
done
for pid in "${PIDS[@]}"; do
    wait "${pid}"
done

echo "=== 3. Linking Linux x86_64 binary ==="
# shellcheck disable=SC2086
g++ -O2 "${OBJS[@]}" ${SDL_LIBS} -lGL -lpng -ljpeg -lpthread -ldl -o "${STAGE_DIR}/WinterPostcards"
chmod +x "${STAGE_DIR}/WinterPostcards"

echo "=== 4. Bundling textures & Linux README ==="
cp "${ROOT}"/textures/*.jpg "${STAGE_DIR}/textures/"
cp "${ROOT}"/textures/backdrops/*.jpg "${STAGE_DIR}/textures/backdrops/"
cp "${ROOT}"/textures/trees/*.jpg "${STAGE_DIR}/textures/trees/"
cp "${ROOT}"/textures/signs/*.png "${STAGE_DIR}/textures/signs/"
[ -f "${ROOT}/textures/icon.png" ] && cp "${ROOT}/textures/icon.png" "${STAGE_DIR}/icon.png"

cat > "${STAGE_DIR}/README-Linux.txt" <<'EOF'
Winter Postcards 2 — Linux (x86_64, OpenGL 4.5 + SDL2)
======================================================

Requirements:
  - OpenGL 4.5 capable GPU driver (Mesa / NVIDIA / AMD / Intel)
  - Runtime libraries: libsdl2-2.0-0, libgl1, libpng16-16, libjpeg8 (or distro equivalents)
    On Ubuntu/Debian: sudo apt install libsdl2-2.0-0 libgl1 libpng16-16 libjpeg-turbo8

Running:
  ./WinterPostcards            (windowed, 1280x600 resizable)
  ./WinterPostcards -f         (fullscreen)
  ./WinterPostcards --garage   (garage framing)
  ./WinterPostcards --miniature

Keys:
  S            Switch art style (Storybook 3D / Stop-Motion Miniature)
  Space / ->   Fade to next postcard
  N / PgDn     Cut to next postcard
  P            Pause / resume
  B / Y        Call polar bears / yeti
  1-9 / 0 / A  Set postcard hold time (10-90s / 60-120s / original)
  G            Toggle garage framing
  F / F11      Toggle fullscreen
  F12          Save screenshot to ~/Pictures/Winter Postcards 2/
  Esc          Exit
EOF

echo "=== 5. Packaging WinterPostcards-Linux-x86_64.tar.gz ==="
TAR_PATH="${OUT_DIR}/WinterPostcards-Linux-x86_64.tar.gz"
rm -f "${TAR_PATH}"
tar -czf "${TAR_PATH}" -C "${OUT_DIR}" "WinterPostcards-Linux-x86_64"
ls -lh "${TAR_PATH}"
sha256sum "${TAR_PATH}"
