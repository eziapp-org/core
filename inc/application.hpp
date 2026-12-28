#pragma once
#include "ezienv.hpp"
#include "json.hpp"
#include "platform.hpp"
#include <memory>
#include <vector>
#include <wil/resource.h>

#if OS(WINDOWS)
#include <gdiplus.h>
#pragma comment(lib, "Gdiplus.lib")
#endif

namespace ezi
{
struct SystemVersion
{
    int major;
    int minor;
    int build;
};

class Webview;
class Window;

typedef std::vector<std::shared_ptr<Window>> WindowList;
typedef HWND WinId;

class Application
{
  private:
    WindowList windows;
    bool confirming = false;
    wil::unique_handle instanceLock;
    void Remove(Window &window);
    bool exiting = false;
    ULONG_PTR gdiplusToken{};
    String windowClassName;

    Gdiplus::GdiplusStartupInput gdiplusStartupInput;

  private:
    Application();
    Application(const Application &) = delete;
    Application &operator=(const Application &) = delete;
    ~Application();

  public:
    Window &CrtWindowByOption(const Object &options);
    void RequestClose(WinId winId);
    Window &GetWindowById(WinId winId);
    WindowList &GetWindowList();
    SystemVersion GetSystemVersion();
    String GetWindowClassName();

  public:
    static Application &GetInstance();

    int Run();
    int Exit(int code);

    void ExitIfNoVisibleWindow(bool deferred = true);
};
} // namespace ezi
