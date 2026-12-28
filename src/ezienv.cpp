#include "ezienv.hpp"
#include "dialog.hpp"
#include "policy.hpp"
#include "resource.hpp"
#include <fstream>
#include <shlobj.h>
#include <wil/resource.h>

namespace ezi
{
namespace fs = std::filesystem;
namespace
{
fs::path LocalRoot()
{
    wil::unique_cotaskmem_string dir;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &dir)))
        throw std::runtime_error("Cannot locate LocalAppData");
    return fs::path(dir.get()) / L"EziApp";
}

#if !BUILDTYPE(DEBUG)
// MSI owns registration. Never adopt a missing/corrupt registration based on a path alone.
std::wstring InstalledInstance(const String &package)
{
    const auto key = L"Software\\EziApp\\Installed\\" + utf8ToUtf16(package);
    auto read = [&](PCWSTR value) {
        wchar_t data[32768]{};
        DWORD bytes = sizeof(data);
        if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), value, RRF_RT_REG_SZ, nullptr, data, &bytes) != ERROR_SUCCESS)
            throw std::runtime_error("Missing registration. Repair the installation using the MSI.");
        return std::wstring(data);
    };
    wchar_t current[32768]{};
    const auto n = GetModuleFileNameW(nullptr, current, ARRAYSIZE(current));
    auto instance = read(L"Instance");
    if (!n || n >= ARRAYSIZE(current) || _wcsicmp(current, read(L"Executable").c_str()) || !ValidInstance(instance))
        throw std::runtime_error("This application is not running from its registered installation.");
    return instance;
}
#endif
} // namespace

EziEnv::EziEnv()
{
    auto package = CFGRES<String>("application.package", "");
    if (!ValidPackage(package))
        throw std::runtime_error("Invalid application.package");
#if BUILDTYPE(DEBUG)
    auto id = CFGRES<String>("application.devId", "");
    if (id.size() != 32 || id.find_first_not_of("0123456789abcdef") != String::npos)
        throw std::runtime_error("Missing project ID. Update @eziapp-org/builder.");
    dataDir = LocalRoot() / L"Dev" / id;
    origin = CFGRES<String>("application.devEntry", "");
    if (!ValidDevOrigin(origin))
        throw std::runtime_error("Expected a loopback Vite origin");
#else
    dataDir = LocalRoot() / L"Data" / InstalledInstance(package);
    origin = "https://" + package + "/";
#endif
    fs::create_directories(dataDir);
}

EziEnv &EziEnv::GetInstance()
{
    static EziEnv instance;
    return instance;
}

std::optional<Position> EziEnv::GetRememberedWindowPosition() const
{
    std::ifstream input(dataDir / L"window.json", std::ios::binary);
    if (!input)
        return {};
    auto j = Json::parse(input, nullptr, false);
    if (!j.is_object() || !j.contains("x") || !j.contains("y") || !j["x"].is_number_integer() ||
        !j["y"].is_number_integer())
        return {};
    return Position{j["x"].get<int>(), j["y"].get<int>()};
}

void EziEnv::SetRememberedWindowPosition(Position pos) const noexcept
{
    try
    {
        auto target = dataDir / L"window.json";
        auto temp = dataDir / (std::to_wstring(GetCurrentProcessId()) + L".tmp");
        std::ofstream stream(temp, std::ios::binary | std::ios::trunc);
        stream << Json{{"x", pos.x}, {"y", pos.y}};
        stream.close();
        if (!stream || !MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            DeleteFileW(temp.c_str());
    }
    catch (...)
    { /* Window placement must not prevent shutdown. */
    }
}

bool EziEnv::PermissionRequest(const String &name)
{
    if (name.empty())
        return false;
    if (granted.contains(name))
        return true;
    Dialog prompt(nullptr, CFGRES<String>("application.name", "EziApp"));
    auto result = prompt.PermissionRequest(name);
    if (result == PermissionResult::AlwaysAllow)
        granted.insert(name);
    return result == PermissionResult::AlwaysAllow || result == PermissionResult::AllowOnce;
}
} // namespace ezi
