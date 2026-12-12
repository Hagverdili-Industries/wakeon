// Single-file portable Windows x64 launcher stub for WakeOn.
// Compiled on Linux via MinGW-w64 (-O2 -static -municode -mwindows ... -lz).
// Has zero non-OS DLL dependencies, supports full UTF-16 Windows paths, streams
// decompression in <1 MB RAM, caches by content hash under %LOCALAPPDATA%\WakeOn,
// and launches wakeon.exe instantaneously on subsequent runs.

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <zlib.h>

#include <cstdint>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

namespace {

#pragma pack(push, 1)
struct PayloadTrailer {
    uint64_t uncompressedSize;
    uint64_t compressedSize;
    char buildHash[12];
    char magic[8]; // "WAKEON01"
};
#pragma pack(pop)

static_assert(sizeof(PayloadTrailer) == 36, "Unexpected trailer size");

void showError(const wchar_t *msg)
{
    MessageBoxW(nullptr, msg, L"WakeOn Launcher Error", MB_OK | MB_ICONERROR);
}

bool fileExists(const std::wstring &path)
{
    const DWORD attr = GetFileAttributesW(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool dirExists(const std::wstring &path)
{
    const DWORD attr = GetFileAttributesW(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring utf8ToWide(const char *data, size_t len)
{
    if (len == 0) {
        return {};
    }
    const int needed = MultiByteToWideChar(CP_UTF8, 0, data, static_cast<int>(len), nullptr, 0);
    if (needed <= 0) {
        return {};
    }
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, data, static_cast<int>(len), out.data(), needed);
    return out;
}

bool ensureDirectories(const std::wstring &dirPath)
{
    if (dirPath.empty() || dirExists(dirPath)) {
        return true;
    }
    for (size_t i = 0; i < dirPath.size(); ++i) {
        if (dirPath[i] == L'\\' || dirPath[i] == L'/') {
            if (i > 0 && dirPath[i - 1] != L':') {
                const std::wstring sub = dirPath.substr(0, i);
                if (!dirExists(sub)) {
                    CreateDirectoryW(sub.c_str(), nullptr);
                }
            }
        }
    }
    if (!dirExists(dirPath)) {
        if (!CreateDirectoryW(dirPath.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
            return false;
        }
    }
    return true;
}

void removeDirectoryRecursive(const std::wstring &dirPath)
{
    const std::wstring pattern = dirPath + L"\\*";
    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (std::wcscmp(fd.cFileName, L".") == 0 || std::wcscmp(fd.cFileName, L"..") == 0) {
                continue;
            }
            const std::wstring child = dirPath + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                removeDirectoryRecursive(child);
            } else {
                SetFileAttributesW(child.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(child.c_str());
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }
    RemoveDirectoryW(dirPath.c_str());
}

void cleanupStaleRuntimes(const std::wstring &baseDir, const std::wstring &activeDirName)
{
    const std::wstring pattern = baseDir + L"\\runtime-*";
    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            && activeDirName != fd.cFileName) {
            removeDirectoryRecursive(baseDir + L"\\" + fd.cFileName);
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
}

// Streaming zlib reader over a bounded region of a Win32 file handle
class ZlibStreamReader {
public:
    ZlibStreamReader(HANDLE file, uint64_t compressedBytes)
        : m_file(file)
        , m_remainingIn(compressedBytes)
    {
        std::memset(&m_zs, 0, sizeof(m_zs));
        m_ok = (inflateInit(&m_zs) == Z_OK);
        m_inBuf.resize(128 * 1024);
    }

    ~ZlibStreamReader()
    {
        if (m_ok) {
            inflateEnd(&m_zs);
        }
    }

    bool readExact(void *dest, size_t count)
    {
        if (!m_ok) {
            return false;
        }
        auto *outPtr = static_cast<unsigned char *>(dest);
        size_t left = count;

        while (left > 0) {
            if (m_zs.avail_in == 0 && m_remainingIn > 0) {
                const DWORD toRead = static_cast<DWORD>(
                    m_remainingIn < m_inBuf.size() ? m_remainingIn : m_inBuf.size());
                DWORD got = 0;
                if (!ReadFile(m_file, m_inBuf.data(), toRead, &got, nullptr) || got == 0) {
                    return false;
                }
                m_remainingIn -= got;
                m_zs.next_in = m_inBuf.data();
                m_zs.avail_in = got;
            }

            m_zs.next_out = outPtr;
            m_zs.avail_out = static_cast<uInt>(left > 0x40000000u ? 0x40000000u : left);
            const uInt beforeOut = m_zs.avail_out;

            const int ret = inflate(&m_zs, Z_NO_FLUSH);
            const size_t produced = beforeOut - m_zs.avail_out;
            outPtr += produced;
            left -= produced;

            if (ret == Z_STREAM_END) {
                if (left > 0) {
                    return false;
                }
                break;
            }
            if (ret != Z_OK) {
                return false;
            }
            if (produced == 0 && m_zs.avail_in == 0 && m_remainingIn == 0) {
                return false;
            }
        }
        return true;
    }

private:
    HANDLE m_file = INVALID_HANDLE_VALUE;
    uint64_t m_remainingIn = 0;
    z_stream m_zs{};
    std::vector<unsigned char> m_inBuf;
    bool m_ok = false;
};

bool extractPayload(HANDLE hSelf, uint64_t offset, uint64_t compressedSize, const std::wstring &destDir)
{
    LARGE_INTEGER pos{};
    pos.QuadPart = static_cast<LONGLONG>(offset);
    if (!SetFilePointerEx(hSelf, pos, nullptr, FILE_BEGIN)) {
        return false;
    }

    ZlibStreamReader reader(hSelf, compressedSize);
    uint32_t fileCount = 0;
    if (!reader.readExact(&fileCount, sizeof(fileCount))) {
        return false;
    }

    std::vector<unsigned char> copyBuf(128 * 1024);

    for (uint32_t i = 0; i < fileCount; ++i) {
        uint32_t pathLen = 0;
        if (!reader.readExact(&pathLen, sizeof(pathLen)) || pathLen == 0 || pathLen > 4096) {
            return false;
        }
        std::string relUtf8(pathLen, '\0');
        if (!reader.readExact(relUtf8.data(), pathLen)) {
            return false;
        }
        for (char &c : relUtf8) {
            if (c == '/') {
                c = '\\';
            }
        }
        // Guard against path traversal
        if (relUtf8.find("..") != std::string::npos) {
            return false;
        }

        uint64_t fileSize = 0;
        if (!reader.readExact(&fileSize, sizeof(fileSize))) {
            return false;
        }

        const std::wstring relWide = utf8ToWide(relUtf8.data(), relUtf8.size());
        const std::wstring fullPath = destDir + L"\\" + relWide;
        const size_t slashPos = fullPath.find_last_of(L"\\/");
        if (slashPos != std::wstring::npos) {
            if (!ensureDirectories(fullPath.substr(0, slashPos))) {
                return false;
            }
        }

        HANDLE hOut = CreateFileW(fullPath.c_str(),
                                  GENERIC_WRITE,
                                  0,
                                  nullptr,
                                  CREATE_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL,
                                  nullptr);
        if (hOut == INVALID_HANDLE_VALUE) {
            return false;
        }

        uint64_t remaining = fileSize;
        while (remaining > 0) {
            const size_t chunk = static_cast<size_t>(
                remaining < copyBuf.size() ? remaining : copyBuf.size());
            if (!reader.readExact(copyBuf.data(), chunk)) {
                CloseHandle(hOut);
                return false;
            }
            DWORD written = 0;
            if (!WriteFile(hOut, copyBuf.data(), static_cast<DWORD>(chunk), &written, nullptr)
                || written != chunk) {
                CloseHandle(hOut);
                return false;
            }
            remaining -= chunk;
        }
        CloseHandle(hOut);
    }

    // Write sentinel file indicating atomic completion
    const std::wstring readyFile = destDir + L"\\.ready";
    HANDLE hReady = CreateFileW(readyFile.c_str(),
                                GENERIC_WRITE,
                                0,
                                nullptr,
                                CREATE_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL,
                                nullptr);
    if (hReady == INVALID_HANDLE_VALUE) {
        return false;
    }
    CloseHandle(hReady);
    return true;
}

std::wstring getCacheRootDir()
{
    wchar_t buf[MAX_PATH * 2]{};
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH * 2);
    if (n > 0 && n < MAX_PATH * 2) {
        return std::wstring(buf, n) + L"\\WakeOn";
    }
    n = GetTempPathW(MAX_PATH * 2, buf);
    if (n > 0 && n < MAX_PATH * 2) {
        std::wstring tmp(buf, n);
        if (!tmp.empty() && (tmp.back() == L'\\' || tmp.back() == L'/')) {
            tmp.pop_back();
        }
        return tmp + L"\\WakeOn";
    }
    return L".\\WakeOn-Cache";
}

bool launchTarget(const std::wstring &targetExe)
{
    std::wstring cmdLine = L"\"" + targetExe + L"\"";

    // Forward any command-line arguments passed to WakeOn.exe
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        for (int i = 1; i < argc; ++i) {
            cmdLine += L" \"";
            cmdLine += argv[i];
            cmdLine += L"\"";
        }
        LocalFree(argv);
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};

    std::vector<wchar_t> mutableCmd(cmdLine.begin(), cmdLine.end());
    mutableCmd.push_back(L'\0');

    const std::wstring targetDir = targetExe.substr(0, targetExe.find_last_of(L"\\/"));

    if (!CreateProcessW(targetExe.c_str(),
                        mutableCmd.data(),
                        nullptr,
                        nullptr,
                        FALSE,
                        0,
                        nullptr,
                        targetDir.c_str(),
                        &si,
                        &pi)) {
        return false;
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    std::vector<wchar_t> selfPathBuf(32768, L'\0');
    const DWORD pathLen = GetModuleFileNameW(nullptr, selfPathBuf.data(), static_cast<DWORD>(selfPathBuf.size()));
    if (pathLen == 0 || pathLen >= selfPathBuf.size()) {
        showError(L"Could not determine executable path.");
        return 1;
    }
    const std::wstring selfPath(selfPathBuf.data(), pathLen);

    HANDLE hSelf = CreateFileW(selfPath.c_str(),
                               GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_DELETE,
                               nullptr,
                               OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL,
                               nullptr);
    if (hSelf == INVALID_HANDLE_VALUE) {
        showError(L"Could not open WakeOn executable for reading.");
        return 1;
    }

    LARGE_INTEGER totalSize{};
    if (!GetFileSizeEx(hSelf, &totalSize)
        || totalSize.QuadPart <= static_cast<LONGLONG>(sizeof(PayloadTrailer))) {
        CloseHandle(hSelf);
        showError(L"Corrupted executable size.");
        return 1;
    }

    LARGE_INTEGER trailerPos{};
    trailerPos.QuadPart = totalSize.QuadPart - static_cast<LONGLONG>(sizeof(PayloadTrailer));
    if (!SetFilePointerEx(hSelf, trailerPos, nullptr, FILE_BEGIN)) {
        CloseHandle(hSelf);
        showError(L"Failed reading executable footer.");
        return 1;
    }

    PayloadTrailer trailer{};
    DWORD bytesRead = 0;
    if (!ReadFile(hSelf, &trailer, sizeof(trailer), &bytesRead, nullptr)
        || bytesRead != sizeof(trailer)
        || std::memcmp(trailer.magic, "WAKEON01", 8) != 0) {
        CloseHandle(hSelf);
        showError(L"Missing or invalid WakeOn payload signature.");
        return 1;
    }

    if (trailer.compressedSize == 0
        || static_cast<uint64_t>(trailerPos.QuadPart) < trailer.compressedSize) {
        CloseHandle(hSelf);
        showError(L"Truncated WakeOn embedded payload.");
        return 1;
    }

    const std::wstring hashWide = utf8ToWide(trailer.buildHash, sizeof(trailer.buildHash));
    const std::wstring cacheBase = getCacheRootDir();
    const std::wstring activeName = L"runtime-" + hashWide;
    const std::wstring runtimeDir = cacheBase + L"\\" + activeName;
    const std::wstring readySentinel = runtimeDir + L"\\.ready";
    const std::wstring targetExe = runtimeDir + L"\\wakeon.exe";

    if (!fileExists(readySentinel) || !fileExists(targetExe)) {
        if (!ensureDirectories(cacheBase)) {
            CloseHandle(hSelf);
            showError(L"Could not create %LOCALAPPDATA%\\WakeOn runtime cache folder.");
            return 1;
        }

        wchar_t tempSuffix[64]{};
        std::swprintf(tempSuffix, 64, L"\\extract-%lu-%llu",
                      static_cast<unsigned long>(GetCurrentProcessId()),
                      static_cast<unsigned long long>(GetTickCount64()));
        const std::wstring tempDir = cacheBase + tempSuffix;

        if (!ensureDirectories(tempDir)) {
            CloseHandle(hSelf);
            showError(L"Could not create temporary extraction directory.");
            return 1;
        }

        const uint64_t payloadOffset =
            static_cast<uint64_t>(trailerPos.QuadPart) - trailer.compressedSize;
        if (!extractPayload(hSelf, payloadOffset, trailer.compressedSize, tempDir)) {
            CloseHandle(hSelf);
            removeDirectoryRecursive(tempDir);
            showError(L"Failed to unpack WakeOn runtime components.");
            return 1;
        }

        if (dirExists(runtimeDir) && !fileExists(readySentinel)) {
            removeDirectoryRecursive(runtimeDir);
        }

        if (!MoveFileExW(tempDir.c_str(), runtimeDir.c_str(), MOVEFILE_WRITE_THROUGH)) {
            // Another concurrent instance may have won the race
            removeDirectoryRecursive(tempDir);
            if (!fileExists(readySentinel)) {
                CloseHandle(hSelf);
                showError(L"Failed finalizing WakeOn runtime directory.");
                return 1;
            }
        }

        cleanupStaleRuntimes(cacheBase, activeName);
    }

    CloseHandle(hSelf);

    if (!launchTarget(targetExe)) {
        showError(L"Failed to launch WakeOn application process.");
        return 1;
    }

    return 0;
}
