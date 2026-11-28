// cyinstall_client.hpp — talk to the CyInstaller updater from a C++ application.
//
// Header only, C++17, Windows, no dependency. It contains no installation logic: it starts
// <folder of the exe>\_cyinstall\cyinstall.exe (or cyinstall-ui.exe) and reads its JSON output
// (docs/07-cli.md §5, docs/08-updater.md). The application id is not needed: the updater finds it
// from the _cyinstall folder.
//
//     #include "cyinstall_client.hpp"
//
//     // At startup, in a background thread (respects the check interval, cheap):
//     cyinstall::Result r = cyinstall::check();
//     if (r.update_available()) {
//         std::string version  = cyinstall::json_string(r.json, "latest_version");
//         bool        required = cyinstall::json_bool(r.json, "mandatory");
//         // ... show it in the application, then either:
//         cyinstall::show_update_window();      // CyInstaller's window does everything, then quit
//         // or, with your own interface:
//         cyinstall::download();                // in the background
//         cyinstall::apply_on_exit();           // then quit: updated and restarted
//     }
//
//     // After a restart by the updater, the arguments contain "--cy-updated-from <version>":
//     if (auto from = cyinstall::updated_from()) { /* show "what's new" */ }
//
//     // Startup confirmation (manifest: "update": { "confirm_startup": true }):
//     if (cyinstall::startup_check()) return 0;   // first thing in main(): a rollback is offered, quit
//     ...                                         // once the application really works:
//     cyinstall::confirm();
//
// Exit codes: 0 up to date, 100 update available, 102 update downloaded (ready),
// 103 rollback suggested (startup). Others: errors.
#pragma once

#include <windows.h>
#include <shellapi.h>

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace cyinstall {

struct Result {
    int                      exit_code = -1;
    std::string              json;     // the final "result" object (one line of JSON)
    std::vector<std::string> events;   // every line received, in order

    bool ok() const { return exit_code == 0 || exit_code == 100 || exit_code == 102 || exit_code == 103; }
    bool update_available() const { return exit_code == 100 || exit_code == 102; }
    bool update_ready() const { return exit_code == 102; }
    bool rollback_suggested() const { return exit_code == 103; }
};

namespace detail {

inline std::wstring quote(const std::wstring& arg)
{
    if (!arg.empty() && arg.find_first_of(L" \t\"") == std::wstring::npos) return arg;
    std::wstring out = L"\"";
    size_t       backslashes = 0;
    for (wchar_t c : arg) {
        if (c == L'\\') {
            ++backslashes;
            continue;
        }
        out.append(c == L'"' ? backslashes * 2 + 1 : backslashes, L'\\');
        backslashes = 0;
        out += c;
    }
    out.append(backslashes * 2, L'\\');
    return out + L"\"";
}

inline std::wstring command_line(const std::filesystem::path& exe, const std::vector<std::wstring>& args)
{
    std::wstring line = quote(exe.wstring());
    for (const auto& a : args) line += L" " + quote(a);
    return line;
}

inline bool launch(const std::filesystem::path& exe, const std::vector<std::wstring>& args)
{
    std::wstring        line = command_line(exe, args);
    STARTUPINFOW        si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    const DWORD         flags = CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP | CREATE_BREAKAWAY_FROM_JOB;
    BOOL ok = CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, flags, nullptr, exe.parent_path().c_str(), &si, &pi);
    if (!ok)   // not allowed to leave the job of the application: stay in it
        ok = CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, flags & ~CREATE_BREAKAWAY_FROM_JOB, nullptr,
                            exe.parent_path().c_str(), &si, &pi);
    if (!ok) return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

} // namespace detail

// --- Where things are -----------------------------------------------------------------------------

inline std::filesystem::path module_dir()
{
    std::wstring buf(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        if (n < buf.size()) return std::filesystem::path(buf.substr(0, n)).parent_path();
        buf.resize(buf.size() * 2);
    }
}

