#include "abstractWindow.h"

#include "log.h"

#include <windows.h>
#include <windowsx.h>

#include <limits>
#include <string>

#pragma comment(lib, "User32.lib")

namespace PlainEngine
{
    namespace
    {
        constexpr wchar_t kWindowClassName[] = L"PlainEngineWindow";

        class Win32Window final : public IAbstractWindow
        {
        public:
            explicit Win32Window(IWindowCallbacks& callbacks)
                : _callbacks(callbacks)
            {
            }

            ~Win32Window() override
            {
                destroy();
            }

            bool create(WindowSetup setup)
            {
                if (setup.width == 0 ||
                    setup.height == 0 ||
                    setup.width > static_cast<std::uint32_t>(
                        (std::numeric_limits<LONG>::max)()) ||
                    setup.height > static_cast<std::uint32_t>(
                        (std::numeric_limits<LONG>::max)()))
                {
                    Error("window"_id, "Invalid window dimensions: {}x{}",
                        setup.width, setup.height);
                    return false;
                }

                _fullscreen = setup.fullscreen;
                _windowedStyle = WS_OVERLAPPEDWINDOW;
                RECT windowedBounds{
                    0,
                    0,
                    static_cast<LONG>(setup.width),
                    static_cast<LONG>(setup.height)};
                if (!AdjustWindowRectEx(
                    &windowedBounds, _windowedStyle, FALSE, 0))
                {
                    Error("window"_id, "AdjustWindowRectEx failed: {}",
                        GetLastError());
                    return false;
                }

                const HINSTANCE instance = GetModuleHandleW(nullptr);
                if (!registerWindowClass(instance))
                    return false;

                const DWORD style = setup.fullscreen ? WS_POPUP : _windowedStyle;
                RECT bounds = windowedBounds;
                int x = CW_USEDEFAULT;
                int y = CW_USEDEFAULT;

                if (setup.fullscreen)
                {
                    POINT primaryMonitorOrigin{};
                    const HMONITOR monitor = MonitorFromPoint(
                        primaryMonitorOrigin,
                        MONITOR_DEFAULTTOPRIMARY);
                    MONITORINFO monitorInfo{sizeof(MONITORINFO)};
                    if (!GetMonitorInfoW(monitor, &monitorInfo))
                    {
                        Error("window"_id, "GetMonitorInfoW failed: {}",
                            GetLastError());
                        return false;
                    }

                    bounds = monitorInfo.rcMonitor;
                    x = bounds.left;
                    y = bounds.top;

                    const int windowedWidth =
                        windowedBounds.right - windowedBounds.left;
                    const int windowedHeight =
                        windowedBounds.bottom - windowedBounds.top;
                    _windowedBounds = {
                        monitorInfo.rcWork.left +
                            (monitorInfo.rcWork.right -
                                monitorInfo.rcWork.left - windowedWidth) / 2,
                        monitorInfo.rcWork.top +
                            (monitorInfo.rcWork.bottom -
                                monitorInfo.rcWork.top - windowedHeight) / 2,
                        0,
                        0};
                    _windowedBounds.right =
                        _windowedBounds.left + windowedWidth;
                    _windowedBounds.bottom =
                        _windowedBounds.top + windowedHeight;
                }
                else
                {
                    _windowedBounds = bounds;
                }

                const int width = bounds.right - bounds.left;
                const int height = bounds.bottom - bounds.top;
                _handle = CreateWindowExW(
                    0,
                    kWindowClassName,
                    L"",
                    style,
                    x,
                    y,
                    width,
                    height,
                    nullptr,
                    nullptr,
                    instance,
                    this);
                if (!_handle)
                {
                    Error("window"_id, "CreateWindowExW failed: {}",
                        GetLastError());
                    return false;
                }

                if (!setup.fullscreen &&
                    !GetWindowRect(_handle, &_windowedBounds))
                {
                    Error("window"_id, "GetWindowRect failed: {}", GetLastError());
                }

                RECT clientBounds{};
                if (!GetClientRect(_handle, &clientBounds))
                {
                    Error("window"_id, "GetClientRect failed: {}", GetLastError());
                    destroy();
                    return false;
                }

                _initialized = true;
                _width = static_cast<std::uint32_t>(
                    clientBounds.right - clientBounds.left);
                _height = static_cast<std::uint32_t>(
                    clientBounds.bottom - clientBounds.top);
                _callbacks.onInit();

                if (_handle)
                {
                    ShowWindow(_handle, SW_SHOW);
                    UpdateWindow(_handle);
                }

                return true;
            }

            void tick() override
            {
                MSG message{};
                while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
                {
                    if (message.message == WM_QUIT)
                    {
                        PostQuitMessage(static_cast<int>(message.wParam));
                        break;
                    }

                    TranslateMessage(&message);
                    DispatchMessageW(&message);
                }
            }

            void destroy() override
            {
                if (!_handle)
                    return;

                if (!DestroyWindow(_handle))
                {
                    Error("window"_id, "DestroyWindow failed: {}", GetLastError());
                }
            }

