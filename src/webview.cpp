#include "webview.hpp"
#include "application.hpp"
#include "print.hpp"
#include "window.hpp"
#include <winuser.h>

#if OS(WINDOWS)
#include "WebView2EnvironmentOptions.h"
#include <WebView2.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <windows.h>
#include <wrl.h>
#pragma comment(lib, "shlwapi.lib")
using namespace Microsoft::WRL;
#endif

#include "bridge.hpp"
#include "dialog.hpp"
#include "ezienv.hpp"
#include "resource.hpp"
#include "utils.hpp"

namespace ezi
{
std::wstring GetMimeType(const std::wstring &uri)
{
    static const std::unordered_map<std::wstring, std::wstring> mimeMap = {
        {L".html", L"text/html"},    {L".js", L"text/javascript"},    {L".css", L"text/css"},
        {L".png", L"image/png"},     {L".jpg", L"image/jpeg"},        {L".jpeg", L"image/jpeg"},
        {L".webp", L"image/webp"},   {L".wasm", L"application/wasm"}, {L".woff2", L"font/woff2"},
        {L".svg", L"image/svg+xml"}, {L".json", L"application/json"},
    };

    auto ext = PathFindExtensionW(uri.c_str());
    auto it = mimeMap.find(ext);

    if (it != mimeMap.end())
    {
        return it->second;
    }

    return L"text/plain";
}

#if OS(WINDOWS)
void Webview::CreateEnv()
{
    const auto profile = EziEnv::GetInstance().DataDir() / L"WebView2";
    auto envHandler = [this](HRESULT result, ICoreWebView2Environment *created) -> HRESULT {
        try
        {
            if (FAILED(result) || !created)
                throw std::runtime_error("Cannot initialize WebView2");
            env = created;
            auto options = Resource::GetInstance().GetConfig().value("window", Object::object());
            Application::GetInstance().CrtWindowByOption(options).Show();
        }
        catch (const std::exception &e)
        {
            MessageBoxW(nullptr, utf8ToUtf16(e.what()).c_str(), L"EziApp", MB_ICONERROR);
            PostQuitMessage(1);
        }
        return S_OK;
    };
    auto hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, profile.c_str(), nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(envHandler).Get());
    if (FAILED(hr))
    {
        auto code = HRESULT_CODE(hr);
        println("CreateCoreWebView2EnvironmentWithOptions failed,code:", code);
        std::string msg;
        switch (code)
        {
        case 298:
            msg = "运行环境需要Webview2组件，请下载并安装。";
            break;

        default:
            msg = "应用启动失败，错误码：" + std::to_string(code);
            break;
        }
        MessageBox(nullptr, utf8ToGbk(msg).c_str(), "错误", MB_OK | MB_ICONERROR);
        throw std::runtime_error("WebView2 runtime is unavailable");
    }
}
#endif

