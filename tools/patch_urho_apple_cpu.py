#!/usr/bin/env python3
"""Patch Urho3D 1.9.0 for Apple Silicon desktops.

Two independent problems, both limited to Apple ARM (Intel macOS untouched):

1. CPU count. The old build does not build LibCpuId for ARM, but macOS
   ProcessUtils.cpp still includes it. Apple exposes the counts via sysctl.

2. OpenGL headers. Urho3D 1.9.0 picks the graphics header by ARCHITECTURE, not
   by the CMake flag (Source/Urho3D/GraphicsAPI/OpenGL/OGLGraphicsImpl.h):

       #elif defined(__ANDROID__) || defined(__arm__) || defined(__aarch64__) ...
       #include <GLES2/gl2.h>     // <- every Apple Silicon Mac lands here
       #else
       #include <GLEW/glew.h>

   macOS has no GLES2 headers for desktop GL, so building on M1/M2/M3 failed
   with "fatal error: 'GLES2/gl2.h' file not found" even for a desktop OpenGL
   build. The fix is to keep __aarch64__ out of the GLES2 branch on Apple.
"""
from pathlib import Path
import sys


MARKER = "CHIKENGUN_APPLE_SILICON_CPU"
MAC_ARM = "defined(__APPLE__) && (defined(__arm64__) || defined(__aarch64__))"


GLES_MARKER = "CHIKENGUN_APPLE_OPENGL_HEADERS"
GLES_PATH = "Source/Urho3D/GraphicsAPI/OpenGL/OGLGraphicsImpl.h"
GLES_OLD = "#elif defined(__ANDROID__) || defined (__arm__) || defined(__aarch64__) || defined (__EMSCRIPTEN__)"
GLES_NEW = ("#elif defined(__ANDROID__) || defined (__arm__) || "
            "(defined(__aarch64__) && !defined(__APPLE__)) || defined (__EMSCRIPTEN__) // " + GLES_MARKER)


def apply_gles_patch(source):
    """Keep Apple ARM out of the GLES2 branch of OGLGraphicsImpl.h."""
    if GLES_MARKER in source:
        return source
    if GLES_OLD not in source:
        print("[Urho3D] OGLGraphicsImpl.h layout is not 1.9.0; OpenGL header patch skipped.")
        return source
    return source.replace(GLES_OLD, GLES_NEW, 1)


def apply_patch(source):
    if MARKER in source:
        return source

    include_guard = "#elif !defined(__linux__) && !defined(__EMSCRIPTEN__)"
    helper_guard = "#elif !defined(__EMSCRIPTEN__) && !defined(TVOS)"
    replacements = [
        (include_guard, include_guard + " && !(" + MAC_ARM + ") // " + MARKER),
        (helper_guard, helper_guard + " && !(" + MAC_ARM + ")"),
    ]
    for field, sysctl_name in (
        ("numPhysicalCores_", "hw.physicalcpu"),
        ("numLogicalCores_", "hw.logicalcpu"),
    ):
        original = (
            "#elif defined(__linux__)\n"
            "    struct CpuCoreCount data{};\n"
            "    GetCPUData(&data);\n"
            f"    return data.{field};"
        )
        replacement = (
            f"#elif {MAC_ARM}\n"
            "    int count = 1;\n"
            "    size_t length = sizeof(count);\n"
            f'    if (sysctlbyname("{sysctl_name}", &count, &length, nullptr, 0) != 0 || count < 1)\n'
            "        return 1;\n"
            "    return (unsigned)count;\n"
            + original
        )
        replacements.append((original, replacement))

    counts = [source.count(old) for old, _ in replacements]
    if not any(counts):
        # The user may have requested a different Urho version with another layout.
        print("[Urho3D] Source does not match the 1.9.0 Apple CPU patch; leaving it unchanged.")
        return source
    if any(count != 1 for count in counts):
        raise ValueError(f"Unexpected Urho3D ProcessUtils.cpp layout (match counts: {counts})")
    for old, new in replacements:
        source = source.replace(old, new, 1)
    return source


def main():
    if len(sys.argv) != 2:
        raise SystemExit("Usage: patch_urho_apple_cpu.py <Urho3D source root>")
    root = Path(sys.argv[1])
    path = root / "Source/Urho3D/Core/ProcessUtils.cpp"
    original = path.read_text(encoding="utf-8")
    patched = apply_patch(original)
    if patched != original:
        path.write_text(patched, encoding="utf-8")
        print("[Urho3D] Apple Silicon CPU detection patched using sysctl.")

    # Без этой правки на M1/M2/M3 сборка падает на GLES2/gl2.h (см. docstring).
    gles_path = root / GLES_PATH
    if gles_path.is_file():
        gles_original = gles_path.read_text(encoding="utf-8")
        gles_patched = apply_gles_patch(gles_original)
        if gles_patched != gles_original:
            gles_path.write_text(gles_patched, encoding="utf-8")
            print("[Urho3D] Apple Silicon OpenGL headers patched (GLEW instead of GLES2).")


if __name__ == "__main__":
    main()
