#include "bridge.hpp"
#include "ezienv.hpp"
#include "print.hpp"
#include "shortcut.hpp"
#include "terminal.hpp"
#include "tray.hpp"
#include "windowm.hpp"

#if OS(WINDOWS)
#include <wrl.h>
using namespace Microsoft::WRL;
#endif

namespace ezi
{
void Bridge::ExposeTo(View &view, WinId winId)
{
    static bool mounted = false;
    if (!mounted)
    {
        mounted = true;
        windowm::Mount();
#if BUILDTYPE(DEBUG)
        terminal::Mount();
#endif
        tray::Mount();
        shortcut::Mount();
    }

    EventRegistrationToken token{};
    if (FAILED(view->add_WebMessageReceived(
            Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                [this, winId](ICoreWebView2 *sender, ICoreWebView2WebMessageReceivedEventArgs *args) -> HRESULT {
                    wil::unique_cotaskmem_string source, message;
                    try
                    {
                        if (FAILED(args->get_Source(&source)) || !source ||
                            !EziEnv::GetInstance().IsLocal(utf16ToUtf8(source.get())))
                            return S_OK;
                        if (FAILED(args->get_WebMessageAsJson(&message)) || !message)
                            return E_INVALIDARG;
                        auto request = Json::parse(utf16ToUtf8(message.get()));
                        auto id = request.at("id").get<String>();
                        Json response{{"id", id}};
                        try
                        {
                            auto input = request.at("args");
                            if (!input.is_object())
                                throw std::invalid_argument("Object expected");
                            input["senderWinId"] = std::to_string(reinterpret_cast<uintptr_t>(winId));
                            response["result"] = Call(request.at("func").get<String>(), input);
                        }
                        catch (const std::exception &e)
                        {
                            response["result"] = {{"error", e.what()}};
                        }
                        return sender->PostWebMessageAsJson(utf8ToUtf16(response.dump()).c_str());
                    }
                    catch (...)
                    {
                        return E_INVALIDARG;
                    }
                })
                .Get(),
            &token)))
        throw std::runtime_error("Cannot register bridge");
}

Json Bridge::Call(String func, Json args)
{
    auto it = functions.find(func);
    Json result;
    if (it != functions.end() && it->second)
    {
        result = it->second(args);
    }
    else
    {
        throw std::runtime_error("Function not found: " + func);
    }

    return result;
}

Bridge &Bridge::GetInstance()
{
    static Bridge instance;
    return instance;
}
void Bridge::Register(String name, Function func)
{
    functions[name] = func;
}
} // namespace ezi