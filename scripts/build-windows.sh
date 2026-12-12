#!/usr/bin/env bash
# ==============================================================================
# Cross-compile WakeOn for 64-bit Windows ON Linux (using MinGW-w64 + Qt 6)
# and assemble BOTH:
#   1. dist/WakeOn.exe                 (Single-file standalone Windows .exe!)
#   2. dist/WakeOn-Windows-x64.zip     (Unpacked portable folder archive)
#
# Usage:
#   ./scripts/build-windows.sh               # Build & package Windows .exe + .zip
#   ./scripts/build-windows.sh --install-deps # Also apt-install MinGW-w64 tools (Debian/Ubuntu)
# ==============================================================================
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

QT_VERSION="${QT_VERSION:-6.8.2}"
QT_CACHE_DIR="${QT_CACHE_DIR:-${ROOT_DIR}/.qt-mingw}"
BUILD_DIR="${BUILD_DIR:-${ROOT_DIR}/build-win-mingw}"
DIST_DIR="${DIST_DIR:-${ROOT_DIR}/dist}"
BUNDLE_DIR="${DIST_DIR}/WakeOn-Windows-x64"
ZIP_FILE="${DIST_DIR}/WakeOn-Windows-x64.zip"
SINGLE_EXE="${DIST_DIR}/WakeOn.exe"

INSTALL_DEPS=0
for arg in "$@"; do
    case "$arg" in
        --install-deps)
            INSTALL_DEPS=1
            ;;
        -h|--help)
            sed -n '2,12p' "$0"
            exit 0
            ;;
        *)
            echo "Unknown option: $arg" >&2
            exit 1
            ;;
    esac
done

if [[ "$INSTALL_DEPS" -eq 1 ]]; then
    if command -v apt-get >/dev/null 2>&1; then
        echo "==> Installing Linux cross-compilation prerequisites via apt-get..."
        sudo apt-get update
        sudo DEBIAN_FRONTEND=noninteractive apt-get install -y \
            cmake ninja-build python3 python3-venv python3-pip 7zip zip \
            g++-mingw-w64-x86-64-posix gcc-mingw-w64-x86-64-posix binutils-mingw-w64-x86-64 \
            libz-mingw-w64-dev \
            libgl1 libxkbcommon0 libdbus-1-3 libfontconfig1 libglib2.0-0
    else
        echo "Error: --install-deps currently automates apt-get (Debian/Ubuntu)." >&2
        echo "Please install: cmake ninja python3 mingw-w64 (x86_64 posix) mingw64-zlib 7zip" >&2
        exit 1
    fi
fi

# 1. Detect MinGW-w64 toolchain matching Qt 6 win64_mingw ABI (x86_64-w64-mingw32 POSIX + SEH)
if command -v x86_64-w64-mingw32-g++-posix >/dev/null 2>&1 || command -v x86_64-w64-mingw32-g++ >/dev/null 2>&1; then
    MINGW_TRIPLET="x86_64-w64-mingw32"
    MINGW_CXX="$(command -v x86_64-w64-mingw32-g++-posix || command -v x86_64-w64-mingw32-g++)"
elif command -v x86_64-w64-mingw32ucrt-g++ >/dev/null 2>&1; then
    MINGW_TRIPLET="x86_64-w64-mingw32ucrt"
    MINGW_CXX="$(command -v x86_64-w64-mingw32ucrt-g++-posix || command -v x86_64-w64-mingw32ucrt-g++)"
else
    echo "Error: MinGW-w64 C++ cross-compiler not found." >&2
    echo "On Debian/Ubuntu, run:  ./scripts/build-windows.sh --install-deps" >&2
    echo "On Fedora, run:         sudo dnf install mingw64-gcc-c++ mingw64-zlib-static cmake ninja-build python3 p7zip" >&2
    echo "On Arch Linux, run:     sudo pacman -S mingw-w64-gcc cmake ninja python p7zip" >&2
    exit 1
fi

MINGW_OBJDUMP="$(command -v "${MINGW_TRIPLET}-objdump")"
MINGW_WINDRES="$(command -v "${MINGW_TRIPLET}-windres")"
MINGW_STRIP="$(command -v "${MINGW_TRIPLET}-strip" || true)"

echo "==> Using MinGW-w64 toolchain: ${MINGW_CXX} (${MINGW_TRIPLET})"

# 2. Download prebuilt Qt 6 Windows MinGW-w64 SDK via aqtinstall (cached in .qt-mingw/)
mkdir -p "${QT_CACHE_DIR}"
VENV_DIR="${QT_CACHE_DIR}/.venv"

ensure_aqt() {
    if [[ ! -x "${VENV_DIR}/bin/aqt" ]]; then
        echo "==> Creating local Python venv for aqtinstall in ${VENV_DIR}..."
        python3 -m venv "${VENV_DIR}"
        "${VENV_DIR}/bin/pip" install --quiet --upgrade pip aqtinstall
    fi
}

