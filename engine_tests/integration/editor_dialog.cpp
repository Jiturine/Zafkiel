#include "editor/Function/UI/EditorDialogs.h"
#include <SDL3/SDL.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <chrono>
#include <thread>
#include <sys/wait.h>
#include <unistd.h>

using namespace Zafkiel;

namespace
{
// 只查找本测试创建的确认框，不向用户的其他窗口发送输入。
::Window FindDialog(Display *display, ::Window root, Atom titleAtom, int depth = 0)
{
    Atom type;
    int format;
    unsigned long count, remaining;
    unsigned char *title = nullptr;
    XGetWindowProperty(display, root, titleAtom, 0, 128, False, AnyPropertyType,
        &type, &format, &count, &remaining, &title);
    const bool match = title && format == 8 &&
        std::string_view(reinterpret_cast<char *>(title), count) == "未保存的场景";
    if (title) XFree(title);
    if (match) return root;
    if (depth == 5) return 0;
    ::Window returnedRoot, parent, *children = nullptr;
    unsigned int childCount;
    if (!XQueryTree(display, root, &returnedRoot, &parent, &children, &childCount)) return 0;
    ::Window found = 0;
    for (unsigned int i = 0; i < childCount && !found; ++i)
        found = FindDialog(display, children[i], titleAtom, depth + 1);
    if (children) XFree(children);
    return found;
}

void SendKey(Display *display, ::Window window, KeySym key)
{
    XEvent event{};
    event.xkey.display = display;
    event.xkey.window = window;
    event.xkey.root = DefaultRootWindow(display);
    event.xkey.keycode = XKeysymToKeycode(display, key);
    event.type = KeyPress;
    XSendEvent(display, window, False, KeyPressMask, &event);
    event.type = KeyRelease;
    XSendEvent(display, window, False, KeyReleaseMask, &event);
}

bool CheckDialog(SDL_Window *parent, UnsavedDecision expected)
{
    auto *probe = XOpenDisplay(nullptr);
    if (!probe) return false;
    const bool otherDialogOpen = FindDialog(probe, DefaultRootWindow(probe), XInternAtom(probe, "_NET_WM_NAME", False)) != 0;
    XCloseDisplay(probe);
    if (otherDialogOpen)
    {
        Log::Error("Another unsaved dialog is already open; refusing to send test input");
        return false;
    }
    Log::Info("Checking unsaved dialog decision {}", static_cast<int>(expected));
    // 输入模拟使用独立进程，兼容内部会 fork 的旧版 SDL，避免复制另一线程持有的 Xlib 锁。
    const auto input = fork();
    if (input == -1) return false;
    if (input == 0)
    {
        auto *display = XOpenDisplay(nullptr);
        if (!display) _exit(1);
        const auto title = XInternAtom(display, "_NET_WM_NAME", False);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        bool sent = false;
        while (std::chrono::steady_clock::now() < deadline)
        {
            const auto window = FindDialog(display, DefaultRootWindow(display), title);
            XWindowAttributes attributes;
            if (window && XGetWindowAttributes(display, window, &attributes) && attributes.map_state == IsViewable)
            {
                if (expected == UnsavedDecision::Discard)
                {
                    // 三个等宽按钮中间的是“丢弃”；不改变正式弹窗的默认键配置。
                    XEvent event{};
                    event.xbutton.display = display;
                    event.xbutton.window = window;
                    event.xbutton.button = Button1;
                    event.xbutton.x = attributes.width / 2;
                    event.xbutton.y = attributes.height * 3 / 4;
                    event.type = ButtonPress;
                    XSendEvent(display, window, False, ButtonPressMask, &event);
                    event.type = ButtonRelease;
                    XSendEvent(display, window, False, ButtonReleaseMask, &event);
                }
                else SendKey(display, window, expected == UnsavedDecision::Save ? XK_Return : XK_Escape);
                XFlush(display);
                sent = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        XCloseDisplay(display);
        _exit(sent ? 0 : 1);
    }
    const auto actual = ShowUnsavedSceneDialog(parent);
    // 与正常主循环一样继续处理 SDL 事件，送出复用连接上的窗口销毁请求。
    SDL_PumpEvents();
    int status = 0;
    const bool sent = waitpid(input, &status, 0) == input && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    // X11 窗口销毁通知异步到达，等本次窗口消失后再检查下一次弹窗。
    probe = XOpenDisplay(nullptr);
    if (!probe) return false;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    bool closed = false;
    do
    {
        closed = !FindDialog(probe, DefaultRootWindow(probe), XInternAtom(probe, "_NET_WM_NAME", False));
        if (!closed) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    } while (!closed && std::chrono::steady_clock::now() < deadline);
    if (!closed) Log::Error("Test dialog did not close");
    XCloseDisplay(probe);
    Log::Info("Unsaved dialog returned {}, input process status {}", static_cast<int>(actual), status);
    return sent && closed && actual == expected;
}
}

int main(int argc, char **argv)
{
    if (argc != 2 || (std::string_view(argv[1]) != "x11" && std::string_view(argv[1]) != "wayland,x11")) return 1;
    XInitThreads();
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, argv[1]);
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    const std::string_view expectedDriver = std::string_view(argv[1]) == "x11" ? "x11" : "wayland";
    if (SDL_GetCurrentVideoDriver() != expectedDriver)
    {
        Log::Error("Expected video driver {} is not available", expectedDriver);
        SDL_Quit();
        return 1;
    }
    auto *parent = SDL_CreateWindow("Zafkiel dialog regression fixture", 320, 200, 0);
    // 驱动偏好必须在初始化前设置；Wayland 弹窗不可用时允许 SDL 回退到 X11。
    Log::Info("Native dialog fixture: SDL {}, video driver {}", SDL_GetVersion(), SDL_GetCurrentVideoDriver());
    const bool passed = parent && CheckDialog(parent, UnsavedDecision::Cancel) &&
        CheckDialog(parent, UnsavedDecision::Discard) && CheckDialog(parent, UnsavedDecision::Save) &&
        CheckDialog(nullptr, UnsavedDecision::Cancel);
    SDL_DestroyWindow(parent);
    SDL_Quit();
    if (passed) Log::Info("Native unsaved dialog regression passed: {} parent, cancel/discard/save and unparented fallback", argv[1]);
    return passed ? 0 : 1;
}
