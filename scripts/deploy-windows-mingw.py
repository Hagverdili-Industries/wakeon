#!/usr/bin/env python3
"""
Cross-platform Linux -> Windows bundler for Qt 6 / QML MinGW-w64 builds.

Packages wakeon.exe together with:
  - qt.conf
  - Required Qt 6 plugins (platforms, imageformats, iconengines, styles, tls, networkinformation)
  - Required Qt Quick / QML runtime modules
  - All transitive Qt & MinGW-w64 runtime DLLs resolved via PE import header inspection (objdump -p)
  - A ready-to-transfer WakeOn-Windows-x64.zip archive
"""

from __future__ import annotations

import argparse
import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile
import zlib
from collections import deque
from pathlib import Path

# Standard Windows 10/11 OS system DLLs that are guaranteed to be provided by Windows itself
WINDOWS_SYSTEM_DLLS = {
    "advapi32.dll",
    "authz.dll",
    "bcrypt.dll",
    "bcryptprimitives.dll",
    "cfgmgr32.dll",
    "comctl32.dll",
    "comdlg32.dll",
    "crypt32.dll",
    "d2d1.dll",
    "d3d11.dll",
    "d3d12.dll",
    "d3d9.dll",
    "dbghelp.dll",
    "dcomp.dll",
    "dhcpcsvc.dll",
    "dnsapi.dll",
    "dwmapi.dll",
    "dwrite.dll",
    "dxgi.dll",
    "gdi32.dll",
    "hid.dll",
    "imagehlp.dll",
    "imm32.dll",
    "iphlpapi.dll",
    "kernel32.dll",
    "mpr.dll",
    "msimg32.dll",
    "msvcrt.dll",
    "ncrypt.dll",
    "netapi32.dll",
    "normaliz.dll",
    "ntdll.dll",
    "ole32.dll",
    "oleaut32.dll",
    "opengl32.dll",
    "powrprof.dll",
    "propsys.dll",
    "psapi.dll",
    "rpcrt4.dll",
    "runtimeobject.dll",
    "secur32.dll",
    "setupapi.dll",
    "shcore.dll",
    "shell32.dll",
    "shlwapi.dll",
    "synchronization.dll",
    "ucrtbase.dll",
    "uiautomationcore.dll",
    "user32.dll",
    "userenv.dll",
    "uxtheme.dll",
    "version.dll",
    "winhttp.dll",
    "winmm.dll",
    "winspool.drv",
    "ws2_32.dll",
    "wtsapi32.dll",
}

PLUGIN_FILES = [
    ("platforms", ["qwindows.dll", "qdirect2d.dll", "qminimal.dll", "qoffscreen.dll"]),
    ("styles", ["qmodernwindowsstyle.dll"]),
    ("iconengines", ["qsvgicon.dll"]),
    ("imageformats", ["qsvg.dll", "qico.dll", "qjpeg.dll", "qgif.dll"]),
    ("tls", ["qschannelbackend.dll"]),
    ("networkinformation", ["qnetworklistmanager.dll"]),
]

QML_MODULES = [
    "QtCore",
    "QtQml",
    "QtQuick/Controls",
    "QtQuick/Dialogs",
    "QtQuick/Effects",
    "QtQuick/Layouts",
    "QtQuick/NativeStyle",
    "QtQuick/Shapes",
    "QtQuick/Templates",
    "QtQuick/VectorImage",
    "QtQuick/Window",
    "Qt/labs/folderlistmodel",
    "Qt/labs/platform",
    "Qt/labs/settings",
]

QML_SKIP_DIRS = {"designer", "tooling", "Particles", "Pdf", "Scene2D", "Scene3D", "Timeline", "VirtualKeyboard"}


def is_debug_or_symbol_file(path: Path) -> bool:
    name = path.name
    lower = name.lower()
    if lower.endswith((".debug", ".pdb", ".ilk", ".a", ".prl", ".metatypes.json")):
        return True
    # Distinguish MSVC-style debug foo*d.dll from real names like qdirect2d.dll / qschannelbackend.dll
    if lower.endswith("d.dll") and len(name) > 5:
        sibling_release = path.with_name(name[:-5] + ".dll")
        if sibling_release.exists():
            return True
    return False


