#pragma once
#include <windows.h>
#include <filesystem>
#include <memory>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

// Process adapter only. CyInstaller owns discovery, trust, downloads and file changes.
namespace cyupdate {
inline constexpr char kAppId[] = "mrmybal.cyimgview";
enum class Mode { Managed, Unmanaged, NeedsRepair, Development };
enum class Operation { Startup, Preferences, Confirm, CheckManual, CheckAutomatic, SetAutomatic };
struct Installation {
    Mode mode = Mode::Unmanaged;
    std::filesystem::path root, config;
    std::wstring error;
};
struct Result {
    Operation operation = Operation::CheckManual;
    int code = -1;
    bool valid = false, offline = false, cached = false;
    bool automatic = true, preferencesImported = false;
    std::wstring version, message;
    std::string json, status;
    bool Ok() const { return valid && code == 0; }
    bool Available() const { return valid && (code == 100 || code == 102); }
};
struct LaunchArguments {
    std::wstring image, updatedFrom;
    bool valid = true;
};
std::filesystem::path ModuleDirectory();
Installation Inspect(const std::filesystem::path& root, bool development = false);
LaunchArguments ParseLaunchArguments(const std::vector<std::wstring>& arguments);
std::wstring QuoteArgument(const std::wstring& argument);
Result ParseResult(std::string_view output, int exitCode);
Result Run(const Installation& installation, const std::vector<std::wstring>& arguments,
           std::stop_token stop = {}, DWORD timeoutMs = 180000);
class Client {
public:
    explicit Client(std::filesystem::path root, bool development);
    ~Client();
    const Installation& State() const { return m_installation; }
    void RequireRepair(std::wstring error);
    bool Busy();
    bool WindowRunning();
    bool Begin(Operation operation, HWND target, UINT message, bool automatic = true, bool importPreferences = false);
    void Finish();
    void Stop();
    bool OpenWindow(bool startup, const std::wstring& image, std::wstring& error, std::wstring_view language = L"en");
private:
    Installation m_installation;
    std::jthread m_worker;
    bool m_busy = false;
    HANDLE m_window = nullptr;
};
} // namespace cyupdate