            void setWindowText(std::string_view text) override
            {
                if (!_handle)
                    return;

                if (text.size() > static_cast<std::size_t>(
                    (std::numeric_limits<int>::max)()))
                {
                    Error("window"_id, "Window title is too long");
                    return;
                }

                const int textLength = static_cast<int>(text.size());
                int wideLength = 0;
                if (!text.empty())
                {
                    wideLength = MultiByteToWideChar(
                        CP_UTF8,
                        MB_ERR_INVALID_CHARS,
                        text.data(),
                        textLength,
                        nullptr,
                        0);
                    if (wideLength == 0)
                    {
                        Error("window"_id, "Window title is not valid UTF-8: {}",
                            GetLastError());
                        return;
                    }
                }

                std::wstring wideText(static_cast<std::size_t>(wideLength), L'\0');
                if (wideLength != 0 &&
                    MultiByteToWideChar(
                        CP_UTF8,
                        MB_ERR_INVALID_CHARS,
                        text.data(),
                        textLength,
                        wideText.data(),
                        wideLength) == 0)
                {
                    Error("window"_id, "Converting window title failed: {}",
                        GetLastError());
                    return;
                }

                if (!SetWindowTextW(_handle, wideText.c_str()))
                {
                    Error("window"_id, "SetWindowTextW failed: {}", GetLastError());
                }
            }

