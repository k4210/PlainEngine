#include <gtest/gtest.h>
#include "renderer.h"

TEST(RendererTests, GoogleTestRuns)
{
    SUCCEED();
}

TEST(RendererTests, CreateRenderer)
{
    std::unique_ptr<PlainEngine::IRenderer> renderer =
        PlainEngine::IRenderer::CreateRenderer();
    EXPECT_NE(renderer, nullptr);
}
