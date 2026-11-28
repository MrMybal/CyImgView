#include "updater.h"
#include "cyinstall_client.hpp"
#include "json.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace cyupdate {
namespace {
using Json = nlohmann::json;
constexpr size_t kMaxOutput = 4 * 1024 * 1024;
struct Handle {
    HANDLE value = nullptr;
    explicit Handle(HANDLE h = nullptr) : value(h) {}
    ~Handle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};
struct QueryProcess : Handle {
    using Handle::Handle;
    ~QueryProcess() {
        if (value && WaitForSingleObject(value, 0) == WAIT_TIMEOUT) {
            TerminateProcess(value, 6);
            WaitForSingleObject(value, 5000);
        }
    }
};
std::wstring Wide(const std::string& text) {
    if (text.empty()) return {};
    int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0);
    if (!size) throw std::runtime_error("invalid UTF-8 in CyInstaller output");
    std::wstring out(size_t(size), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), out.data(), size);
    return out;
}
std::wstring Diagnostic(const char* text) noexcept {
    try { return Wide(text); } catch (...) { return L"CyInstaller returned an unreadable diagnostic"; }
}
std::wstring WinError(const wchar_t* operation, DWORD code = GetLastError()) {
    wchar_t* buffer = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, code, 0, reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
    std::wstring message = std::wstring(operation) + L" (" + std::to_wstring(code) + L")";
    if (buffer) { message += L": "; message += buffer; LocalFree(buffer); }
    return message;
}
Json ReadJson(const std::filesystem::path& file) {
    if (std::filesystem::file_size(file) > 256 * 1024) throw std::runtime_error("CyInstaller record too large");
    std::ifstream input(file, std::ios::binary);
    if (!input) throw std::runtime_error("cannot read CyInstaller record");
    return Json::parse(input);
}
bool SamePath(const std::filesystem::path& a, const std::filesystem::path& b) {
    std::error_code error;
    return std::filesystem::equivalent(a, b, error) && !error;
}
Result Error(std::wstring message, int code = -1) {
    Result result;
    result.code = code;
    result.message = std::move(message);
    return result;
}
bool Launch(const std::filesystem::path& executable, const std::vector<std::wstring>& arguments,
            HANDLE& process, std::wstring& error) {
    auto command = cyinstall::detail::command_line(executable, arguments);
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION child{};
    DWORD flags = CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP | CREATE_BREAKAWAY_FROM_JOB;
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, flags, nullptr,
                        executable.parent_path().c_str(), &startup, &child)) {
        command = cyinstall::detail::command_line(executable, arguments);
        if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE,
                            flags & ~CREATE_BREAKAWAY_FROM_JOB, nullptr, executable.parent_path().c_str(), &startup, &child)) {
            error = WinError(L"CyInstaller UI");
            return false;
        }
    }
    CloseHandle(child.hThread);
    process = child.hProcess;
    return true;
}
} // namespace

