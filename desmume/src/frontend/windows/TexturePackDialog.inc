// SPDX-License-Identifier: GPL-2.0-or-later
#include "../../texture_pack_settings.h"

#include <cstring>
#include <string>
#include <objbase.h>
#include <shobjidl.h>
#include <shlobj.h>

namespace nds_pack_dialog_detail {

static const UINT_PTR kStatsTimerId = 1;
static const UINT kStatsRefreshMs = 250;
static const UINT kBrowseNoNewFolder = 0x00000200u;

struct DialogState {
    bool initializing;
    std::wstring errorText;
    std::wstring lastStatusText;

    DialogState() : initializing(false) {}
};

static std::wstring Utf8ToWide(const std::string &utf8) {
    if (utf8.empty()) {
        return std::wstring();
    }
    int needed = MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), NULL, 0);
    if (needed <= 0) {
        return std::wstring();
    }
    std::wstring out(static_cast<size_t>(needed), L'\0');
    int written = MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &out[0], needed);
    if (written <= 0) {
        return std::wstring();
    }
    out.resize(static_cast<size_t>(written));
    return out;
}

static std::string WideToUtf8(const std::wstring &wide) {
    if (wide.empty()) {
        return std::string();
    }
    int needed = WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), NULL, 0, NULL, NULL);
    if (needed <= 0) {
        return std::string();
    }
    std::string out(static_cast<size_t>(needed), '\0');
    int written = WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), &out[0], needed, NULL, NULL);
    if (written <= 0) {
        return std::string();
    }
    out.resize(static_cast<size_t>(written));
    return out;
}

static std::wstring FormatCount(unsigned long long value) {
    if (value == 0) {
        return L"0";
    }
    std::wstring out;
    while (value > 0) {
        out.push_back(static_cast<wchar_t>(L'0' + (value % 10ULL)));
        value /= 10ULL;
    }
    for (size_t i = 0, j = out.size() - 1; i < j; ++i, --j) {
        wchar_t tmp = out[i];
        out[i] = out[j];
        out[j] = tmp;
    }
    return out;
}

static std::wstring FormatMiB(size_t bytes) {
    const unsigned long long mib = 1048576ULL;
    unsigned long long whole = static_cast<unsigned long long>(bytes) / mib;
    unsigned long long rem = static_cast<unsigned long long>(bytes) % mib;
    unsigned long long frac = (rem * 10ULL + (mib / 2ULL)) / mib;
    if (frac >= 10ULL) {
        ++whole;
        frac = 0;
    }
    std::wstring out = FormatCount(whole);
    out.push_back(L'.');
    out.push_back(static_cast<wchar_t>(L'0' + frac));
    return out;
}

static std::wstring GetControlTextW(HWND hDlg, int controlId) {
    HWND ctrl = GetDlgItem(hDlg, controlId);
    if (ctrl == NULL) {
        return std::wstring();
    }
    int len = GetWindowTextLengthW(ctrl);
    if (len <= 0) {
        return std::wstring();
    }
    std::wstring buf(static_cast<size_t>(len) + 1, L'\0');
    int copied = GetWindowTextW(ctrl, &buf[0], len + 1);
    if (copied < 0) {
        copied = 0;
    }
    buf.resize(static_cast<size_t>(copied));
    return buf;
}

static std::wstring BuildStatusText(const nds_pack::Stats &st, const std::wstring &errorText) {
    std::wstring statsLine = L"Loaded: ";
    statsLine += FormatCount(static_cast<unsigned long long>(st.loaded));
    statsLine += (st.loaded == 1 ? L" texture | Memory: " : L" textures | Memory: ");
    statsLine += FormatMiB(st.residentBytes);
    statsLine += L" / 256 MiB | Captured: ";
    statsLine += FormatCount(static_cast<unsigned long long>(st.captured));

    const std::wstring guidance =
        L"SoftRasterizer only. Changes apply next frame for this session.";

    if (!errorText.empty()) {
        return L"Error: " + errorText + L"\r\n" + statsLine + L"\r\n" + guidance;
    }

    std::wstring text = guidance + L"\r\n" + statsLine;
    if (st.pending) {
        text += L"\r\nReload pending for next frame.";
    }
    return text;
}

static void RefreshStatus(HWND hDlg, DialogState *state) {
    const nds_pack::Stats st = nds_pack::stats();
    const std::wstring text =
        BuildStatusText(st, state != NULL ? state->errorText : std::wstring());
    if (state == NULL || text != state->lastStatusText) {
        SetDlgItemTextW(hDlg, IDC_PACK_STATUS, text.c_str());
        if (state != NULL) {
            state->lastStatusText = text;
        }
    }
}