            void setFullscreen(bool fullscreen) override
            {
                if (!_handle || fullscreen == _fullscreen)
                    return;

                RECT currentBounds{};
                if (!GetWindowRect(_handle, &currentBounds))
                {
                    Error("window"_id, "GetWindowRect failed: {}", GetLastError());
                    return;
                }

                SetLastError(ERROR_SUCCESS);
                const LONG_PTR originalStyle =
                    GetWindowLongPtrW(_handle, GWL_STYLE);
                if (originalStyle == 0 && GetLastError() != ERROR_SUCCESS)
                {
                    Error("window"_id, "GetWindowLongPtrW failed: {}",
                        GetLastError());
                    return;
                }

                RECT targetBounds{};
                HWND insertAfter = HWND_NOTOPMOST;
                DWORD targetStyle = _windowedStyle;
                if (fullscreen)
                {
                    const HMONITOR monitor = MonitorFromWindow(
                        _handle, MONITOR_DEFAULTTONEAREST);
                    MONITORINFO monitorInfo{sizeof(MONITORINFO)};
                    if (!GetMonitorInfoW(monitor, &monitorInfo))
                    {
                        Error("window"_id, "GetMonitorInfoW failed: {}",
                            GetLastError());
                        return;
                    }

                    targetBounds = monitorInfo.rcMonitor;
                    insertAfter = HWND_TOPMOST;
                    _windowedBounds = currentBounds;
                    targetStyle = static_cast<DWORD>(
                        (originalStyle & ~static_cast<LONG_PTR>(
                            WS_OVERLAPPEDWINDOW)) |
                        static_cast<LONG_PTR>(WS_POPUP));
                }
                else
                {
                    targetBounds = _windowedBounds;
                }

                if (!setWindowStyle(targetStyle))
                {
                    Error("window"_id, "SetWindowLongPtrW failed: {}",
                        GetLastError());
                    return;
                }

                if (!SetWindowPos(
                    _handle,
                    insertAfter,
                    targetBounds.left,
                    targetBounds.top,
                    targetBounds.right - targetBounds.left,
                    targetBounds.bottom - targetBounds.top,
                    SWP_FRAMECHANGED | SWP_NOOWNERZORDER | SWP_NOACTIVATE))
                {
                    const DWORD error = GetLastError();
                    setWindowStyle(originalStyle);
                    SetWindowPos(
                        _handle,
                        fullscreen ? HWND_NOTOPMOST : HWND_TOPMOST,
                        currentBounds.left,
                        currentBounds.top,
                        currentBounds.right - currentBounds.left,
                        currentBounds.bottom - currentBounds.top,
                        SWP_FRAMECHANGED | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
                    Error("window"_id, "SetWindowPos failed: {}", error);
                    return;
                }

                _fullscreen = fullscreen;
                _callbacks.onFullscreenChange(fullscreen);
            }

            NativeHandle nativeHandle() const override
            {
                return reinterpret_cast<NativeHandle>(_handle);
            }

            bool fullscreen() const override
            {
                return _fullscreen;
            }

            std::pair<std::uint32_t, std::uint32_t> resolution() const override
            {
                return {_width, _height};
            }

        private:
            bool setWindowStyle(LONG_PTR style) const
            {
                SetLastError(ERROR_SUCCESS);
                const LONG_PTR previousStyle =
                    SetWindowLongPtrW(_handle, GWL_STYLE, style);
                return previousStyle != 0 || GetLastError() == ERROR_SUCCESS;
            }

            static bool registerWindowClass(HINSTANCE instance)
            {
                WNDCLASSEXW windowClass{};
                windowClass.cbSize = sizeof(WNDCLASSEXW);
                windowClass.lpfnWndProc = &windowProcedure;
                windowClass.hInstance = instance;
                windowClass.hCursor = LoadCursorW(
                    nullptr, MAKEINTRESOURCEW(32512));
                windowClass.lpszClassName = kWindowClassName;

                if (RegisterClassExW(&windowClass) != 0)
                    return true;

                const DWORD error = GetLastError();
                if (error == ERROR_CLASS_ALREADY_EXISTS)
                    return true;

                Error("window"_id, "RegisterClassExW failed: {}", error);
                return false;
            }

            static LRESULT CALLBACK windowProcedure(
                HWND handle,
                UINT message,
                WPARAM wParam,
                LPARAM lParam)
            {
                auto* window = reinterpret_cast<Win32Window*>(
                    GetWindowLongPtrW(handle, GWLP_USERDATA));

                if (message == WM_NCCREATE)
                {
                    const auto* createStruct =
                        reinterpret_cast<const CREATESTRUCTW*>(lParam);
                    window = static_cast<Win32Window*>(createStruct->lpCreateParams);
                    if (!window)
                        return FALSE;

                    SetLastError(ERROR_SUCCESS);
                    const LONG_PTR previousValue = SetWindowLongPtrW(
                        handle,
                        GWLP_USERDATA,
                        reinterpret_cast<LONG_PTR>(window));
                    if (previousValue == 0 && GetLastError() != ERROR_SUCCESS)
                        return FALSE;

                    window->_handle = handle;
                }

                if (!window)
                    return DefWindowProcW(handle, message, wParam, lParam);

                return window->handleMessage(handle, message, wParam, lParam);
            }

            LRESULT handleMessage(
                HWND handle,
                UINT message,
                WPARAM wParam,
                LPARAM lParam)
            {
                switch (message)
                {
                case WM_SIZE:
                    if (_initialized)
                    {
                        if (wParam == SIZE_MINIMIZED)
                        {
                            if (!_isMinimized)
                            {
                                _isMinimized = true;
                                _callbacks.onMinimize();
                            }
                            return 0;
                        }

                        if (_isMinimized)
                        {
                            _isMinimized = false;
                            _callbacks.onRestore();
                            if (!_handle)
                                return 0;
                        }

                        _width = static_cast<std::uint32_t>(LOWORD(lParam));
                        _height = static_cast<std::uint32_t>(HIWORD(lParam));
                        _callbacks.onResize(_width, _height);
                    }
                    return 0;
                case WM_KEYDOWN:
                case WM_SYSKEYDOWN:
                    _callbacks.onKeyDown(static_cast<std::uint8_t>(wParam));
                    break;
                case WM_KEYUP:
                case WM_SYSKEYUP:
                    _callbacks.onKeyUp(static_cast<std::uint8_t>(wParam));
                    break;
                case WM_MOUSEMOVE:
                    _callbacks.onMouseMove(
                        GET_X_LPARAM(lParam),
                        GET_Y_LPARAM(lParam));
                    return 0;
                case WM_LBUTTONDOWN:
                    _callbacks.onMouseButton(0, true);
                    return 0;
                case WM_LBUTTONUP:
                    _callbacks.onMouseButton(0, false);
                    return 0;
                case WM_RBUTTONDOWN:
                    _callbacks.onMouseButton(1, true);
                    return 0;
                case WM_RBUTTONUP:
                    _callbacks.onMouseButton(1, false);
                    return 0;
                case WM_MBUTTONDOWN:
                    _callbacks.onMouseButton(2, true);
                    return 0;
                case WM_MBUTTONUP:
                    _callbacks.onMouseButton(2, false);
                    return 0;
                case WM_XBUTTONDOWN:
                    _callbacks.onMouseButton(
                        HIWORD(wParam) == XBUTTON1 ? 3 : 4,
                        true);
                    return TRUE;
                case WM_XBUTTONUP:
                    _callbacks.onMouseButton(
                        HIWORD(wParam) == XBUTTON1 ? 3 : 4,
                        false);
                    return TRUE;
                case WM_CLOSE:
                    destroy();
                    return 0;
                case WM_DESTROY:
                    if (!_destroyed)
                    {
                        _destroyed = true;
                        _callbacks.onDestroy();
                    }
                    return 0;
                case WM_NCDESTROY:
                {
                    const LRESULT result = DefWindowProcW(
                        handle, message, wParam, lParam);
                    SetWindowLongPtrW(handle, GWLP_USERDATA, 0);
                    _handle = nullptr;
                    return result;
                }
                default:
                    break;
                }

                return DefWindowProcW(handle, message, wParam, lParam);
            }

            IWindowCallbacks& _callbacks;
            HWND _handle = nullptr;
            RECT _windowedBounds{};
            DWORD _windowedStyle = WS_OVERLAPPEDWINDOW;
            std::uint32_t _width = 0;
            std::uint32_t _height = 0;
            bool _fullscreen = false;
            bool _initialized = false;
            bool _isMinimized = false;
            bool _destroyed = false;
        };
    }

    std::unique_ptr<IAbstractWindow> MakeWindow(
        IWindowCallbacks& callbacks,
        WindowSetup setup)
    {
        auto window = std::make_unique<Win32Window>(callbacks);
        if (!window->create(setup))
            return nullptr;

        return window;
    }
}