inline std::filesystem::path updater_cli() { return module_dir() / L"_cyinstall" / L"cyinstall.exe"; }
inline std::filesystem::path updater_ui() { return module_dir() / L"_cyinstall" / L"cyinstall-ui.exe"; }

// False when the application was not installed by CyInstaller (development build, portable copy).
inline bool installed()
{
    std::error_code ec;
    return std::filesystem::exists(updater_cli(), ec);
}

// --- Running the updater --------------------------------------------------------------------------

// Runs `cyinstall.exe --json <args>` and waits. `on_event` receives each JSON line (progress...).
inline Result run(const std::vector<std::wstring>& args, const std::function<void(const std::string&)>& on_event = {})
{
    Result result;
    if (!installed()) return result;

    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE              read_end = nullptr, write_end = nullptr;
    if (!CreatePipe(&read_end, &write_end, &sa, 0)) return result;
    SetHandleInformation(read_end, HANDLE_FLAG_INHERIT, 0);

    std::vector<std::wstring> all = {L"--json"};
    all.insert(all.end(), args.begin(), args.end());
    std::wstring        line = detail::command_line(updater_cli(), all);
    STARTUPINFOW        si{sizeof(si)};
    si.dwFlags    = STARTF_USESTDHANDLES;
    si.hStdInput  = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = write_end;
    si.hStdError  = write_end;
    PROCESS_INFORMATION pi{};
    const std::filesystem::path exe = updater_cli();
    if (!CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(read_end);
        CloseHandle(write_end);
        return result;
    }
    CloseHandle(write_end);
    CloseHandle(pi.hThread);

    std::string pending;
    char        buf[4096];
    DWORD       n = 0;
    while (ReadFile(read_end, buf, sizeof(buf), &n, nullptr) && n > 0) {
        pending.append(buf, n);
        for (size_t pos; (pos = pending.find('\n')) != std::string::npos;) {
            std::string l = pending.substr(0, pos);
            pending.erase(0, pos + 1);
            if (!l.empty() && l.back() == '\r') l.pop_back();
            if (l.empty()) continue;
            if (on_event) on_event(l);
            result.events.push_back(l);
            if (l.find("\"type\":\"result\"") != std::string::npos) result.json = l;
        }
    }
    CloseHandle(read_end);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    result.exit_code = static_cast<int>(code);
    return result;
}

// Is there an update? `automatic`: at most one network check per interval (cache otherwise).
inline Result check(bool automatic = true)
{
    return automatic ? run({L"check", L"--auto"}) : run({L"check"});
}

// Downloads and verifies the update in the background (exit code 102 when ready).
inline Result download(const std::function<void(const std::string&)>& on_event = {})
{
    return run({L"update", L"--download-only"}, on_event);
}

// Starts the updater, which waits for this process to exit, installs the update and (optionally)
// starts the application again. Quit right after it returned true.
inline bool apply_on_exit(bool relaunch = true, const std::wstring& relaunch_args = L"")
{
    if (!installed()) return false;
    std::vector<std::wstring> args = {L"--json", L"update", L"--apply", L"--wait-pid", std::to_wstring(GetCurrentProcessId())};
    if (relaunch) args.push_back(L"--relaunch");
    if (relaunch && !relaunch_args.empty()) {
        args.push_back(L"--relaunch-args");
        args.push_back(relaunch_args);
    }
    return detail::launch(updater_cli(), args);
}

// Opens CyInstaller's update window (release notes, Update / Later / Skip). When the user accepts,
// it asks this application to close (WM_CLOSE), updates it and starts it again.
inline bool show_update_window(bool relaunch = true, bool mandatory_blocks = false)
{
    std::error_code ec;
    if (!std::filesystem::exists(updater_ui(), ec)) return false;
    std::vector<std::wstring> args = {L"update", L"ui", L"--wait-pid", std::to_wstring(GetCurrentProcessId())};
    if (relaunch) args.push_back(L"--relaunch");
    if (mandatory_blocks) args.push_back(L"--mandatory-blocks");
    return detail::launch(updater_ui(), args);
}

