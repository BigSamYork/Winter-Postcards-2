#!/usr/bin/env python3
"""Cross-compiles Winter Postcards 2 HLSL shaders (shaders/scene.hlsl & shaders/post.hlsl)
into a single macOS Metal shader library (default.metallib) via:
    dxc (-spirv -HV 2018) -> spirv-cross (--msl --msl-version 20300) -> xcrun metal -> xcrun metallib.

Explicit [[vk::location(N)]] decorations are injected into a temporary copy of scene.hlsl
so VS_Mesh and VS_Shadow share identical vertex attribute indices 0..9 even when VS_Shadow
does not read colour/tint, while leaving Windows shaders/scene.hlsl completely untouched.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile

SCENE_ENTRIES = [
    ("VS_Mesh",      "vs_6_0", "vert"),
    ("PS_Mesh",      "ps_6_0", "frag"),
    ("PS_DepthClip", "ps_6_0", "frag"),
    ("VS_Shadow",    "vs_6_0", "vert"),
    ("VS_Sky",       "vs_6_0", "vert"),
    ("PS_Sky",       "ps_6_0", "frag"),
    ("VS_Snow",      "vs_6_0", "vert"),
    ("PS_Snow",      "ps_6_0", "frag"),
    ("VS_Part",      "vs_6_0", "vert"),
    ("PS_Part",      "ps_6_0", "frag"),
]

POST_ENTRIES = [
    ("VS_Full",      "vs_6_0", "vert"),
    ("PS_Prefilter", "ps_6_0", "frag"),
    ("PS_Down",      "ps_6_0", "frag"),
    ("PS_Up",        "ps_6_0", "frag"),
    ("PS_Dof",       "ps_6_0", "frag"),
    ("PS_Composite", "ps_6_0", "frag"),
    ("PS_Blend",     "ps_6_0", "frag"),
]


def patch_scene_hlsl_locations(src: str) -> str:
    """Injects explicit [[vk::location(N)]] attributes onto VSIn and PartIn for SPIR-V stability."""
    vsin_old = (
        "struct VSIn {\n"
        "    float3 pos : POSITION; float3 nrm : NORMAL; float4 col : COLOR; uint4 bi : BLENDINDICES; float4 bw : BLENDWEIGHT;\n"
        "    float4 r0 : INST0; float4 r1 : INST1; float4 r2 : INST2; float4 tint : INST3; float4 mat : INST4;\n"
        "};"
    )
    vsin_new = (
        "struct VSIn {\n"
        "    [[vk::location(0)]] float3 pos : POSITION;\n"
        "    [[vk::location(1)]] float3 nrm : NORMAL;\n"
        "    [[vk::location(2)]] float4 col : COLOR;\n"
        "    [[vk::location(3)]] uint4 bi : BLENDINDICES;\n"
        "    [[vk::location(4)]] float4 bw : BLENDWEIGHT;\n"
        "    [[vk::location(5)]] float4 r0 : INST0;\n"
        "    [[vk::location(6)]] float4 r1 : INST1;\n"
        "    [[vk::location(7)]] float4 r2 : INST2;\n"
        "    [[vk::location(8)]] float4 tint : INST3;\n"
        "    [[vk::location(9)]] float4 mat : INST4;\n"
        "};"
    )
    part_old = "struct PartIn { float4 posSize : PPOS; float4 col : PCOL; float4 kind : PKIND; };"
    part_new = (
        "struct PartIn {\n"
        "    [[vk::location(0)]] float4 posSize : PPOS;\n"
        "    [[vk::location(1)]] float4 col : PCOL;\n"
        "    [[vk::location(2)]] float4 kind : PKIND;\n"
        "};"
    )
    norm = src.replace("\r\n", "\n")
    if vsin_old not in norm:
        raise RuntimeError("Could not locate struct VSIn in shaders/scene.hlsl")
    if part_old not in norm:
        raise RuntimeError("Could not locate struct PartIn in shaders/scene.hlsl")
    norm = norm.replace(vsin_old, vsin_new, 1).replace(part_old, part_new, 1)
    return norm


def run(cmd, **kw):
    print("+", " ".join(cmd), flush=True)
    res = subprocess.run(cmd, **kw)
    if res.returncode != 0:
        raise RuntimeError(f"Command failed ({res.returncode}): {' '.join(cmd)}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--shaders-dir", default="")
    ap.add_argument("--from-spirv", default="", help="Directory of prebuilt .spv files (skips dxc)")
    ap.add_argument("--out", required=True, help="Output default.metallib path (or directory for --spirv-only)")
    ap.add_argument("--dxc", default=shutil.which("dxc") or "dxc")
    ap.add_argument("--spirv-cross", default=shutil.which("spirv-cross") or "spirv-cross")
    ap.add_argument("--spirv-only", action="store_true", help="Only emit SPIR-V .spv files into --out directory")
    args = ap.parse_args()

    with tempfile.TemporaryDirectory(prefix="wp_shaders_") as tmp:
        all_entries = [(e, p, s, "scene") for (e, p, s) in SCENE_ENTRIES] + [
            (e, p, s, "post") for (e, p, s) in POST_ENTRIES
        ]

        spv_dir = args.from_spirv
        if not spv_dir:
            if not args.shaders_dir:
                raise RuntimeError("Either --shaders-dir or --from-spirv must be specified")
            with open(os.path.join(args.shaders_dir, "scene.hlsl"), "r", encoding="utf-8") as f:
                scene_patched = patch_scene_hlsl_locations(f.read())
            scene_path = os.path.join(tmp, "scene.hlsl")
            with open(scene_path, "w", encoding="utf-8") as f:
                f.write(scene_patched)
            post_path = os.path.join(args.shaders_dir, "post.hlsl")

            spv_dir = args.out if args.spirv_only else os.path.join(tmp, "spv")
            os.makedirs(spv_dir, exist_ok=True)
            for entry, profile, _, src_kind in all_entries:
                hlsl = scene_path if src_kind == "scene" else post_path
                spv = os.path.join(spv_dir, f"{entry}.spv")
                # Compile HLSL -> SPIR-V with disjoint Vulkan Set 0 bindings:
                # b0 -> 0 (buffer 0), t0..t8 -> 1..9 (buffer 1 / texture 1..9), s0..s2 -> 10..12 (sampler 10..12)
                run([
                    args.dxc, "-spirv", "-fspv-target-env=vulkan1.2", "-HV", "2018",
                    "-E", entry, "-T", profile,
                    "-fvk-b-shift", "0", "0",
                    "-fvk-t-shift", "1", "0",
                    "-fvk-s-shift", "10", "0",
                    "-Fo", spv, hlsl
                ])
            if args.spirv_only:
                print(f"Built {len(all_entries)} SPIR-V shaders in {spv_dir}")
                return

        air_files = []
        for entry, _, stage, _ in all_entries:
            spv = os.path.join(spv_dir, f"{entry}.spv")
            msl = os.path.join(tmp, f"{entry}.metal")
            air = os.path.join(tmp, f"{entry}.air")

            # Translate SPIR-V -> Metal Shading Language 2.3 keeping exact binding slots and entry name.
            run([
                args.spirv_cross, "--msl", "--msl-version", "20300",
                "--msl-decoration-binding",
                "--rename-entry-point", entry, entry, stage,
                "--output", msl, spv
            ])

            # Compile MSL -> Metal AIR
            run(["xcrun", "-sdk", "macosx", "metal", "-std=macos-metal2.3", "-O2", "-c", msl, "-o", air])
            air_files.append(air)

        os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
        run(["xcrun", "-sdk", "macosx", "metallib", *air_files, "-o", args.out])
        print(f"Built Metal shader library: {args.out} ({os.path.getsize(args.out):,} bytes)")


if __name__ == "__main__":
    main()
