#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>

namespace PlainEngine
{
    using NativeHandle = std::uintptr_t;

    struct WindowSetup
    {
        std::uint32_t width;
        std::uint32_t height;
        bool fullscreen;
    };

    class IWindowCallbacks
    {
    public:
        virtual ~IWindowCallbacks() = default;

        virtual void onInit() = 0;
        virtual void onDestroy() = 0;
        virtual void onResize(std::uint32_t width, std::uint32_t height) = 0;
        virtual void onMinimize() = 0;
        virtual void onRestore() = 0;
        virtual void onFullscreenChange(bool fullscreen) = 0;
        virtual void onKeyDown(std::uint8_t key) = 0;
        virtual void onKeyUp(std::uint8_t key) = 0;
        virtual void onMouseMove(std::int32_t x, std::int32_t y) = 0;
        virtual void onMouseButton(std::uint8_t button, bool isDown) = 0;
    };

    class IAbstractWindow
    {
    public:
        virtual ~IAbstractWindow() = default;

        virtual void tick() = 0;
        virtual void destroy() = 0;
        virtual void setWindowText(std::string_view text) = 0;
        virtual void setFullscreen(bool fullscreen) = 0;
        virtual NativeHandle nativeHandle() const = 0;
        virtual bool fullscreen() const = 0;
        virtual std::pair<std::uint32_t, std::uint32_t> resolution() const = 0;
    };

    std::unique_ptr<IAbstractWindow> MakeWindow(
        IWindowCallbacks& callbacks,
        WindowSetup setup);
}
