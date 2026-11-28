#include "i18n.h"
#include "version.h"
#include "viewer.h"
#include "viewer_util.h"
#include <commctrl.h>
#include <shellapi.h>

using namespace ui;

void Viewer::StartUpdaterLifecycle() {
    if (!m_updater) m_updater = std::make_unique<cyupdate::Client>(m_exeDir, CYIMG_DEVELOPMENT_BUILD != 0);
    if (m_updater->State().mode != cyupdate::Mode::Managed) {
        m_autoUpdate = false; // explicit development/portable mode; never fall back to the old updater
        if (m_updater->State().mode == cyupdate::Mode::NeedsRepair) ShowToast(T("cyupdate.repair"));
        return;
    }
    if (m_updater->Busy()) return;
    bool migrate = GetPrivateProfileIntW(L"cyinstaller", L"preferences_migrated", 0, m_iniPath.c_str()) == 0;
    m_updateChecking = m_updater->Begin(m_updateStartupChecked ? cyupdate::Operation::Preferences : cyupdate::Operation::Startup,
                                       m_hwnd, kMsgUpdate, m_autoUpdate, migrate);
}
void Viewer::StopUpdater() {
    if (m_updater) m_updater->Stop();
    if (m_hwnd) {
        MSG pending{};
        while (PeekMessageW(&pending, m_hwnd, kMsgUpdate, kMsgUpdate, PM_REMOVE))
            delete reinterpret_cast<UpdateResult*>(pending.lParam);
    }
}
void Viewer::ShowUpdaterSetup() {
    if (m_updater && m_updater->State().mode == cyupdate::Mode::Development) {
        MessageBoxW(m_hwnd, T("cyupdate.development"), L"CyImgView", MB_ICONINFORMATION);
        return;
    }
    TASKDIALOG_BUTTON buttons[] = {{100, T("cyupdate.downloads")}, {101, T("cyupdate.guide")}};
    TASKDIALOGCONFIG dialog{sizeof(dialog)};
    dialog.hwndParent = m_hwnd;
    dialog.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
    dialog.pszWindowTitle = L"CyImgView";
    dialog.pszMainIcon = TD_INFORMATION_ICON;
    dialog.pszMainInstruction = T("cyupdate.setup_title");
    dialog.pszContent = T(m_updater && m_updater->State().mode == cyupdate::Mode::NeedsRepair ? "cyupdate.repair_detail" : "cyupdate.setup_detail");
    dialog.pButtons = buttons;
    dialog.cButtons = ARRAYSIZE(buttons);
    dialog.dwCommonButtons = TDCBF_CLOSE_BUTTON;
    int choice = 0;
    if (FAILED(TaskDialogIndirect(&dialog, &choice, nullptr, nullptr))) return;
    if (choice == 100) ShellExecuteW(m_hwnd, L"open", L"https://github.com/MrMybal/CyImgView/releases/latest", nullptr, nullptr, SW_SHOWNORMAL);
    else if (choice == 101) cyhelp::OpenForExecutable(m_hwnd, {"updates", "migration"});
}
void Viewer::StartUpdateCheck(bool manual) {
    if (!m_updater || m_updater->State().mode != cyupdate::Mode::Managed) {
        if (manual) ShowUpdaterSetup();
        return;
    }
    if (!m_updateInitialized) {
        m_pendingManualUpdate = m_pendingManualUpdate || manual;
        StartUpdaterLifecycle();
        return;
    }
    if (m_updater->Busy()) { if (manual) ShowToast(T("cyupdate.busy")); return; }
    if (manual) { KillTimer(m_hwnd, kTimerUpdate); ShowToast(T("update.toast.checking")); }
    m_updateChecking = m_updater->Begin(manual ? cyupdate::Operation::CheckManual : cyupdate::Operation::CheckAutomatic,
                                       m_hwnd, kMsgUpdate);
}
void Viewer::SetAutomaticUpdates(bool enabled) {
    if (!m_updater || m_updater->State().mode != cyupdate::Mode::Managed) { ShowUpdaterSetup(); return; }
    if (!m_updateInitialized || m_updater->Busy()) { ShowToast(T("cyupdate.busy")); return; }
    m_updateChecking = m_updater->Begin(cyupdate::Operation::SetAutomatic, m_hwnd, kMsgUpdate, enabled);
}
void Viewer::OnUpdateResult(UpdateResult* raw) {
    std::unique_ptr<UpdateResult> result(raw);
    if (!result || !m_updater) return;
    m_updater->Finish();
    m_updateChecking = false;
    using Op = cyupdate::Operation;
    if (result->operation == Op::Startup && result->valid && result->code == 103) {
        std::wstring error;
        const auto* current = Current();
        if (m_updater->OpenWindow(true, current ? current->path : m_initialPath, error, i18n::CurrentCode())) PostMessageW(m_hwnd, WM_CLOSE, 0, 0);
        else MessageBoxW(m_hwnd, Tf("cyupdate.launch_failed", error.c_str()).c_str(), L"CyImgView", MB_ICONWARNING);
        return;
    }
    if (!result->Ok() && !((result->operation == Op::CheckManual || result->operation == Op::CheckAutomatic) && result->Available())) {
        std::wstring error = result->message.empty() ? T("cyupdate.protocol_error") : result->message;
        if (result->operation == Op::Startup && m_initializing) {
            m_updater->RequireRepair(error);
            if (!InitializeViewer()) { PostMessageW(m_hwnd, WM_CLOSE, 0, 0); return; }
            m_autoUpdate = false;
            MessageBoxW(m_hwnd, Tf("cyupdate.startup_failed", error.c_str()).c_str(), L"CyImgView", MB_ICONWARNING);
            return;
        }
        if (result->operation == Op::CheckManual || result->operation == Op::SetAutomatic || m_pendingManualUpdate) {
            MessageBoxW(m_hwnd, Tf("update.err.check", error.c_str()).c_str(), L"CyImgView", MB_ICONWARNING);
            m_pendingManualUpdate = false;
        } else ShowToast(Tf("cyupdate.error", error.c_str()));
        Invalidate();
        return;
    }
    switch (result->operation) {
    case Op::Startup: {
        m_updateStartupChecked = true;
        if (m_initializing && !InitializeViewer()) { PostMessageW(m_hwnd, WM_CLOSE, 0, 0); return; }
        bool migrate = GetPrivateProfileIntW(L"cyinstaller", L"preferences_migrated", 0, m_iniPath.c_str()) == 0;
        m_updateChecking = m_updater->Begin(Op::Preferences, m_hwnd, kMsgUpdate, m_autoUpdate, migrate);
        break;
    }
    case Op::Preferences:
        m_autoUpdate = result->automatic;
        if (!m_iniPath.empty()) WritePrivateProfileStringW(L"cyinstaller", L"preferences_migrated", L"1", m_iniPath.c_str());
        m_updateChecking = m_updater->Begin(Op::Confirm, m_hwnd, kMsgUpdate);
        break;
    case Op::Confirm:
        m_updateInitialized = true;
        if (!m_updatedFrom.empty()) {
            if (!m_iniPath.empty()) {
                WritePrivateProfileStringW(L"cyinstaller", L"last_updated_from", m_updatedFrom.c_str(), m_iniPath.c_str());
                WritePrivateProfileStringW(L"cyinstaller", L"resume_path", nullptr, m_iniPath.c_str());
            }
            ShowToast(Tf("cyupdate.updated", m_updatedFrom.c_str(), CYIMG_VERSION_WSTR));
        }
        if (m_pendingManualUpdate) { m_pendingManualUpdate = false; StartUpdateCheck(true); }
        else if (m_autoUpdate) SetTimer(m_hwnd, kTimerUpdate, 4000, nullptr);
        break;
    case Op::SetAutomatic:
        m_autoUpdate = result->automatic;
        SaveSetting(L"update", L"auto", m_autoUpdate);
        KillTimer(m_hwnd, kTimerUpdate);
        if (m_autoUpdate) SetTimer(m_hwnd, kTimerUpdate, 4000, nullptr);
        break;
    case Op::CheckAutomatic:
    case Op::CheckManual:
        m_updateAvailable = result->Available();
        m_updateVersion = result->version;
        if (result->Available()) {
            if (result->operation == Op::CheckManual) ShowUpdateDialog();
            else {
                auto message = Tf("update.toast.available", m_updateVersion.c_str());
                if (result->offline || result->cached) message += L" " + std::wstring(T(result->offline ? "cyupdate.offline" : "cyupdate.cached"));
                ShowToast(message);
            }
        } else if (result->operation == Op::CheckManual) {
            if (result->status == "skipped") ShowUpdateDialog();
            else if (result->offline || result->cached) ShowToast(T(result->offline ? "cyupdate.offline" : "cyupdate.cached"));
            else if (result->status == "up_to_date") ShowToast(Tf("update.toast.up_to_date", CYIMG_VERSION_WSTR));
            else ShowToast(result->message.empty() ? T("cyupdate.protocol_error") : result->message);
        }
        if (m_autoUpdate) SetTimer(m_hwnd, kTimerUpdate, 60 * 60 * 1000, nullptr);
        break;
    }
    Invalidate();
}
void Viewer::ShowUpdateDialog() {
    if (!m_updater || m_updater->State().mode != cyupdate::Mode::Managed) { ShowUpdaterSetup(); return; }
    std::wstring error, image;
    if (!m_projectPath.empty()) image = m_projectPath;
    else if (const auto* current = Current()) image = current->path;
    if (!m_updater->OpenWindow(false, image, error, i18n::CurrentCode())) {
        MessageBoxW(m_hwnd, Tf("cyupdate.launch_failed", error.c_str()).c_str(), L"CyImgView", MB_ICONWARNING);
    }
    // Opening the window does not close this app. CyInstaller requests WM_CLOSE after acceptance.
}