WIN_QT_DIR="${QT_CACHE_DIR}/${QT_VERSION}/mingw_64"
if [[ ! -f "${WIN_QT_DIR}/lib/cmake/Qt6/Qt6Config.cmake" ]]; then
    ensure_aqt
    echo "==> Downloading official Qt ${QT_VERSION} Windows MinGW-w64 SDK (cached for future builds)..."
    (cd "${QT_CACHE_DIR}" && "${VENV_DIR}/bin/aqt" install-qt -O "${QT_CACHE_DIR}" windows desktop "${QT_VERSION}" win64_mingw)
fi

# 3. Locate matching Linux host Qt tools (moc, rcc, qmlcachegen)
HOST_QT_PATH=""
HOST_QT_CMAKE_DIR=""

if command -v qmake6 >/dev/null 2>&1; then
    SYS_QT_VER="$(qmake6 -query QT_VERSION 2>/dev/null || true)"
    SYS_HOST_PREFIX="$(qmake6 -query QT_HOST_PREFIX 2>/dev/null || true)"
    SYS_HOST_LIBS="$(qmake6 -query QT_HOST_LIBS 2>/dev/null || true)"
    if [[ "${SYS_QT_VER}" == "${QT_VERSION}" && -d "${SYS_HOST_LIBS}/cmake/Qt6CoreTools" ]]; then
        HOST_QT_PATH="${SYS_HOST_PREFIX}"
        HOST_QT_CMAKE_DIR="${SYS_HOST_LIBS}/cmake"
        echo "==> Using matching system Linux Qt ${SYS_QT_VER} host tools (${HOST_QT_PATH})"
    fi
fi

if [[ -z "${HOST_QT_PATH}" ]]; then
    LINUX_AQT_DIR="${QT_CACHE_DIR}/${QT_VERSION}/gcc_64"
    if [[ ! -f "${LINUX_AQT_DIR}/lib/cmake/Qt6CoreTools/Qt6CoreToolsConfig.cmake" ]]; then
        ensure_aqt
        echo "==> System Qt does not match ${QT_VERSION}; downloading matching Linux host Qt ${QT_VERSION}..."
        (cd "${QT_CACHE_DIR}" && "${VENV_DIR}/bin/aqt" install-qt -O "${QT_CACHE_DIR}" linux desktop "${QT_VERSION}" linux_gcc_64)
    fi
    HOST_QT_PATH="${LINUX_AQT_DIR}"
    HOST_QT_CMAKE_DIR="${LINUX_AQT_DIR}/lib/cmake"
    echo "==> Using cached Linux host Qt ${QT_VERSION} (${HOST_QT_PATH})"
fi

# 4. Configure & Cross-Compile Release wakeon.exe (reset build dir if compiler changed)
if [[ -f "${BUILD_DIR}/CMakeCache.txt" ]] && ! grep -Fq "${MINGW_CXX}" "${BUILD_DIR}/CMakeCache.txt"; then
    rm -rf "${BUILD_DIR}"
fi

echo "==> Configuring CMake Windows x64 cross-build..."
cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="${ROOT_DIR}/cmake/toolchain-mingw64.cmake" \
    -DMINGW_TRIPLET="${MINGW_TRIPLET}" \
    -DCMAKE_PREFIX_PATH="${WIN_QT_DIR}" \
    -DQT_HOST_PATH="${HOST_QT_PATH}" \
    -DQT_HOST_PATH_CMAKE_DIR="${HOST_QT_CMAKE_DIR}" \
    -DWAKEON_BUILD_TESTS=OFF

echo "==> Building wakeon.exe..."
cmake --build "${BUILD_DIR}" --parallel

EXE_PATH="${BUILD_DIR}/wakeon.exe"
if [[ -n "${MINGW_STRIP}" && -x "${MINGW_STRIP}" ]]; then
    "${MINGW_STRIP}" --strip-unneeded "${EXE_PATH}"
fi

# 5. Bundle standalone folder, .zip, AND single-file portable WakeOn.exe
echo "==> Assembling Windows x64 single-file EXE & portable ZIP..."
python3 "${SCRIPT_DIR}/deploy-windows-mingw.py" \
    --exe "${EXE_PATH}" \
    --qt-dir "${WIN_QT_DIR}" \
    --cxx "${MINGW_CXX}" \
    --objdump "${MINGW_OBJDUMP}" \
    --windres "${MINGW_WINDRES}" \
    --rc-file "${ROOT_DIR}/resources/app.rc" \
    --out-dir "${BUNDLE_DIR}" \
    --zip-out "${ZIP_FILE}" \
    --single-exe-out "${SINGLE_EXE}"

echo ""
echo "=================================================================="
echo " Windows x64 cross-build complete!"
echo "   Single-File EXE : ${SINGLE_EXE}"
echo "   Portable ZIP    : ${ZIP_FILE}"
echo "   Unpacked Folder : ${BUNDLE_DIR}"
echo ""
echo " Copy dist/WakeOn.exe to any Windows 10/11 PC and double-click it!"
echo "=================================================================="
