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

inline DWORD launch(const fs::path& exe, const std::wstring& args, const fs::path& cwd,
                    LPPROC_THREAD_ATTRIBUTE_LIST runnerAttributes = nullptr)
{
    std::wstring cmd = L"\"" + exe.native() + L"\" " + args;
    STARTUPINFOEXW si{};
    si.StartupInfo.cb = runnerAttributes ? sizeof(si) : sizeof(STARTUPINFOW);
    si.lpAttributeList = runnerAttributes;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, runnerAttributes != nullptr,
        runnerAttributes ? CREATE_NEW_CONSOLE | EXTENDED_STARTUPINFO_PRESENT : 0,
        nullptr, cwd.c_str(), &si.StartupInfo, &pi))
        return GetLastError();
    CloseHandle(pi.hThread);
    DWORD result = 0;
    if (!runnerAttributes && (WaitForSingleObject(pi.hProcess, INFINITE) != WAIT_OBJECT_0 ||
                 !GetExitCodeProcess(pi.hProcess, &result)))
        result = GetLastError();
    CloseHandle(pi.hProcess);
    return result;
}
