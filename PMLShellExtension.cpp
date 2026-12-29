#include "PML.h"
#include <shobjidl.h>
#include <shlwapi.h>
#include <wrl.h>
#include <wrl/module.h>
#include <memory>
#include <type_traits>
#include <vector>

using namespace Microsoft::WRL;
extern "C" IMAGE_DOS_HEADER __ImageBase;

static HMODULE module()
{
    return reinterpret_cast<HMODULE>(&__ImageBase);
}

// Explorer can query state on the UI thread. Only use shell attributes here.
static Action selection(IShellItemArray* items, std::wstring* paths = nullptr) noexcept
{
    DWORD count = 0;
    if (!items || FAILED(items->GetCount(&count)) || !count)
        return Action::None;

    Action action = Action::None;
    try {
        for (DWORD i = 0; i < count; ++i) {
            ComPtr<IShellItem> item;
            SFGAOF attrs = 0;
            PWSTR raw = nullptr;
            if (FAILED(items->GetItemAt(i, &item)) ||
                FAILED(item->GetAttributes(SFGAO_FILESYSTEM | SFGAO_FOLDER, &attrs)) ||
                !(attrs & SFGAO_FILESYSTEM) ||
                FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &raw)))
                return Action::None;
            std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> name(raw, CoTaskMemFree);
            const auto current = classify(name.get(), (attrs & SFGAO_FOLDER) != 0);
            if (current == Action::None || (i && current != action))
                return Action::None;
            action = current;
            if (paths) {
                paths->append(name.get());
                paths->push_back(L'\0');
            }
        }
    } catch (...) { return Action::None; }
    return action;
}

// An anonymous mapping keeps the entire selection out of the command line.
// Only the runner inherits it. Windows releases it when both handles close.
static DWORD startBatch(const fs::path& dir, Action action, const std::wstring& paths)
{
    const SIZE_T bytes = paths.size() * sizeof(wchar_t);
    SECURITY_ATTRIBUTES security{ sizeof(security), nullptr, TRUE };
    HANDLE handle = CreateFileMappingW(INVALID_HANDLE_VALUE, &security, PAGE_READWRITE,
        static_cast<DWORD>(bytes >> 32), static_cast<DWORD>(bytes), nullptr);
    if (!handle) return GetLastError();
    std::unique_ptr<void, decltype(&CloseHandle)> mapping(handle, CloseHandle);
    void* view = MapViewOfFile(handle, FILE_MAP_WRITE, 0, 0, bytes);
    if (!view) return GetLastError();
    CopyMemory(view, paths.data(), bytes);
    UnmapViewOfFile(view);

    const std::wstring args = std::wstring(action == Action::Pack ? L"-p " : L"-u ") +
        std::to_wstring(reinterpret_cast<ULONG_PTR>(handle)) + L" " + std::to_wstring(bytes);
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<BYTE> storage(size);
    auto list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if (!InitializeProcThreadAttributeList(list, 1, 0, &size)) return GetLastError();
    std::unique_ptr<std::remove_pointer_t<decltype(list)>, decltype(&DeleteProcThreadAttributeList)>
        attributes(list, DeleteProcThreadAttributeList);
    if (!UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
        &handle, sizeof(handle), nullptr, nullptr)) return GetLastError();
    return launch(dir / L"PMLRunner.exe", args, dir, list);
}

class __declspec(uuid("BC42804E-9E9B-4A9D-99E2-8A79067F2472")) PMLCommand final
    : public RuntimeClass<RuntimeClassFlags<ClassicCom>, IExplorerCommand>
{
public:
    IFACEMETHODIMP GetTitle(IShellItemArray* items, PWSTR* title) override
    {
        *title = nullptr;
        auto action = selection(items);
        if (action == Action::None) return E_FAIL;
        wchar_t label[64]{};
        if (!LoadStringW(module(), action == Action::Pack ? 101 : 102, label, ARRAYSIZE(label)))
            return E_FAIL;
        return SHStrDupW(label, title);
    }

    IFACEMETHODIMP GetState(IShellItemArray* items, BOOL, EXPCMDSTATE* state) override
    {
        *state = selection(items) == Action::None ? ECS_HIDDEN : ECS_ENABLED;
        return S_OK;
    }

    IFACEMETHODIMP Invoke(IShellItemArray* items, IBindCtx*) override
    {
        try {
            std::wstring paths;
            const auto action = selection(items, &paths);
            if (action == Action::None) return E_INVALIDARG;
            std::wstring dll(32768, L'\0');
            DWORD size = GetModuleFileNameW(module(), dll.data(), static_cast<DWORD>(dll.size()));
            if (!size || size >= dll.size()) return E_FAIL;
            dll.resize(size);
            auto dir = fs::path(dll).parent_path();
            const DWORD error = startBatch(dir, action, paths);
            return HRESULT_FROM_WIN32(error);
        } catch (...) { return E_FAIL; }
    }

    IFACEMETHODIMP GetIcon(IShellItemArray*, PWSTR* icon) override
    {
        *icon = nullptr;
        wchar_t dir[MAX_PATH]{};
        UINT size = GetSystemDirectoryW(dir, ARRAYSIZE(dir));
        if (!size || size >= ARRAYSIZE(dir)) return E_FAIL;
        try {
            return SHStrDupW((std::wstring(dir) + L"\\PackMakerLite.exe,0").c_str(), icon);
        } catch (...) { return E_FAIL; }
    }
    IFACEMETHODIMP GetToolTip(IShellItemArray*, PWSTR* tip) override
        { *tip = nullptr; return E_NOTIMPL; }
    IFACEMETHODIMP GetCanonicalName(GUID* id) override
        { *id = __uuidof(PMLCommand); return S_OK; }
    IFACEMETHODIMP GetFlags(EXPCMDFLAGS* flags) override
        { *flags = ECF_DEFAULT; return S_OK; }
    IFACEMETHODIMP EnumSubCommands(IEnumExplorerCommand** commands) override
        { *commands = nullptr; return E_NOTIMPL; }
};

CoCreatableClass(PMLCommand);

STDAPI DllGetClassObject(REFCLSID clsid, REFIID iid, LPVOID* out)
{
    return Module<InProc>::GetModule().GetClassObject(clsid, iid, out);
}

STDAPI DllCanUnloadNow(void)
{
    return Module<InProc>::GetModule().Terminate() ? S_OK : S_FALSE;
}