#if OS(WINDOWS)
namespace
{
using WeakWindow = std::weak_ptr<Window>;
String BootstrapScript(const Window &window, ICoreWebView2Environment *env)
{
    wil::unique_cotaskmem_string version;
    if (FAILED(env->get_BrowserVersionString(&version)) || !version)
        throw std::runtime_error("Missing WebView2 version");
    const auto os = Application::GetInstance().GetSystemVersion();
    Json info = {
        {"EziVersion", EZI_VERSION},
        {"BuildType", BUILDTYPE(DEBUG) ? "Debug" : "Release"},
        {"BuildDate", __DATE__ " " __TIME__},
        {"Platform", "windows"},
        {"EziGitHash", GIT_HASH},
        {"OSVersion", std::to_string(os.major) + "." + std::to_string(os.minor) + "." + std::to_string(os.build)},
        {"WebViewVersion", utf16ToUtf8(version.get())}};
    String accent = window.GetAccentColor();
    if (accent == "system")
        accent = Utils::ColorRefToHex(Utils::GetAccentColor());
    String script = "window.Ezi=" + info.dump() + ";document.addEventListener('DOMContentLoaded',()=>{";
    script += "document.body.style.setProperty('--ezi-accent-color'," + Json(accent).dump() + ");";
    if (!window.Color().empty())
        script += "document.body.style.backgroundColor=" + Json(window.Color()).dump() + ";";
    if (window.Theme() != "system")
        script += "document.documentElement.style.colorScheme=" + Json(window.Theme()).dump() + ";";
    if (window.IgnoreKeyboard())
        script += "for(const e of ['keydown','keyup','keypress','beforeinput']) "
                  "window.addEventListener(e,x=>{x.preventDefault();x.stopImmediatePropagation()},true);";
    return script + "},{once:true});";
}
void RestrictNavigation(const View &view)
{
    EventRegistrationToken tokenNavigationStarting{};
    if (FAILED(view->add_NavigationStarting(
            Callback<ICoreWebView2NavigationStartingEventHandler>([](ICoreWebView2 *,
                                                                     ICoreWebView2NavigationStartingEventArgs *args)
                                                                      -> HRESULT {
                wil::unique_cotaskmem_string target;
                if (FAILED(args->get_Uri(&target)) || !target ||
                    !EziEnv::GetInstance().IsLocal(utf16ToUtf8(target.get())))
                    args->put_Cancel(TRUE);
                return S_OK;
            }).Get(),
            &tokenNavigationStarting)))
        throw std::runtime_error("Cannot register NavigationStarting");
}
void RegisterResources(const View &view)
{
    std::wstring filter = (L"https://" + utf8ToUtf16(CFGRES<String>("application.package", "com.ezi.app")) + L"/*");
    if (FAILED(view->AddWebResourceRequestedFilter(filter.c_str(), COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL)))
        throw std::runtime_error("Cannot register local resources");

    // 资源请求拦截
    EventRegistrationToken tokenWebResourceRequested{};
    if (FAILED(view->add_WebResourceRequested(
            Callback<ICoreWebView2WebResourceRequestedEventHandler>([](ICoreWebView2 *sender,
                                                                       ICoreWebView2WebResourceRequestedEventArgs *args)
                                                                        -> HRESULT {
                wil::com_ptr<ICoreWebView2WebResourceRequest> request;
                args->get_Request(&request);
                wil::unique_cotaskmem_string uri;
                if (!request || FAILED(request->get_Uri(&uri)) || !uri)
                    return E_FAIL;
                String url = utf16ToUtf8(uri.get());
                println("WebResourceRequested", url);

                if (auto suffix = url.find_first_of("?#"); suffix != String::npos)
                    url.erase(suffix);
                std::vector<uint8_t> assetsBinarys;
                try
                {
                    assetsBinarys = Resource::GetInstance().GetAssetData(url);
                }
                catch (...)
                {
                    return E_FAIL;
                }

                wil::com_ptr<ICoreWebView2WebResourceResponse> response;
                auto environment = Webview::GetInstance().GetEnv();
                if (!environment)
                    return E_FAIL;
                if (assetsBinarys.size() > 0)
                {
                    std::wstring mime = GetMimeType(utf8ToUtf16(url));
                    wil::com_ptr<IStream> stream;
                    stream.attach(SHCreateMemStream(assetsBinarys.data(), static_cast<UINT>(assetsBinarys.size())));
                    if (!stream)
                        return E_OUTOFMEMORY;
                    environment->CreateWebResourceResponse(stream.get(), 200, L"OK", (L"Content-Type: " + mime).c_str(),
                                                           &response);
                }
                else
                {
                    environment->CreateWebResourceResponse(nullptr, 404, L"Not Found", nullptr, &response);
                }

                if (!response)
                    return E_FAIL;
                args->put_Response(response.get());
                return S_OK;
            }).Get(),
            &tokenWebResourceRequested)))
        throw std::runtime_error("Cannot register WebResourceRequested");
}
void RegisterDialogs(const View &view, WeakWindow weak)
{
    // 脚本弹窗处理
    EventRegistrationToken tokenScriptDialogOpening{};
    if (FAILED(view->add_ScriptDialogOpening(
            Callback<ICoreWebView2ScriptDialogOpeningEventHandler>(
                [weak](ICoreWebView2 *sender, ICoreWebView2ScriptDialogOpeningEventArgs *args) -> HRESULT {
                    wil::unique_cotaskmem_string message;
                    if (FAILED(args->get_Message(&message)) || !message)
                        return S_OK;

                    COREWEBVIEW2_SCRIPT_DIALOG_KIND kind;
                    if (FAILED(args->get_Kind(&kind)))
                        return S_OK;

                    auto current = weak.lock();
                    if (!current || !current->GetWinId())
                        return S_OK;
                    auto dialog = Dialog(current->GetWinId(), current->GetTitle());

                    switch (kind)
                    {
                    case COREWEBVIEW2_SCRIPT_DIALOG_KIND_ALERT:
                        dialog.Alert(utf16ToUtf8(message.get()));
                        break;
                    case COREWEBVIEW2_SCRIPT_DIALOG_KIND_CONFIRM: {
                        bool result = dialog.Confirm(utf16ToUtf8(message.get()));
                        if (result)
                        {
                            args->Accept();
                        }
                        break;
                    }
                    case COREWEBVIEW2_SCRIPT_DIALOG_KIND_PROMPT: {
                        // prompt() is unsupported; cancel instead of accepting an invented answer.
                        break;
                    }
                    case COREWEBVIEW2_SCRIPT_DIALOG_KIND_BEFOREUNLOAD: {
                        // 在WndProc中处理
                        break;
                    }
                    default:
                        dialog.Alert(utf16ToUtf8(message.get()));
                        break;
                    }

                    return S_OK;
                })
                .Get(),
            &tokenScriptDialogOpening)))
        throw std::runtime_error("Cannot register ScriptDialogOpening");
}
void RegisterPermissions(const View &view)
{
    // 权限请求处理
    EventRegistrationToken tokenPermissionRequested{};
    if (FAILED(view->add_PermissionRequested(
            Callback<ICoreWebView2PermissionRequestedEventHandler>([](ICoreWebView2 *sender,
                                                                      ICoreWebView2PermissionRequestedEventArgs *args)
                                                                       -> HRESULT {
                static const std::map<COREWEBVIEW2_PERMISSION_KIND, String> permissionMap = {
                    {COREWEBVIEW2_PERMISSION_KIND_UNKNOWN_PERMISSION, "未知权限"},
                    {COREWEBVIEW2_PERMISSION_KIND_MICROPHONE, "使用麦克风"},
                    {COREWEBVIEW2_PERMISSION_KIND_CAMERA, "使用摄像头"},
                    {COREWEBVIEW2_PERMISSION_KIND_GEOLOCATION, "获取地理位置"},
                    {COREWEBVIEW2_PERMISSION_KIND_NOTIFICATIONS, "显示通知"},
                    {COREWEBVIEW2_PERMISSION_KIND_OTHER_SENSORS, "访问其他传感器"},
                    {COREWEBVIEW2_PERMISSION_KIND_CLIPBOARD_READ, "读取剪贴板"},
                    {COREWEBVIEW2_PERMISSION_KIND_MULTIPLE_AUTOMATIC_DOWNLOADS, "多文件自动下载"},
                    {COREWEBVIEW2_PERMISSION_KIND_FILE_READ_WRITE, "文件读写访问"},
                    {COREWEBVIEW2_PERMISSION_KIND_AUTOPLAY, "自动播放媒体"},
                    {COREWEBVIEW2_PERMISSION_KIND_LOCAL_FONTS, "访问本地字体"},
                    {COREWEBVIEW2_PERMISSION_KIND_MIDI_SYSTEM_EXCLUSIVE_MESSAGES, "MIDI 系统独占消息"},
                    {COREWEBVIEW2_PERMISSION_KIND_WINDOW_MANAGEMENT, "窗口管理权限"}};

                args->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
                wil::com_ptr<ICoreWebView2PermissionRequestedEventArgs3> session;
                if (FAILED(args->QueryInterface(IID_PPV_ARGS(&session))) || FAILED(session->put_SavesInProfile(FALSE)))
                    return S_OK;
                COREWEBVIEW2_PERMISSION_KIND kind{};
                if (FAILED(args->get_PermissionKind(&kind)) || !permissionMap.contains(kind))
                    return S_OK;
                const auto &permissionName = permissionMap.at(kind);

                wil::unique_cotaskmem_string origin;
                if (kind != COREWEBVIEW2_PERMISSION_KIND_UNKNOWN_PERMISSION && SUCCEEDED(args->get_Uri(&origin)) &&
                    origin && EziEnv::GetInstance().IsLocal(utf16ToUtf8(origin.get())) &&
                    EziEnv::GetInstance().PermissionRequest(permissionName))
                {
                    args->put_State(COREWEBVIEW2_PERMISSION_STATE_ALLOW);
                }
                else
                {
                    args->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
                }
                return S_OK;
            }).Get(),
            &tokenPermissionRequested)))
        throw std::runtime_error("Cannot register PermissionRequested");
}
void RegisterNavigation(const View &view, WeakWindow weak)
{
    EventRegistrationToken tokenContentLoading{};
    if (FAILED(view->add_ContentLoading(Callback<ICoreWebView2ContentLoadingEventHandler>(
                                            [weak](ICoreWebView2 *, ICoreWebView2ContentLoadingEventArgs *) -> HRESULT {
                                                if (auto window = weak.lock())
                                                    window->ClearShortcuts();
                                                return S_OK;
                                            })
                                            .Get(),
                                        &tokenContentLoading)))
        throw std::runtime_error("Cannot register ContentLoading");
    // 导航结束处理
    EventRegistrationToken tokenNavigationCompleted{};
    if (FAILED(view->add_NavigationCompleted(
            Callback<ICoreWebView2NavigationCompletedEventHandler>(
                [weak](ICoreWebView2 *sender, ICoreWebView2NavigationCompletedEventArgs *args) -> HRESULT {
                    auto current = weak.lock();
                    if (!current || !current->GetWinId())
                        return S_OK;
                    if (current->GetStatus() == WindowStatus::Loading)
                    {
                        current->SetStatus(WindowStatus::Switching);
                    }
                    return S_OK;
                })
                .Get(),
            &tokenNavigationCompleted)))
        throw std::runtime_error("Cannot register NavigationCompleted");

    // 打开新链接处理
    EventRegistrationToken tokenNewWindowRequested{};
    if (FAILED(view->add_NewWindowRequested(
            Callback<ICoreWebView2NewWindowRequestedEventHandler>([weak](ICoreWebView2 *sender,
                                                                         ICoreWebView2NewWindowRequestedEventArgs *args)
                                                                      -> HRESULT {
                wil::unique_cotaskmem_string uri;
                args->put_Handled(TRUE);
                if (FAILED(args->get_Uri(&uri)) || !uri)
                    return S_OK;

                auto link = utf16ToUtf8(uri.get());
                args->put_Handled(TRUE);
                if (!link.starts_with("https://") && !link.starts_with("http://"))
                    return S_OK;
                auto permissionKey = "使用默认浏览器打开链接 " + utf16ToUtf8(uri.get());
                if (EziEnv::GetInstance().PermissionRequest(permissionKey))
                {
                    ShellExecuteW(nullptr, L"open", uri.get(), nullptr, nullptr, SW_SHOWNORMAL);
                }
                args->put_Handled(TRUE);
                return S_OK;
            }).Get(),
            &tokenNewWindowRequested)))
        throw std::runtime_error("Cannot register NewWindowRequested");
}
void ApplySettings(const View &view)
{
    // 浏览器窗口设置
    wil::com_ptr<ICoreWebView2Settings> settings;
    if (FAILED(view->get_Settings(&settings)) || !settings)
        throw std::runtime_error("No WebView2 settings");
#if BUILDTYPE(DEBUG)
    settings->put_AreDevToolsEnabled(true);
    settings->put_AreDefaultContextMenusEnabled(true);
    settings->put_AreDefaultScriptDialogsEnabled(false);
    settings->put_IsStatusBarEnabled(false);
    settings->put_IsZoomControlEnabled(false);
#else
    settings->put_AreDevToolsEnabled(false);
    settings->put_AreDefaultContextMenusEnabled(false);
    settings->put_AreDefaultScriptDialogsEnabled(false);
    settings->put_IsStatusBarEnabled(false);
    settings->put_IsZoomControlEnabled(false);
#endif

    wil::com_ptr<ICoreWebView2Settings5> settings5;
    if (SUCCEEDED(settings->QueryInterface(IID_PPV_ARGS(&settings5))))
    {
        wil::unique_cotaskmem_string currentUA;
        if (FAILED(settings5->get_UserAgent(&currentUA)) || !currentUA)
            return;
        std::wstring eziAppUA = std::wstring(currentUA.get()) + L" EziApp/" +
                                utf8ToUtf16(String(EZI_VERSION) + " " + CFGRES<String>("application.name", "EziApp") +
                                            "/" + CFGRES<String>("application.version", "1.0.0"));
        settings5->put_UserAgent(eziAppUA.c_str());
    }
}
} // namespace
void Webview::CreateController(Window &owner)
{
    auto weak = owner.weak_from_this();
    auto controllerHandler = [this, weak](HRESULT result, ICoreWebView2Controller *controller) -> HRESULT {
        auto alive = weak.lock();
        if (!alive || !alive->GetWinId())
        {
            if (controller)
                controller->Close();
            return S_OK;
        }
        auto &window = *alive;
        if (FAILED(result) || !controller)
        {
            MessageBoxW(window.GetWinId(), L"Cannot create WebView2 controller", L"EziApp", MB_ICONERROR);
            window.Close();
            return S_OK;
        }
        try
        {
            wil::com_ptr<ICoreWebView2Controller2> controller2 = nullptr;
            if (SUCCEEDED(controller->QueryInterface(IID_PPV_ARGS(&controller2))))
            {
                COREWEBVIEW2_COLOR bgColor = {0, 255, 255, 255};
                controller2->put_DefaultBackgroundColor(bgColor);
            }

            View view;
            if (FAILED(controller->get_CoreWebView2(&view)) || !view)
                throw std::runtime_error("No WebView2 view");
            window.SetController(controller);
            window.SetView(view);
            RestrictNavigation(view);
            auto injectScript = BootstrapScript(window, env.get());
            RegisterResources(view);
            RegisterDialogs(view, weak);
            RegisterPermissions(view);
            RegisterNavigation(view, weak);
            ApplySettings(view);
            controller->put_IsVisible(FALSE);
            Bridge::GetInstance().ExposeTo(view, window.GetWinId());
            const auto hr = view->AddScriptToExecuteOnDocumentCreated(
                utf8ToUtf16(injectScript).c_str(),
                Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>([weak](HRESULT code,
                                                                                                  LPCWSTR) -> HRESULT {
                    if (auto w = weak.lock(); w && w->GetWinId())
                    {
                        if (FAILED(code) || FAILED(w->GetView()->Navigate(utf8ToUtf16(w->GetUrl()).c_str())))
                            w->Close();
                    }
                    return S_OK;
                }).Get());
            if (FAILED(hr))
                throw std::runtime_error("Cannot initialize application scripts");
        }
        catch (const std::exception &e)
        {
            MessageBoxW(window.GetWinId(), utf8ToUtf16(e.what()).c_str(), L"EziApp", MB_ICONERROR);
            window.Close();
        }
        return S_OK;
    };
    if (!env || FAILED(env->CreateCoreWebView2Controller(
                    owner.GetWinId(),
                    Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(controllerHandler).Get())))
        throw std::runtime_error("Cannot start WebView2 controller");
}
#endif

Env Webview::GetEnv()
{
    return this->env;
}

void Webview::Shutdown()
{
    this->env.reset();
}

Webview &Webview::GetInstance()
{
    static Webview instance;
    return instance;
}
} // namespace ezi