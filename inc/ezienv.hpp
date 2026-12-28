#pragma once
#include "json.hpp"
#include <filesystem>
#include <optional>
#include <unordered_set>

namespace ezi
{
struct Position
{
    int x;
    int y;
};

class EziEnv
{
  public:
    static EziEnv &GetInstance();
    const std::filesystem::path &DataDir() const
    {
        return dataDir;
    }
    const String &Origin() const
    {
        return origin;
    }
    bool IsLocal(const String &url) const
    {
        return url.starts_with(origin);
    }
    std::optional<Position> GetRememberedWindowPosition() const;
    void SetRememberedWindowPosition(Position pos) const noexcept;
    bool PermissionRequest(const String &permissionName);

  private:
    EziEnv();
    std::filesystem::path dataDir;
    String origin;
    std::unordered_set<String> granted;
};
} // namespace ezi
