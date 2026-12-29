// Tiny launcher for the single-file portable JCam package.
//
// The launcher embeds a zip payload (RCDATA resource 200) and the application
// icon. On first run it extracts the payload to
// %LOCALAPPDATA%\JCam\portable\<version>\ using Windows' built-in tar.exe and
// then starts JCam.exe. Later runs start the cached copy directly. It runs
// asInvoker (no elevation) and has no dependency on Qt or any other runtime.

#include <windows.h>
#include <shlobj.h>

#include <string>

#include "portable_version.h"

namespace {

constexpr int kPayloadResourceId = 200;

std::wstring joinPath(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    if (a.back() == L'\\') return a + b;
    return a + L"\\" + b;
}

bool fileExists(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

bool writeFile(const std::wstring& path, const void* data, DWORD size) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;

    const BYTE* bytes = static_cast<const BYTE*>(data);
    DWORD remaining = size;
    bool ok = true;
    while (remaining > 0) {
        DWORD written = 0;
        const DWORD chunk = remaining > 1024 * 1024 ? 1024 * 1024 : remaining;
        if (!WriteFile(file, bytes, chunk, &written, nullptr) || written != chunk) {
            ok = false;
            break;
        }
        bytes += written;
        remaining -= written;
    }
    CloseHandle(file);
    return ok;
}

bool runAndWait(const std::wstring& application, std::wstring commandLine, const std::wstring& workingDirectory,
                DWORD& exitCode) {
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(application.c_str(), commandLine.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                        workingDirectory.c_str(), &startup, &process)) {
        return false;
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    exitCode = 0;
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

void showError(const wchar_t* message) {
    MessageBoxW(nullptr, message, L"JCam Portable", MB_OK | MB_ICONERROR);
}

bool extractPayload(const std::wstring& appDir) {
    if (SHCreateDirectoryExW(nullptr, appDir.c_str(), nullptr) != ERROR_SUCCESS &&
        GetLastError() != ERROR_ALREADY_EXISTS) {
        if (GetFileAttributesW(appDir.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    }

    const HRSRC resource = FindResourceW(nullptr, MAKEINTRESOURCEW(kPayloadResourceId), RT_RCDATA);
    if (!resource) return false;
    const DWORD size = SizeofResource(nullptr, resource);
    const HGLOBAL loaded = LoadResource(nullptr, resource);
    const void* data = loaded ? LockResource(loaded) : nullptr;
    if (!data || size == 0) return false;

    wchar_t tempDirectory[MAX_PATH] = {};
    if (GetTempPathW(MAX_PATH, tempDirectory) == 0) return false;
    const std::wstring zipPath =
        joinPath(tempDirectory, L"JCam-portable-" + std::to_wstring(GetCurrentProcessId()) + L".zip");
    if (!writeFile(zipPath, data, size)) return false;

    wchar_t systemDirectory[MAX_PATH] = {};
    const UINT systemLength = GetSystemDirectoryW(systemDirectory, MAX_PATH);
    bool ok = false;
    if (systemLength > 0 && systemLength < MAX_PATH) {
        const std::wstring tarPath = joinPath(systemDirectory, L"tar.exe");
        if (fileExists(tarPath)) {
            const std::wstring commandLine = L"\"" + tarPath + L"\" -xf \"" + zipPath + L"\" -C \"" + appDir + L"\"";
            DWORD exitCode = 1;
            if (runAndWait(tarPath, commandLine, appDir, exitCode)) ok = (exitCode == 0);
        }
    }

    DeleteFileW(zipPath.c_str());
    return ok;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previousInstance, PWSTR commandLine, int showCommand) {
    (void)instance;
    (void)previousInstance;
    (void)showCommand;

    wchar_t localAppData[MAX_PATH] = {};
    const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        showError(L"Could not find the local application data folder.");
        return 1;
    }

    const std::wstring appDir =
        joinPath(joinPath(std::wstring(localAppData), L"JCam"), joinPath(L"portable", JCAM_PORTABLE_VERSION));
    const std::wstring exePath = joinPath(appDir, L"JCam.exe");

    if (!fileExists(exePath)) {
        if (!extractPayload(appDir) || !fileExists(exePath)) {
            showError(L"JCam could not unpack its files. Make sure Windows' tar.exe is available and try again.");
            return 1;
        }
    }

    std::wstring args = L"\"" + exePath + L"\"";
    if (commandLine && *commandLine) {
        args += L" ";
        args += commandLine;
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exePath.c_str(), args.data(), nullptr, nullptr, FALSE, 0, nullptr, appDir.c_str(), &startup,
                        &process)) {
        showError(L"JCam could not be started.");
        return 1;
    }

    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return 0;
}
