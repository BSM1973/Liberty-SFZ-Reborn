#include "LibraryNative.h"
#include <windows.h>
#include <shobjidl.h>
#include <wrl.h>

namespace reborn {
namespace {
using Microsoft::WRL::ClassicCom;
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::RuntimeClass;
using Microsoft::WRL::RuntimeClassFlags;

// Explorer can offer permanent removal if a drive has no Recycle Bin, or a
// folder exceeds the quota. Only authorise the recycling operation.
class RecycleOnly final : public RuntimeClass<RuntimeClassFlags<ClassicCom>, IFileOperationProgressSink> {
public:
    bool refused = false;
    HRESULT result = E_PENDING;

    HRESULT STDMETHODCALLTYPE PreDeleteItem(DWORD flags, IShellItem*) override {
        if ((flags & TSF_DELETE_RECYCLE_IF_POSSIBLE) != 0) return S_OK;
        refused = true;
        return E_ABORT;
    }
    HRESULT STDMETHODCALLTYPE PostDeleteItem(DWORD, IShellItem*, HRESULT status, IShellItem*) override {
        result = status;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE StartOperations() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE FinishOperations(HRESULT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreRenameItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreNewItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE UpdateProgress(UINT, UINT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE ResetTimer() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PauseTimer() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE ResumeTimer() override { return S_OK; }
};

juce::Result systemError(HRESULT hr) {
    wchar_t text[512]{};
    if (FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
                       static_cast<DWORD>(hr), 0, text, 512, nullptr) > 0)
        return juce::Result::fail(juce::String(text).trim());
    return juce::Result::fail("Windows (0x" + juce::String::toHexString(static_cast<juce::uint32>(hr)) + ")");
}
}

juce::Result trashLibraryFolder(const juce::File& folder, bool french)
{
    const auto init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(init)) return systemError(init);
    const juce::ScopeGuard uninitialise{[] { CoUninitialize(); }};

    ComPtr<IFileOperation> operation;
    auto hr = CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_PPV_ARGS(operation.GetAddressOf()));
    if (FAILED(hr)) return systemError(hr);
    hr = operation->SetOperationFlags(FOF_SILENT | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_NO_CONNECTED_ELEMENTS
                                      | FOFX_RECYCLEONDELETE | FOFX_ADDUNDORECORD | FOFX_SHOWELEVATIONPROMPT);
    if (FAILED(hr)) return systemError(hr);

    ComPtr<IShellItem> item;
    hr = SHCreateItemFromParsingName(folder.getFullPathName().toWideCharPointer(), nullptr,
                                      IID_PPV_ARGS(item.GetAddressOf()));
    if (FAILED(hr)) return systemError(hr);
    auto sink = Microsoft::WRL::Make<RecycleOnly>();
    if (!sink) return systemError(E_OUTOFMEMORY);
    hr = operation->DeleteItem(item.Get(), sink.Get());
    if (FAILED(hr)) return systemError(hr);
    hr = operation->PerformOperations();
    if (sink->refused)
        return juce::Result::fail(juce::String::fromUTF8(french ? "La Corbeille de ce disque ne peut pas recevoir la librairie."
                                                               : "The Recycle Bin on this drive cannot receive the library."));
    if (FAILED(hr)) return systemError(hr);
    BOOL aborted = FALSE;
    hr = operation->GetAnyOperationsAborted(&aborted);
    if (FAILED(hr)) return systemError(hr);
    if (aborted) return systemError(HRESULT_FROM_WIN32(ERROR_CANCELLED));
    if (FAILED(sink->result)) return systemError(sink->result);
    if (folder.exists()) return systemError(E_FAIL);
    return juce::Result::ok();
}
}