static int CALLBACK BrowseFolderCallback(HWND hwnd, UINT uMsg, LPARAM lParam, LPARAM lpData) {
    (void)lParam;
    if (uMsg == BFFM_INITIALIZED && lpData != 0) {
        const wchar_t *initial = reinterpret_cast<const wchar_t *>(lpData);
        if (initial[0] != L'\0') {
            SendMessageW(hwnd, BFFM_SETSELECTIONW, TRUE, reinterpret_cast<LPARAM>(initial));
        }
    }
    return 0;
}

static bool PickExistingFolder(
    HWND owner,
    const wchar_t *title,
    const std::wstring &initialPath,
    std::wstring &outPath) {
    outPath.clear();

    std::wstring normalizedInitial = initialPath;
    for (size_t i = 0; i < normalizedInitial.size(); ++i) {
        if (normalizedInitial[i] == L'/') {
            normalizedInitial[i] = L'\\';
        }
    }
    if (!normalizedInitial.empty()) {
        DWORD attrs = GetFileAttributesW(normalizedInitial.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            normalizedInitial.clear();
        }
    }

    HRESULT coHr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool coNeedUninit = (coHr == S_OK || coHr == S_FALSE);

    bool picked = false;
    bool usedModernDialog = false;

    IFileOpenDialog *dialog = NULL;
    HRESULT hr = CoCreateInstance(
        CLSID_FileOpenDialog,
        NULL,
        CLSCTX_INPROC_SERVER,
        IID_IFileOpenDialog,
        reinterpret_cast<void **>(&dialog));
    if (SUCCEEDED(hr) && dialog != NULL) {
        usedModernDialog = true;

        DWORD options = 0;
        if (SUCCEEDED(dialog->GetOptions(&options))) {
            dialog->SetOptions(
                options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR);
        }
        if (title != NULL && title[0] != L'\0') {
            dialog->SetTitle(title);
        }

        if (!normalizedInitial.empty()) {
            typedef HRESULT (WINAPI *PFNSHCreateItemFromParsingName)(
                PCWSTR, IBindCtx *, REFIID, void **);
            HMODULE shell32 = GetModuleHandleW(L"shell32.dll");
            if (shell32 != NULL) {
                FARPROC proc = GetProcAddress(shell32, "SHCreateItemFromParsingName");
                if (proc != NULL) {
                    PFNSHCreateItemFromParsingName createItem = NULL;
                    std::memcpy(&createItem, &proc, sizeof(createItem));
                    IShellItem *initialItem = NULL;
                    if (SUCCEEDED(createItem(
                            normalizedInitial.c_str(),
                            NULL,
                            IID_IShellItem,
                            reinterpret_cast<void **>(&initialItem))) &&
                        initialItem != NULL) {
                        dialog->SetFolder(initialItem);
                        initialItem->Release();
                    }
                }
            }
        }

        hr = dialog->Show(owner);
        if (SUCCEEDED(hr)) {
            IShellItem *result = NULL;
            if (SUCCEEDED(dialog->GetResult(&result)) && result != NULL) {
                PWSTR path = NULL;
                if (SUCCEEDED(result->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path != NULL) {
                    outPath = path;
                    CoTaskMemFree(path);
                    picked = !outPath.empty();
                }
                result->Release();
            }
        }
        dialog->Release();
    }

    if (!usedModernDialog) {
        BROWSEINFOW bi;
        std::memset(&bi, 0, sizeof(bi));
        bi.hwndOwner = owner;
        bi.lpszTitle = title;
        bi.ulFlags = BIF_RETURNONLYFSDIRS | kBrowseNoNewFolder;
        bi.lpfn = BrowseFolderCallback;
        bi.lParam = reinterpret_cast<LPARAM>(normalizedInitial.c_str());

        LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
        if (pidl != NULL) {
            wchar_t pathBuf[MAX_PATH];
            pathBuf[0] = L'\0';
            if (SHGetPathFromIDListW(pidl, pathBuf) && pathBuf[0] != L'\0') {
                outPath = pathBuf;
                picked = true;
            }
            CoTaskMemFree(pidl);
        }
    }

    if (coNeedUninit) {
        CoUninitialize();
    }
    return picked;
}

static void HandleBrowse(HWND hDlg, DialogState *state, int pathControlId, const wchar_t *title) {
    const std::wstring currentPath = GetControlTextW(hDlg, pathControlId);
    std::wstring pickedPath;
    if (PickExistingFolder(hDlg, title, currentPath, pickedPath)) {
        SetDlgItemTextW(hDlg, pathControlId, pickedPath.c_str());
        CheckDlgButton(hDlg, pathControlId == IDC_PACK_PATH ? IDC_PACK_ENABLE : IDC_DUMP_ENABLE, BST_CHECKED);
        if (state != NULL && !state->errorText.empty()) {
            state->errorText.clear();
            RefreshStatus(hDlg, state);
        }
    }
}

static INT_PTR CALLBACK DialogProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) {
    (void)lParam;
    DialogState *state = reinterpret_cast<DialogState *>(GetWindowLongPtrW(hDlg, DWLP_USER));

    switch (message) {
    case WM_INITDIALOG: {
        state = new DialogState();
        SetWindowLongPtrW(hDlg, DWLP_USER, reinterpret_cast<LONG_PTR>(state));

        state->initializing = true;
        const nds_pack::Settings current = nds_pack::settings();
        CheckDlgButton(
            hDlg, IDC_PACK_ENABLE, current.packEnabled ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(
            hDlg, IDC_DUMP_ENABLE, current.dumpEnabled ? BST_CHECKED : BST_UNCHECKED);
        SetDlgItemTextW(hDlg, IDC_PACK_PATH, Utf8ToWide(current.packPath).c_str());
        SetDlgItemTextW(hDlg, IDC_DUMP_PATH, Utf8ToWide(current.dumpPath).c_str());
        state->initializing = false;

        RefreshStatus(hDlg, state);
        SetTimer(hDlg, kStatsTimerId, kStatsRefreshMs, NULL);
        return TRUE;
    }

    case WM_TIMER:
        if (wParam == kStatsTimerId) {
            RefreshStatus(hDlg, state);
            return TRUE;
        }
        break;

    case WM_COMMAND: {
        const WORD id = LOWORD(wParam);
        const WORD notify = HIWORD(wParam);

        if (id == IDC_PACK_BROWSE && notify == BN_CLICKED) {
            HandleBrowse(hDlg, state, IDC_PACK_PATH, L"Select Texture Pack Directory");
            return TRUE;
        }
        if (id == IDC_DUMP_BROWSE && notify == BN_CLICKED) {
            HandleBrowse(hDlg, state, IDC_DUMP_PATH, L"Select Texture Capture Directory");
            return TRUE;
        }
        if ((id == IDC_PACK_ENABLE || id == IDC_DUMP_ENABLE) && notify == BN_CLICKED) {
            if (state != NULL && !state->initializing && !state->errorText.empty()) {
                state->errorText.clear();
                RefreshStatus(hDlg, state);
            }
            return TRUE;
        }
        if ((id == IDC_PACK_PATH || id == IDC_DUMP_PATH) && notify == EN_CHANGE) {
            if (state != NULL && !state->initializing && !state->errorText.empty()) {
                state->errorText.clear();
                RefreshStatus(hDlg, state);
            }
            return TRUE;
        }
        if (id == IDOK && notify == BN_CLICKED) {
            nds_pack::Settings next;
            next.packEnabled = (IsDlgButtonChecked(hDlg, IDC_PACK_ENABLE) == BST_CHECKED);
            next.dumpEnabled = (IsDlgButtonChecked(hDlg, IDC_DUMP_ENABLE) == BST_CHECKED);
            next.packPath = WideToUtf8(GetControlTextW(hDlg, IDC_PACK_PATH));
            next.dumpPath = WideToUtf8(GetControlTextW(hDlg, IDC_DUMP_PATH));

            std::string errorUtf8;
            if (!nds_pack::apply(next, errorUtf8)) {
                if (state != NULL) {
                    state->errorText = Utf8ToWide(errorUtf8);
                    if (state->errorText.empty()) {
                        state->errorText =
                            L"Invalid settings. Enabled paths must be distinct, existing absolute directories.";
                    }
                    RefreshStatus(hDlg, state);
                }
                MessageBeep(MB_ICONWARNING);
                return TRUE;
            }

            EndDialog(hDlg, IDOK);
            return TRUE;
        }
        if (id == IDCANCEL) {
            EndDialog(hDlg, IDCANCEL);
            return TRUE;
        }
        break;
    }

    case WM_CLOSE:
        EndDialog(hDlg, IDCANCEL);
        return TRUE;

    case WM_DESTROY:
        KillTimer(hDlg, kStatsTimerId);
        return TRUE;

    case WM_NCDESTROY:
        if (state != NULL) {
            SetWindowLongPtrW(hDlg, DWLP_USER, 0);
            delete state;
        }
        return TRUE;

    default:
        break;
    }

    return FALSE;
}

} // namespace nds_pack_dialog_detail

static void ShowTexturePackSettings(HWND parent) {
    (void)DialogBoxW(
        GetModuleHandleW(NULL),
        MAKEINTRESOURCEW(IDD_TEXTURE_PACK),
        parent,
        nds_pack_dialog_detail::DialogProc);
}
