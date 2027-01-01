#pragma once

namespace BDGameControl
{
    void init();
    void poll();
    void update(float dt);
    bool usingFlycam();
    void updateFlycam(float dt);
    void shutdown();
}
