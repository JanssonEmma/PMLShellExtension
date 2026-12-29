#include "PML.h"
#include <conio.h>
#include <cwchar>

static DWORD run(const fs::path& path)
{
    DWORD attrs = GetFileAttributesW(path.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) return GetLastError();
    Action action = classify(path, (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0);
    if (action == Action::None) return ERROR_INVALID_PARAMETER;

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
                  path.parent_path(), true);
}

int wmain(int argc, wchar_t** argv)
{
    DWORD result = ERROR_INVALID_PARAMETER;
    try {
        if (argc == 2) result = run(argv[1]);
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
