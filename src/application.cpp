#include "application.hpp"
#include "platform.hpp"
#include "policy.hpp"
#include "window.hpp"

#if OS(WINDOWS)
#include <shlwapi.h>
#include <windows.h>
#endif
#include "dialog.hpp"
#include "ezienv.hpp"
#include "resource.hpp"
#include "tray.hpp"

namespace ezi
{
Application::Application()
{
    const auto &env = EziEnv::GetInstance();
    String key = utf16ToUtf8(env.DataDir().filename().wstring());
    windowClassName = "EziWindowClass_" + key;
    if (CFGRES<bool>("application.singleInstance", false))
    {
        instanceLock.reset(CreateMutexA(nullptr, FALSE, ("EziAppSingleInstanceMutex_" + key).c_str()));
        if (!instanceLock)
            throw std::runtime_error("Cannot create application mutex");
        if (GetLastError() == ERROR_ALREADY_EXISTS)
        {
            if (HWND hwnd = FindWindowA(windowClassName.c_str(), nullptr))
            {
                ShowWindow(hwnd, IsIconic(hwnd) ? SW_RESTORE : SW_SHOW);
                SetForegroundWindow(hwnd);
            }
            exiting = true;
            return;
        }
    }
    if (Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr) != Gdiplus::Ok)
        throw std::runtime_error("Cannot initialize GDI+");
}
Application::~Application()
{
    windows.clear();
    if (gdiplusToken)
        Gdiplus::GdiplusShutdown(gdiplusToken);
}
Application &Application::GetInstance()
{
    static Application instance;
    return instance;
}

int Application::Run()
{
    if (exiting)
        return 0;
    Webview::GetInstance().CreateEnv();
    MSG msg{};
    int status;
    while ((status = GetMessage(&msg, nullptr, 0, 0)) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    windows.clear();
    Webview::GetInstance().Shutdown();
    return status < 0 ? 1 : static_cast<int>(msg.wParam);
}

Window &Application::CrtWindowByOption(const Object &options)
{
    if (confirming || exiting)
        throw std::runtime_error("Application closing");
    auto src = at<String>(options, "src", "index.html");
    if (!IsLocalEntry(src))
        throw std::runtime_error("Window entry must be a local relative path");
    auto window = std::make_shared<Window>(options);
    window->SetUrl(EziEnv::GetInstance().Origin() + src);
    Webview::GetInstance().CreateController(*window);
    windows.push_back(window);
    return *window;
}

void Application::Remove(Window &window)
{
    if (windows.front().get() == &window && !IsIconic(window.GetWinId()))
    {
        const auto &config = Resource::GetInstance().GetConfig();
        if (config.contains("window") && config["window"].contains("position") &&
            config["window"]["position"] == "remembered")
            EziEnv::GetInstance().SetRememberedWindowPosition(window.GetPosition());
    }
    auto keepAlive = window.shared_from_this();
    std::erase(windows, keepAlive);
    keepAlive->Dispose();
}

void Application::RequestClose(WinId id)
{
    if (confirming || exiting)
        return;
    auto &window = GetWindowById(id);
    confirming = true;
    const bool close = window.ConfirmClose();
    if (close)
        Remove(window);
    confirming = false;
    if (!close)
        return;
    if (windows.empty())
        Exit(0);
    else
        ExitIfNoVisibleWindow();
}
Window &Application::GetWindowById(WinId id)
{
    for (auto &win : windows)
        if (win->GetWinId() == id)
            return *win;
    throw std::runtime_error("Window not found");
}
String Application::GetWindowClassName()
{
    return windowClassName;
}
WindowList &Application::GetWindowList()
{
    return windows;
}

int Application::Exit(int code)
{
    if (confirming || exiting)
        return code;
    // No window or tray icon is destroyed before all windows have agreed.
    confirming = true;
    for (auto &win : windows)
    {
        if (!win->ConfirmClose())
        {
            confirming = false;
            win->Show();
            return code;
        }
    }
    confirming = false;
    exiting = true;
    while (!windows.empty())
        Remove(*windows.back());
    PostQuitMessage(code);
    return code;
}

void Application::ExitIfNoVisibleWindow(bool deferred)
{
    if (exiting || confirming || Tray::GetInstance().IsShown())
        return;
    for (const auto &win : windows)
        if (win->IsVisible())
            return;
    // Don't tear down COM/WebView in a WebMessageReceived callback.
    if (!deferred)
        Exit(0);
    else if (!windows.empty())
        PostMessageW(windows.front()->GetWinId(), WM_APP + 17, 0, 0);
}

SystemVersion Application::GetSystemVersion()
{
    SystemVersion version = {0, 0, 0};
#if OS(WINDOWS)
    typedef LONG NTSTATUS;
    typedef NTSTATUS(WINAPI * RtlGetVersionPtr)(PRTL_OSVERSIONINFOW);

    HMODULE hMod = ::GetModuleHandleW(L"ntdll.dll");
    if (hMod)
    {
        RtlGetVersionPtr fxPtr = (RtlGetVersionPtr)::GetProcAddress(hMod, "RtlGetVersion");
        if (fxPtr != nullptr)
        {
            RTL_OSVERSIONINFOW osInfo = {0};
            osInfo.dwOSVersionInfoSize = sizeof(osInfo);
            if (0x00000000 == fxPtr(&osInfo))
            {
                version.major = static_cast<int>(osInfo.dwMajorVersion);
                version.minor = static_cast<int>(osInfo.dwMinorVersion);
                version.build = static_cast<int>(osInfo.dwBuildNumber);
            }
        }
    }
#endif
    return version;
}

} // namespace ezi