// To call first thing at startup, when the manifest asks for a startup confirmation. Counts this
// launch; after too many launches of an updated version that never confirmed, it opens CyInstaller's
// window (go back to the previous version, or keep this one) and returns true: quit right away, the
// window restarts the application. Without a pending confirmation it costs one short process.
inline bool startup_check(bool relaunch = true, const std::wstring& relaunch_args = L"")
{
    if (!installed()) return false;
    const Result r = run({L"startup"});
    if (!r.rollback_suggested()) return false;
    std::error_code ec;
    if (!std::filesystem::exists(updater_ui(), ec)) return false;
    std::vector<std::wstring> args = {L"startup", L"--wait-pid", std::to_wstring(GetCurrentProcessId())};
    if (relaunch) args.push_back(L"--relaunch");
    if (relaunch && !relaunch_args.empty()) {
        args.push_back(L"--relaunch-args");
        args.push_back(relaunch_args);
    }
    return detail::launch(updater_ui(), args);
}

// The updated version started correctly: no rollback will be offered for it.
inline Result confirm() { return run({L"confirm"}); }

// The version the application was updated from, when the updater restarted it.
inline std::optional<std::wstring> updated_from()
{
    int     argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::optional<std::wstring> out;
    for (int i = 1; argv && i + 1 < argc; ++i)
        if (std::wstring(argv[i]) == L"--cy-updated-from") out = argv[i + 1];
    if (argv) LocalFree(argv);
    return out;
}

// --- Reading the result without a JSON library ----------------------------------------------------
// The value of a top-level key of a JSON object (nested objects and arrays are skipped).

inline std::optional<std::string> json_raw(const std::string& json, const char* key)
{
    const std::string wanted = std::string("\"") + key + "\"";
    int               depth  = 0;
    bool              in_str = false;
    for (size_t i = 0; i < json.size(); ++i) {
        const char c = json[i];
        if (in_str) {
            if (c == '\\') ++i;
            else if (c == '"') in_str = false;
            continue;
        }
        if (c == '{' || c == '[') ++depth;
        else if (c == '}' || c == ']') --depth;
        else if (c == '"') {
            if (depth == 1 && json.compare(i, wanted.size(), wanted) == 0) {
                size_t v = json.find(':', i + wanted.size());
                if (v == std::string::npos) return std::nullopt;
                ++v;
                while (v < json.size() && json[v] == ' ') ++v;
                size_t end = v;
                if (end < json.size() && json[end] == '"') {
                    for (++end; end < json.size() && json[end] != '"'; ++end)
                        if (json[end] == '\\') ++end;
                    return json.substr(v, end - v + 1);
                }
                while (end < json.size() && json[end] != ',' && json[end] != '}') ++end;
                return json.substr(v, end - v);
            }
            in_str = true;
        }
    }
    return std::nullopt;
}

inline std::string json_string(const std::string& json, const char* key)
{
    const auto raw = json_raw(json, key);
    if (!raw || raw->size() < 2 || raw->front() != '"') return {};
    std::string out;
    for (size_t i = 1; i + 1 < raw->size(); ++i) {
        char c = (*raw)[i];
        if (c == '\\' && i + 2 < raw->size()) {
            c = (*raw)[++i];
            c = c == 'n' ? '\n' : c == 't' ? '\t' : c;
        }
        out += c;
    }
    return out;
}

inline bool json_bool(const std::string& json, const char* key) { return json_raw(json, key).value_or("") == "true"; }

inline long long json_number(const std::string& json, const char* key)
{
    try {
        return std::stoll(json_raw(json, key).value_or("0"));
    } catch (...) {
        return 0;
    }
}

} // namespace cyinstall