std::filesystem::path ModuleDirectory() { return cyinstall::module_dir(); }
std::wstring QuoteArgument(const std::wstring& argument) { return cyinstall::detail::quote(argument); }
Installation Inspect(const std::filesystem::path& root, bool development) {
    Installation result;
    result.root = root;
    if (development) { result.mode = Mode::Development; return result; }
    try {
        auto engine = root / L"_cyinstall";
        if (!std::filesystem::exists(engine)) return result;
        result.mode = Mode::NeedsRepair;
        auto receipt = ReadJson(engine / L"app-install.json");
        if (receipt.at("schema_version") != 1 || receipt.at("app_id") != kAppId)
            throw std::runtime_error("unexpected CyInstaller application identity or protocol");
        auto recorded = std::filesystem::path(Wide(receipt.at("install_dir").get<std::string>()));
        auto config = std::filesystem::path(Wide(receipt.at("paths").at("config").get<std::string>()));
        if (receipt.value("portable", false)) {
            const auto marker = ReadJson(engine / L"portable.json");
            if (recorded != L"." || marker.at("portable_format") != 1 || marker.at("app_id") != kAppId ||
                config.generic_wstring() != L"UserData/config")
                throw std::runtime_error("invalid portable CyInstaller record");
            const auto base = std::filesystem::canonical(root);
            if (std::filesystem::weakly_canonical(engine) != base / L"_cyinstall" ||
                std::filesystem::weakly_canonical(root / config) != base / config)
                throw std::runtime_error("redirected portable CyInstaller paths");
            config = base / config;
        } else if (!recorded.is_absolute() || !SamePath(root, recorded) || !config.is_absolute()) {
            throw std::runtime_error("invalid CyInstaller installation or configuration directory");
        }
        result.config = std::move(config);
        auto manifest = ReadJson(engine / L"cyinstaller.json");
        if (manifest.at("app").at("id") != kAppId) throw std::runtime_error("unexpected CyInstaller manifest identity");
        for (const auto* name : {L"cyinstall.exe", L"cyinstall-ui.exe"})
            if (!std::filesystem::is_regular_file(engine / name)) throw std::runtime_error("incomplete _cyinstall directory");
        result.mode = Mode::Managed;
    } catch (const std::exception& error) {
        result.mode = Mode::NeedsRepair;
        result.error = Diagnostic(error.what());
    }
    return result;
}
LaunchArguments ParseLaunchArguments(const std::vector<std::wstring>& arguments) {
    LaunchArguments result;
    bool literal = false;
    for (size_t index = 0; index < arguments.size(); ++index) {
        const auto& value = arguments[index];
        if (!literal && value == L"--") { literal = true; continue; }
        if (!literal && value == L"--cy-updated-from") {
            if (index + 1 == arguments.size() || !result.updatedFrom.empty()) { result.valid = false; return result; }
            result.updatedFrom = arguments[++index];
            if (result.updatedFrom.empty() || result.updatedFrom.front() == L'-') { result.valid = false; return result; }
        } else if (result.image.empty()) result.image = value;
        // Preserve the old first-image behavior for Explorer multi-file launches.
    }
    return result;
}
Result ParseResult(std::string_view output, int exitCode) {
    Result result;
    result.code = exitCode;
    std::istringstream lines{std::string(output)};
    std::string line;
    Json last;
    try {
        while (std::getline(lines, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            auto event = Json::parse(line, nullptr, false);
            if (event.is_object() && event.value("type", "") == "result") last = std::move(event);
        }
        if (!last.is_object() || last.at("v") != 1 || !last.at("code").is_number_integer() || last.at("code") != exitCode)
            return Error(L"CyInstaller: missing, incompatible or inconsistent result event", exitCode);
        result.json = last.dump();
        result.valid = true;
        result.status = last.value("status", std::string{});
        if (last.contains("latest_version") && last["latest_version"].is_string()) result.version = Wide(last["latest_version"].get<std::string>());
        if (last.contains("message") && last["message"].is_string()) result.message = Wide(last["message"].get<std::string>());
        result.offline = last.value("offline", false);
        result.cached = last.value("cached", false);
        if (last.contains("value") && last["value"].is_boolean()) result.automatic = last["value"].get<bool>();
        if (exitCode != 0 && exitCode != 100 && exitCode != 102 && exitCode != 103 && result.message.empty())
            result.message = L"CyInstaller error " + std::to_wstring(exitCode);
    } catch (const std::exception& error) {
        return Error(L"CyInstaller protocol: " + Diagnostic(error.what()), exitCode);
    }
    return result;
}
Result Run(const Installation& installation, const std::vector<std::wstring>& arguments, std::stop_token stop, DWORD timeoutMs) {
    if (installation.mode != Mode::Managed) return Error(L"A valid CyInstaller installation is required", 11);
    const auto executable = installation.root / L"_cyinstall" / L"cyinstall.exe";
    SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
    HANDLE read = nullptr, write = nullptr;
    if (!CreatePipe(&read, &write, &security, 0)) return Error(WinError(L"CyInstaller pipe"));
    Handle readEnd(read), writeEnd(write);
    SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
    Handle input(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &security, OPEN_EXISTING, 0, nullptr));
    if (input.value == INVALID_HANDLE_VALUE) return Error(WinError(L"CyInstaller input"));
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<unsigned char> attributes(size);
    auto* list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributes.data());
    if (!InitializeProcThreadAttributeList(list, 1, 0, &size)) return Error(WinError(L"CyInstaller handles"));
    HANDLE inherited[] = {write, input.value};
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = input.value;
    startup.StartupInfo.hStdOutput = startup.StartupInfo.hStdError = write;
    startup.lpAttributeList = list;
    if (!UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited, sizeof(inherited), nullptr, nullptr)) {
        auto error = WinError(L"CyInstaller handle inheritance");
        DeleteProcThreadAttributeList(list);
        return Error(std::move(error));
    }
    std::vector<std::wstring> all{L"--json", L"--no-elevate"};
    all.insert(all.end(), arguments.begin(), arguments.end());
    auto command = cyinstall::detail::command_line(executable, all);
    PROCESS_INFORMATION child{};
    BOOL created = CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, TRUE,
                                   CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr,
                                   executable.parent_path().c_str(), &startup.StartupInfo, &child);
    const DWORD launchError = GetLastError();
    DeleteProcThreadAttributeList(list);
    if (!created) return Error(WinError(L"CyInstaller CLI", launchError));
    QueryProcess process(child.hProcess);
    Handle thread(child.hThread);
    CloseHandle(writeEnd.value); writeEnd.value = nullptr;
    const ULONGLONG began = GetTickCount64();
    std::string output;
    for (;;) {
        if (stop.stop_requested() || GetTickCount64() - began > timeoutMs) {
            TerminateProcess(process.value, 6); // only our CLI query/config child; never the detached update UI
            WaitForSingleObject(process.value, 5000);
            return Error(stop.stop_requested() ? L"CyInstaller request cancelled" : L"CyInstaller request timed out", 6);
        }
        DWORD available = 0;
        if (!PeekNamedPipe(read, nullptr, 0, nullptr, &available, nullptr)) {
            if (GetLastError() != ERROR_BROKEN_PIPE) return Error(WinError(L"CyInstaller output"));
            if (WaitForSingleObject(process.value, 20) == WAIT_OBJECT_0) break;
        } else if (available) {
            char buffer[8192]; DWORD received = 0;
            if (!ReadFile(read, buffer, std::min<DWORD>(available, sizeof(buffer)), &received, nullptr)) return Error(WinError(L"CyInstaller read"));
            if (output.size() + received > kMaxOutput) {
                TerminateProcess(process.value, 6); WaitForSingleObject(process.value, 5000);
                return Error(L"CyInstaller output limit exceeded");
            }
            output.append(buffer, received);
            continue;
        } else if (WaitForSingleObject(process.value, 20) == WAIT_OBJECT_0) {
            DWORD finalBytes = 0;
            if (!PeekNamedPipe(read, nullptr, 0, nullptr, &finalBytes, nullptr) || !finalBytes) break;
        }
    }
    DWORD code = 1;
    if (!GetExitCodeProcess(process.value, &code)) return Error(WinError(L"CyInstaller exit status"));
    return ParseResult(output, int(code));
}
Client::Client(std::filesystem::path root, bool development) : m_installation(Inspect(root, development)) {}
Client::~Client() { Stop(); }
void Client::RequireRepair(std::wstring error) { m_installation.mode = Mode::NeedsRepair; m_installation.error = std::move(error); }
bool Client::WindowRunning() {
    if (m_window && WaitForSingleObject(m_window, 0) == WAIT_OBJECT_0) { CloseHandle(m_window); m_window = nullptr; }
    return m_window != nullptr;
}
bool Client::Busy() { return m_busy || WindowRunning(); }
void Client::Finish() { if (m_worker.joinable()) m_worker.join(); m_busy = false; }
void Client::Stop() {
    if (m_worker.joinable()) { m_worker.request_stop(); m_worker.join(); }
    m_busy = false;
    if (m_window) { CloseHandle(m_window); m_window = nullptr; }
}
bool Client::Begin(Operation operation, HWND target, UINT message, bool automatic, bool importPreferences) {
    if (m_installation.mode != Mode::Managed || Busy()) return false;
    m_busy = true;
    try {
        m_worker = std::jthread([this, operation, target, message, automatic, importPreferences](std::stop_token stop) {
            auto completion = std::make_unique<Result>();
            try {
                std::vector<std::wstring> arguments;
                switch (operation) {
                case Operation::Startup: arguments = {L"startup"}; break;
                case Operation::Preferences: arguments = {L"config", L"get", L"auto_check"}; break;
                case Operation::Confirm: arguments = {L"confirm"}; break;
                case Operation::CheckManual: arguments = {L"check"}; break;
                case Operation::CheckAutomatic: arguments = {L"check", L"--auto"}; break;
                case Operation::SetAutomatic: arguments = {L"config", L"set", L"auto_check", automatic ? L"true" : L"false"}; break;
                }
                *completion = Run(m_installation, arguments, stop);
                if (operation == Operation::Preferences && completion->Ok()) {
                    if (importPreferences) {
                        *completion = Run(m_installation, {L"config", L"set", L"auto_check", automatic ? L"true" : L"false"}, stop);
                        completion->preferencesImported = completion->Ok();
                    }
                    if (completion->Ok()) {
                        bool imported = completion->preferencesImported;
                        *completion = Run(m_installation, {L"config", L"get", L"auto_check"}, stop);
                        completion->preferencesImported = imported && completion->Ok();
                    }
                }
                if (operation == Operation::SetAutomatic) completion->automatic = automatic;
            } catch (const std::exception& error) { *completion = Error(Diagnostic(error.what())); }
            completion->operation = operation;
            if (!stop.stop_requested() && PostMessageW(target, message, 0, reinterpret_cast<LPARAM>(completion.get()))) completion.release();
        });
    } catch (...) { m_busy = false; return false; }
    return true;
}
bool Client::OpenWindow(bool startup, const std::wstring& image, std::wstring& error, std::wstring_view language) {
    if (m_installation.mode != Mode::Managed) { error = L"A valid CyInstaller installation is required"; return false; }
    if (Busy()) { error = L"A CyInstaller operation is already running"; return false; }
    std::vector<std::wstring> arguments = startup ? std::vector<std::wstring>{L"startup"} : std::vector<std::wstring>{L"update", L"ui"};
    arguments.insert(arguments.begin(), {L"--lang", language == L"fr" ? L"fr" : L"en"});
    arguments.insert(arguments.end(), {L"--wait-pid", std::to_wstring(GetCurrentProcessId()), L"--relaunch"});
    if (!image.empty()) arguments.insert(arguments.end(), {L"--relaunch-args", QuoteArgument(image)});
    return Launch(m_installation.root / L"_cyinstall" / L"cyinstall-ui.exe", arguments, m_window, error);
}
} // namespace cyupdate
