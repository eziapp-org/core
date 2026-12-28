#pragma once
#include "ezienv.hpp"
#include "platform.hpp"
#include <string>
#if OS(WINDOWS)
#include <WebView2.h>
#include <gdiplus.h>
#include <wil/com.h>
#endif
#include "json.hpp"
#include "webview.hpp"
#include <functional>
#include <memory>

namespace ezi
{

enum class BackgroundMode
{
    opaque,
    transparent,
    mica,
    acrylic
};

enum class WindowStatus
{
    Loading,
    Switching,
    Ready,
    Error,
    Destroyed,
};

struct Size
{
    int width;
    int height;
};

struct Splash
{
    wil::com_ptr<IStream> stream;
    std::unique_ptr<Gdiplus::Image> image;

    float width;
    float height;
    float alpha;
};

class Window : public std::enable_shared_from_this<Window>
{
  private:
    String title;
    String url;
    WinId winId{};
    Controller controller;
    View view;
    WindowStatus status;
    String accentColor;
    Splash splash;
    Size minSize{100, 100};
    bool ignoreKeyboard = false;
    bool ignoreMouse = false;
    String backgroundColor;
    String theme = "system";
    std::unordered_set<int> shortcuts;
    bool movable{true};
    bool isBorderless{false};

    std::function<bool()> onCloseCallback;

    BackgroundMode backgroundMode = BackgroundMode::opaque;

  public:
    explicit Window(const Object &options);
    ~Window();
    void Dispose();
    void RegisterShortcut(int id, UINT modifiers, UINT vk);
    void UnregisterShortcut(int id);
    void ClearShortcuts();
    bool ConfirmClose();
    const String &Color() const
    {
        return backgroundColor;
    }
    const String &Theme() const
    {
        return theme;
    }
    bool IgnoreKeyboard() const
    {
        return ignoreKeyboard;
    }

  public:
    void ExecuteScript(String script);

  public:
    String GetUrl() const;
    WinId GetWinId() const;
    WindowStatus GetStatus() const;
    Controller GetController();
    View GetView();
    float GetWidth() const;
    float GetHeight() const;
    float GetScaleFactor() const;
    String GetTitle() const;
    String GetAccentColor() const;
    Splash &GetSplash();

    BackgroundMode GetBackgroundMode() const;
    Size GetSize() const;
    Size GetMinSize() const;
    Position GetPosition() const;

    std::function<bool()> &GetOnCloseCallback();

  public:
    void SetController(Controller controller);
    void SetView(View view);
    void SetStatus(WindowStatus status);
    void SetOnCloseCallback(std::function<bool()> callback);

  public:
    void SetUrl(String url);
    void SetTitle(String title);
    void SetCaptionColor(DWORD color);
    void SetBackgroundMode(BackgroundMode mode);
    void SetSize(Size size);
    void SetMinSize(Size size);
    void SetPosition(Position position);
    void SetMaximizable(bool enable);
    void SetMinimizable(bool enable);
    void SetMovable(bool enable);
    void SetResizable(bool enable);
    void SetFocusable(bool enable);
    void SetBorderless(bool enable);
    void SetAlwaysOnTop(bool enable);

  public:
    void Close();
    void Reload();
    void Focus();
    void Blur();
    void Minimize();
    void Maximize();
    void Restore();
    void Hide();
    void Show();
    void Drag();

  public:
    bool IsMaximizable();
    bool IsMaximized();
    bool IsMinimizable();
    bool IsMinimized();
    bool IsMovable();
    bool IsFocusable();
    bool IsFocused();
    bool IsVisible();
    bool IsBorderless();
};
} // namespace ezi