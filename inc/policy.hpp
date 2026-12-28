#pragma once
#include <cstdint>
#include <string_view>
namespace ezi
{
inline bool ValidPackage(std::string_view name)
{
    if (name.empty() || name.size() > 120 || !name.contains('.'))
        return false;
    while (!name.empty())
    {
        const auto dot = name.find('.');
        const auto label = name.substr(0, dot);
        if (label.empty() || label.size() > 63 || label.front() < 'a' || label.front() > 'z' || label.back() == '-' ||
            label.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != name.npos)
            return false;
        if (dot == name.npos)
            return true;
        name.remove_prefix(dot + 1);
    }
    return false;
}
inline bool ValidInstance(std::wstring_view code)
{
    if (code.size() != 38 || code.front() != L'{' || code.back() != L'}')
        return false;
    for (size_t i = 1; i < 37; ++i)
    {
        if (i == 9 || i == 14 || i == 19 || i == 24)
        {
            if (code[i] != L'-')
                return false;
        }
        else if (!(code[i] >= L'0' && code[i] <= L'9') && !(code[i] >= L'A' && code[i] <= L'F'))
            return false;
    }
    return true;
}
inline bool ValidDevOrigin(std::string_view url)
{
    if ((!url.starts_with("http://localhost:") && !url.starts_with("http://127.0.0.1:")) || !url.ends_with('/'))
        return false;
    url.remove_prefix(url.find(':', 7) + 1);
    url.remove_suffix(1);
    if (url.empty() || url.size() > 5 || url.front() == '0')
        return false;
    unsigned port = 0;
    for (char digit : url)
    {
        if (digit < '0' || digit > '9')
            return false;
        port = port * 10 + (digit - '0');
    }
    return port <= 65535;
}
inline bool IsLocalEntry(std::string_view src)
{
    return !src.empty() && !src.starts_with('/') && src.find_first_of(":\\\r\n") == src.npos;
}
inline bool FitsResource(uint64_t total, uint64_t offset, uint64_t bytes)
{
    return offset <= total && bytes <= total - offset;
}
} // namespace ezi
