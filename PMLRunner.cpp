#include "PML.h"
#include <conio.h>
#include <cwchar>
#include <cstdio>
#include <memory>
#include <set>
#include <string_view>
#include <vector>

static DWORD run(const fs::path& path, Action expected = Action::None)
{
    DWORD attrs = GetFileAttributesW(path.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) return GetLastError();
    Action action = classify(path, (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0);
    if (action == Action::None || (expected != Action::None && action != expected))
        return ERROR_INVALID_PARAMETER;

    // Keep dotted folder names intact. Both archive halves use the same stem.
    auto name = (action == Action::Pack ? path.filename() : path.stem()).native();
    if (name.empty() || name == L"." || name == L".." ||
        name.find_first_of(L"\":") != std::wstring::npos)
        return ERROR_INVALID_NAME;
    wchar_t system[MAX_PATH]{};
    UINT size = GetSystemDirectoryW(system, ARRAYSIZE(system));
    if (!size || size >= ARRAYSIZE(system)) return ERROR_PATH_NOT_FOUND;
    std::wstring args = action == Action::Pack ? L"--nolog --parallel -p " : L"--nolog --parallel -u ";
    return launch(fs::path(system) / L"PackMakerLite.exe", args + L"\"" + name + L"\"",
                  path.parent_path());
}

struct PathLess {
    bool operator()(const fs::path& a, const fs::path& b) const noexcept
    {
        return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_LESS_THAN;
    }
};

static DWORD runBatch(const wchar_t* mode, const wchar_t* handleArg, const wchar_t* sizeArg)
{
    const Action action = wcscmp(mode, L"-p") == 0 ? Action::Pack :
                          wcscmp(mode, L"-u") == 0 ? Action::Unpack : Action::None;
    if (action == Action::None) return ERROR_INVALID_PARAMETER;
    const SIZE_T bytes = std::stoull(sizeArg);
    if (!bytes || bytes % sizeof(wchar_t)) return ERROR_INVALID_DATA;
    HANDLE handle = reinterpret_cast<HANDLE>(std::stoull(handleArg));
    std::unique_ptr<void, decltype(&CloseHandle)> mapping(handle, CloseHandle);
    std::unique_ptr<const void, decltype(&UnmapViewOfFile)> view(
        MapViewOfFile(handle, FILE_MAP_READ, 0, 0, bytes), UnmapViewOfFile);
    if (!view) return GetLastError();

    std::wstring_view paths(static_cast<const wchar_t*>(view.get()), bytes / sizeof(wchar_t));
    std::set<fs::path, PathLess> archives;
    std::vector<fs::path> jobs;
    while (!paths.empty()) {
        const auto end = paths.find(L'\0');
        if (!end || end == std::wstring_view::npos) return ERROR_INVALID_DATA;
        fs::path path(paths.substr(0, end));
        paths.remove_prefix(end + 1);
        if (classify(path, action == Action::Pack) != action) return ERROR_INVALID_DATA;
        if (action == Action::Unpack) {
            auto archive = path;
            archive.replace_extension();
            if (!archives.insert(archive).second) continue;
        }
        jobs.push_back(std::move(path));
    }

    DWORD firstError = ERROR_SUCCESS;
    size_t index = 0;
    for (const auto& job : jobs) {
        std::wprintf(L"[%zu/%zu] %ls\n", ++index, jobs.size(), job.c_str());
        std::fflush(stdout);
        const DWORD result = run(job, action);
        if (result != ERROR_SUCCESS) {
            if (!firstError) firstError = result;
            std::wprintf(L"[!] %ls (%lu)\n", job.c_str(), result);
        }
    }
    return firstError;
}

int wmain(int argc, wchar_t** argv)
{
    DWORD result = ERROR_INVALID_PARAMETER;
    try {
        if (argc == 2) result = run(argv[1]);
        else if (argc == 4) result = runBatch(argv[1], argv[2], argv[3]);
    } catch (...) { result = ERROR_GEN_FAILURE; }

    if (result == ERROR_SUCCESS)
        return 0;

    wchar_t status[80]{}, prompt[80]{};
    const auto instance = GetModuleHandleW(nullptr);
    LoadStringW(instance, 201, status, ARRAYSIZE(status));
    LoadStringW(instance, 202, prompt, ARRAYSIZE(prompt));
    std::wprintf(L"\n%ls: %lu\n%ls\n", status, result, prompt);
    _getwch();
    return static_cast<int>(result);
}
