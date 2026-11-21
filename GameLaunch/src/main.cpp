#include "abstractWindow.h"
#include "engine.h"
#include "log.h"

#include <memory>
#include <thread>

namespace
{
    class GameWindowCallbacks final : public PlainEngine::IWindowCallbacks
    {
    public:
        void onInit(
            PlainEngine::NativeHandle handle,
            std::uint32_t width,
            std::uint32_t height,
            bool fullscreen) override
        {
            Info("Window"_id,
                "Initialized: handle={}, size={}x{}, fullscreen={}",
                handle, width, height, fullscreen);
        }

        void onDestroy() override
        {
            Info("Window"_id, "Destroyed");
            _isRunning = false;
        }

        void onResize(std::uint32_t width, std::uint32_t height) override
        {
            Info("Window"_id, "Resized: {}x{}", width, height);
        }

        void onMinimize() override
        {
            Info("Window"_id, "Minimized");
        }

        void onRestore() override
        {
            Info("Window"_id, "Restored");
        }

        void onFullscreenChange(bool fullscreen) override
        {
            Info("Window"_id, "Fullscreen changed: {}", fullscreen);
        }

        void onKeyDown(std::uint8_t key) override
        {
            Info("Window"_id, "Key down: {}", key);
        }

        void onKeyUp(std::uint8_t key) override
        {
            Info("Window"_id, "Key up: {}", key);
        }

        void onMouseMove(std::int32_t x, std::int32_t y) override
        {
            Log("Window"_id, "Mouse moved: {}, {}", x, y);
        }

        void onMouseButton(std::uint8_t button, bool isDown) override
        {
            Info("Window"_id, "Mouse button {} {}", button,
                isDown ? "down" : "up");
        }

        bool isRunning() const
        {
            return _isRunning;
        }

    private:
        bool _isRunning = true;
    };
}

int main()
{
    PlainEngine::Engine engine;
    engine.initialize();

    GameWindowCallbacks callbacks;
    std::unique_ptr<PlainEngine::IAbstractWindow> window =
        PlainEngine::MakeWindow(callbacks, {1280, 720, false});
    if (!window)
        return 1;

    while (callbacks.isRunning())
    {
        window->tick();
        std::this_thread::yield();
    }

    return 0;
}
