#include "application.hpp"
#include "entry.hpp"
#include <winrt/base.h>

int entry(int, char *[])
{
    try
    {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        auto cleanup = wil::scope_exit([] { winrt::uninit_apartment(); });
        return ezi::Application::GetInstance().Run();
    }
    catch (const std::exception &e)
    {
        MessageBoxW(nullptr, utf8ToUtf16(e.what()).c_str(), L"EziApp", MB_ICONERROR);
        return 1;
    }
}
