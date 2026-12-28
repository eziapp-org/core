#include "utils.hpp"
#include <shellapi.h>
#include <wil/resource.h>

namespace ezi
{
namespace Utils
{

bool IsDarkMode()
{
    auto color = UISettings().GetColorValue(UIColorType::Background);
    bool isDark = (color.R + color.G + color.B) / 3 < 128;
    return isDark;
}

COLORREF GetAccentColor()
{
    auto accent = UISettings().GetColorValue(UIColorType::Accent);
    return RGB(accent.R, accent.G, accent.B);
}

std::string GetArg(std::string key)
{
#if COMPILER(MSVC)
    int argc = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv)
        return "";
    auto freeArgs = wil::scope_exit([&] { LocalFree(argv); });
    for (int i = 1; i + 1 < argc; ++i)
        if (utf16ToUtf8(argv[i]) == key)
            return utf16ToUtf8(argv[i + 1]);
#endif
    return "";
}

std::string ColorRefToHex(COLORREF color)
{
    char hex[8];
    std::snprintf(hex, sizeof(hex), "#%02X%02X%02X", GetRValue(color), GetGValue(color), GetBValue(color));
    return std::string(hex);
}

} // namespace Utils
} // namespace ezi