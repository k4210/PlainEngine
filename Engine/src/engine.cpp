#include "engine.h"
#include "log.h"
#include "consoleVariables.h"

#include <thread>

using namespace PlainEngine;

void Engine::ConfigLogsUnsafe(const Config& config)
{
    config.forEachSection("log"_id, [](StringId name, const Config::Section& section)
        {
            const auto* record = section.findRecord("priority"_id);
            if (!record)
                return;

            const int* integerValue = std::get_if<int>(&record->value);
            if (!integerValue)
                return;

            const LogPriority prio = static_cast<LogPriority>(*integerValue);
            LogSettings::SetMinimalPriorityUnsafe(name, prio);
        });
}

void Engine::initialize()
{
    _config = Config::Read("config");
    ConsoleVariableManager::Get().useConfig(_config);
    ConfigLogsUnsafe(_config);

    _renderer = CreateRenderer();
    if (!_renderer)
    {
		Error("Engine"_id, "Failed to create renderer");
        return;
    }

    _window = MakeWindow(*this, {1280, 720, false});
    if (!_window)
    {
        Error("Engine"_id, "Failed to create window");
        return;
    }

    _window->setWindowText("PlainEngine");
    const auto [width, height] = _window->resolution();
    _renderer->initialize(
        _window->nativeHandle(),
        width,
        height);
    Info("Window"_id,
        "Window initialized: handle={}, size={}x{}, fullscreen={}",
        _window->nativeHandle(), width, height, _window->fullscreen());

    _isWindowRunning = true;
}

void Engine::loop()
{
    while (_isWindowRunning)
    {
        _window->tick();
        _renderer->tick();
        std::this_thread::yield();
    }
}

void Engine::onInit()
{
    Info("Window"_id, "Window initialized");
}

void Engine::onDestroy()
{
    Info("Window"_id, "Window destroyed");
     _renderer->cleanup();
    _isWindowRunning = false;
}

void Engine::onResize(std::uint32_t width, std::uint32_t height)
{
    Info("Window"_id, "Window resized: {}x{}", width, height);
    _renderer->onResize(width, height);
}

void Engine::onMinimize()
{
    Info("Window"_id, "Window minimized");
    _renderer->onMinimize();
}

void Engine::onRestore()
{
    Info("Window"_id, "Window restored");
    _renderer->onRestore();
}

void Engine::onFullscreenChange(bool fullscreen)
{
    Info("Window"_id, "Window fullscreen changed: {}", fullscreen);
}

void Engine::onKeyDown(std::uint8_t key)
{
    Info("Window"_id, "Key down: {}", key);
}

void Engine::onKeyUp(std::uint8_t key)
{
    Info("Window"_id, "Key up: {}", key);
}

void Engine::onMouseMove(std::int32_t x, std::int32_t y)
{
    Log("Window"_id, "Mouse moved: {}, {}", x, y);
}

void Engine::onMouseButton(std::uint8_t button, bool isDown)
{
    Info("Window"_id, "Mouse button {} {}", button,
        isDown ? "down" : "up");
}