def is_windows_system_dll(dll_name: str) -> bool:
    lower = dll_name.lower()
    if lower in WINDOWS_SYSTEM_DLLS:
        return True
    if lower.startswith(("api-ms-win-", "ext-ms-win-")):
        return True
    return False


def query_mingw_runtime_dirs(cxx_compiler: str) -> list[Path]:
    dirs: list[Path] = []
    for dll in ("libstdc++-6.dll", "libgcc_s_seh-1.dll", "libwinpthread-1.dll"):
        try:
            out = subprocess.check_output(
                [cxx_compiler, f"-print-file-name={dll}"],
                text=True,
                stderr=subprocess.DEVNULL,
            ).strip()
            p = Path(out)
            if p.is_absolute() and p.exists():
                if p.parent not in dirs:
                    dirs.append(p.parent)
        except Exception:
            pass

    try:
        search_out = subprocess.check_output(
            [cxx_compiler, "-print-search-dirs"],
            text=True,
            stderr=subprocess.DEVNULL,
        )
        for line in search_out.splitlines():
            if line.startswith("libraries:"):
                raw = line.split("=", 1)[-1]
                for entry in raw.split(":"):
                    ep = Path(entry)
                    if ep.is_dir() and ep not in dirs:
                        dirs.append(ep)
    except Exception:
        pass

    return dirs


def read_pe_imports(objdump_bin: str, binary_path: Path) -> list[str]:
    out = subprocess.check_output(
        [objdump_bin, "-p", str(binary_path)],
        text=True,
        stderr=subprocess.DEVNULL,
    )
    return re.findall(r"DLL Name:\s*(\S+)", out)


def copy_qml_tree(qt_qml_dir: Path, dest_qml_dir: Path) -> None:
    # Copy top-level QtQuick module root files (qmldir, qtquick2plugin.dll, plugins.qmltypes)
    qtquick_src = qt_qml_dir / "QtQuick"
    qtquick_dst = dest_qml_dir / "QtQuick"
    if qtquick_src.is_dir():
        qtquick_dst.mkdir(parents=True, exist_ok=True)
        for item in qtquick_src.iterdir():
            if item.is_file() and not is_debug_or_symbol_file(item):
                shutil.copy2(item, qtquick_dst / item.name)

    for rel_mod in QML_MODULES:
        src = qt_qml_dir / rel_mod
        if not src.is_dir():
            continue
        dst = dest_qml_dir / rel_mod
        for root, dirnames, filenames in os.walk(src):
            dirnames[:] = [d for d in dirnames if d not in QML_SKIP_DIRS]
            rel_root = Path(root).relative_to(src)
            target_dir = dst / rel_root
            target_dir.mkdir(parents=True, exist_ok=True)
            for fname in filenames:
                fpath = Path(root) / fname
                if is_debug_or_symbol_file(fpath):
                    continue
                shutil.copy2(fpath, target_dir / fname)


