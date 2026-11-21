#include "engine.h"
#include "log.h"

int main()
{
    PlainEngine::Engine engine;
    engine.initialize();
    engine.loop();

    return 0;
}
