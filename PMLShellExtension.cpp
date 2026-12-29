#include "PML.h"
#include <shobjidl.h>
#include <shlwapi.h>
#include <wrl.h>
#include <wrl/module.h>

using namespace Microsoft::WRL;
extern "C" IMAGE_DOS_HEADER __ImageBase;

static HMODULE module()
{
    return reinterpret_cast<HMODULE>(&__ImageBase);
}

// Explorer can query state on the UI thread. Only use shell attributes here.
static Action selection(IShellItemArray* items, fs::path* target = nullptr) noexcept
{
    DWORD count = 0;
    ComPtr<IShellItem> item;
    SFGAOF attrs = 0;
    if (!items || FAILED(items->GetCount(&count)) || count != 1 ||
        FAILED(items->GetItemAt(0, &item)) ||
        FAILED(item->GetAttributes(SFGAO_FILESYSTEM | SFGAO_FOLDER, &attrs)) ||
        !(attrs & SFGAO_FILESYSTEM))
        return Action::None;

    PWSTR raw = nullptr;
    if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &raw)))
        return Action::None;
    Action action = Action::None;
    try {
        fs::path path(raw);
        if (target) *target = path;
        action = classify(path, (attrs & SFGAO_FOLDER) != 0);
    } catch (...) {}
    CoTaskMemFree(raw);
    return action;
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
            fs::path path;
            if (selection(items, &path) == Action::None) return E_INVALIDARG;
            std::wstring dll(32768, L'\0');
            DWORD size = GetModuleFileNameW(module(), dll.data(), static_cast<DWORD>(dll.size()));
            if (!size || size >= dll.size()) return E_FAIL;
            dll.resize(size);
            auto dir = fs::path(dll).parent_path();
            const DWORD error = launch(dir / L"PMLRunner.exe",
                L"\"" + path.native() + L"\"", dir, false);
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
