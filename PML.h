#pragma once
#include <windows.h>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

enum class Action { None, Pack, Unpack };

inline Action classify(const fs::path& path, bool directory)
{
    if (!path.is_absolute() || path.filename().empty())
        return Action::None;
    if (directory)
        return Action::Pack;
    auto ext = path.extension();
    return (!_wcsicmp(ext.c_str(), L".eix") || !_wcsicmp(ext.c_str(), L".epk"))
        ? Action::Unpack : Action::None;
}

inline DWORD launch(const fs::path& exe, std::wstring args, const fs::path& cwd, bool wait)
{
    std::wstring cmd = L"\"" + exe.native() + L"\" " + args;
    STARTUPINFOW si{ sizeof(si) };
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE,
        wait ? 0 : CREATE_NEW_CONSOLE, nullptr, cwd.c_str(), &si, &pi))
        return GetLastError();
    CloseHandle(pi.hThread);
    DWORD result = 0;
    if (wait && (WaitForSingleObject(pi.hProcess, INFINITE) != WAIT_OBJECT_0 ||
                 !GetExitCodeProcess(pi.hProcess, &result)))
        result = GetLastError();
    CloseHandle(pi.hProcess);
    return result;
}