def main() -> int:
    parser = argparse.ArgumentParser(description="Bundle cross-compiled WakeOn for Windows x64")
    parser.add_argument("--exe", required=True, type=Path, help="Path to compiled wakeon.exe")
    parser.add_argument("--qt-dir", required=True, type=Path, help="Path to target Windows Qt prefix (mingw_64)")
    parser.add_argument("--cxx", required=True, help="MinGW-w64 C++ compiler executable")
    parser.add_argument("--objdump", required=True, help="MinGW-w64 objdump executable")
    parser.add_argument("--out-dir", required=True, type=Path, help="Destination portable bundle directory")
    parser.add_argument("--zip-out", type=Path, default=None, help="Optional output .zip archive path")
    parser.add_argument("--single-exe-out", type=Path, default=None, help="Optional single-file standalone .exe output path")
    parser.add_argument("--windres", default=None, help="Optional MinGW-w64 windres executable for single-exe icon/version info")
    parser.add_argument("--rc-file", type=Path, default=None, help="Optional Windows .rc resource file")
    args = parser.parse_args()

    if not args.exe.is_file():
        print(f"Error: executable not found: {args.exe}", file=sys.stderr)
        return 1

    qt_bin_dir = args.qt_dir / "bin"
    qt_plugins_dir = args.qt_dir / "plugins"
    qt_qml_dir = args.qt_dir / "qml"

    if not qt_bin_dir.is_dir():
        print(f"Error: Qt bin directory not found: {qt_bin_dir}", file=sys.stderr)
        return 1

    out_dir: Path = args.out_dir
    if out_dir.exists():
        shutil.rmtree(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    # 1. Copy main executable and write qt.conf
    shutil.copy2(args.exe, out_dir / "wakeon.exe")
    (out_dir / "qt.conf").write_text(
        "[Paths]\nPrefix = .\nPlugins = plugins\nQmlImports = qml\n",
        encoding="utf-8",
    )

    # 2. Copy Direct3D / software OpenGL helpers if shipped by Qt
    for optional_helper in ("d3dcompiler_47.dll", "opengl32sw.dll"):
        candidate = qt_bin_dir / optional_helper
        if candidate.is_file():
            shutil.copy2(candidate, out_dir / optional_helper)

    # 3. Copy Qt plugins
    for category, dll_names in PLUGIN_FILES:
        src_cat = qt_plugins_dir / category
        if not src_cat.is_dir():
            continue
        dst_cat = out_dir / "plugins" / category
        dst_cat.mkdir(parents=True, exist_ok=True)
        for dll_name in dll_names:
            src_dll = src_cat / dll_name
            if src_dll.is_file():
                shutil.copy2(src_dll, dst_cat / dll_name)

    # 4. Copy required Qt Quick / QML modules
    copy_qml_tree(qt_qml_dir, out_dir / "qml")

    # 5. Build case-insensitive DLL lookup index across MinGW compiler runtime & Qt bin
    # Note: MinGW compiler runtime dirs are indexed FIRST so if our compiler is newer than
    # Qt's build compiler (e.g., GCC 14 vs GCC 13), the newer backwards-compatible
    # libstdc++-6.dll / libgcc_s_seh-1.dll / libwinpthread-1.dll wins cleanly!
    mingw_dirs = query_mingw_runtime_dirs(args.cxx)
    search_dirs = mingw_dirs + [qt_bin_dir]

    dll_index: dict[str, Path] = {}
    for sdir in search_dirs:
        if not sdir.is_dir():
            continue
        for entry in sdir.iterdir():
            if entry.is_file() and entry.suffix.lower() == ".dll":
                key = entry.name.lower()
                if key not in dll_index:
                    dll_index[key] = entry

    # Also index any DLLs inside copied QML directories so intra-QML plugin dependencies resolve
    local_bundled_dlls: set[str] = set()
    queue: deque[Path] = deque()

    for path in out_dir.rglob("*"):
        if path.is_file() and path.suffix.lower() in (".exe", ".dll"):
            local_bundled_dlls.add(path.name.lower())
            queue.append(path)

    missing_dlls: set[str] = set()

    while queue:
        binary = queue.popleft()
        for imported in read_pe_imports(args.objdump, binary):
            key = imported.lower()
            if key in local_bundled_dlls or is_windows_system_dll(key):
                continue
            if key in dll_index:
                src_dll = dll_index[key]
                dst_dll = out_dir / src_dll.name
                shutil.copy2(src_dll, dst_dll)
                local_bundled_dlls.add(key)
                queue.append(dst_dll)
            else:
                missing_dlls.add(imported)

    if missing_dlls:
        print(
            f"ERROR: Unresolved non-system DLL imports: {', '.join(sorted(missing_dlls))}",
            file=sys.stderr,
        )
        return 2

    # 6. Create .zip archive if requested
    if args.zip_out:
        args.zip_out.parent.mkdir(parents=True, exist_ok=True)
        if args.zip_out.exists():
            args.zip_out.unlink()
        with zipfile.ZipFile(args.zip_out, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
            for item in sorted(out_dir.rglob("*")):
                if item.is_file():
                    arcname = Path("WakeOn-Windows-x64") / item.relative_to(out_dir)
                    zf.write(item, arcname.as_posix())

    exe_count = sum(1 for p in out_dir.rglob("*.exe"))
    dll_count = sum(1 for p in out_dir.rglob("*.dll"))
    print(f"Bundled Windows x64 package at: {out_dir}")
    print(f"  Executables: {exe_count}, Bundled DLLs/plugins: {dll_count}")
    if args.zip_out:
        size_mb = args.zip_out.stat().st_size / (1024 * 1024)
        print(f"  Portable ZIP: {args.zip_out} ({size_mb:.1f} MB)")

    # 7. Build single-file standalone WakeOn.exe if requested
    if args.single_exe_out:
        build_single_file_exe(
            bundle_dir=out_dir,
            output_exe=args.single_exe_out,
            cxx_compiler=args.cxx,
            objdump_bin=args.objdump,
            windres_bin=args.windres,
            rc_file=args.rc_file,
        )

    return 0


def build_single_file_exe(
    bundle_dir: Path,
    output_exe: Path,
    cxx_compiler: str,
    objdump_bin: str,
    windres_bin: str | None,
    rc_file: Path | None,
) -> None:
    stub_src = Path(__file__).resolve().parent / "single_exe_stub.cpp"
    if not stub_src.is_file():
        raise RuntimeError(f"Missing single-exe stub source: {stub_src}")

    files = sorted(p for p in bundle_dir.rglob("*") if p.is_file())
    pack_chunks: list[bytes] = [struct.pack("<I", len(files))]
    for fpath in files:
        rel_posix = fpath.relative_to(bundle_dir).as_posix().encode("utf-8")
        data = fpath.read_bytes()
        pack_chunks.append(struct.pack("<I", len(rel_posix)))
        pack_chunks.append(rel_posix)
        pack_chunks.append(struct.pack("<Q", len(data)))
        pack_chunks.append(data)

    raw_payload = b"".join(pack_chunks)
    compressed_payload = zlib.compress(raw_payload, level=9)
    build_hash = hashlib.sha256(compressed_payload).hexdigest()[:12].encode("ascii")

    trailer = struct.pack(
        "<QQ12s8s",
        len(raw_payload),
        len(compressed_payload),
        build_hash,
        b"WAKEON01",
    )

    with tempfile.TemporaryDirectory() as tmpdir:
        tmp = Path(tmpdir)
        stub_exe = tmp / "stub.exe"
        extra_objs: list[str] = []

        if windres_bin and rc_file and rc_file.is_file():
            rc_obj = tmp / "app_rc.o"
            subprocess.check_call([windres_bin, "-i", str(rc_file), "-o", str(rc_obj)])
            extra_objs.append(str(rc_obj))

        compile_cmd = [
            cxx_compiler,
            "-std=c++20",
            "-O2",
            "-s",
            "-static",
            "-municode",
            "-mwindows",
            str(stub_src),
            *extra_objs,
            "-o",
            str(stub_exe),
            "-lz",
            "-lshell32",
            "-luser32",
        ]
        subprocess.check_call(compile_cmd)

        # Verify the launcher stub has ZERO non-Windows-OS DLL dependencies
        for imp in read_pe_imports(objdump_bin, stub_exe):
            if not is_windows_system_dll(imp):
                raise RuntimeError(f"Single-exe stub unexpectedly depends on non-OS DLL: {imp}")

        output_exe.parent.mkdir(parents=True, exist_ok=True)
        with output_exe.open("wb") as out_f:
            out_f.write(stub_exe.read_bytes())
            out_f.write(compressed_payload)
            out_f.write(trailer)

    size_mb = output_exe.stat().st_size / (1024 * 1024)
    print(f"  Single-File EXE: {output_exe} ({size_mb:.1f} MB, self-contained)")


if __name__ == "__main__":
    raise SystemExit(main())
