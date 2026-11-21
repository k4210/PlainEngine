#pragma once

#include <cstdint>
#include <memory>

namespace PlainEngine
{
    class IRenderer
    {
    public:
        virtual ~IRenderer() = default;

        virtual void initialize(
            std::uintptr_t nativeHandle,
            std::uint32_t width,
            std::uint32_t height) = 0;
        virtual void tick() = 0;
        virtual void cleanup() = 0;
        virtual void onResize(std::uint32_t width, std::uint32_t height) = 0;
        virtual void onMinimize() = 0;
        virtual void onRestore() = 0;
    };

    std::unique_ptr<IRenderer> CreateRenderer();
}
