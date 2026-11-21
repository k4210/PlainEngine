#pragma once

#include "config.h"
#include "abstractWindow.h"
#include "renderer.h"

#include <memory>

namespace PlainEngine
{
	class Engine : public IWindowCallbacks
    {
    public:
        void initialize();
        void loop();

    private:
    // IWindowCallbacks
        void onInit() override;
        void onDestroy() override;
        void onResize(std::uint32_t width, std::uint32_t height) override;
        void onMinimize() override;
        void onRestore() override;
        void onFullscreenChange(bool fullscreen) override;
        void onKeyDown(std::uint8_t key) override;
        void onKeyUp(std::uint8_t key) override;
        void onMouseMove(std::int32_t x, std::int32_t y) override;
        void onMouseButton(std::uint8_t button, bool isDown) override;

        static void ConfigLogsUnsafe(const Config& config);

        Config _config;
        std::unique_ptr<IAbstractWindow> _window;
        std::unique_ptr<IRenderer> _renderer;
        bool _isWindowRunning = false;
    };
}
