#include <BootHealth/BootHealth.h>

#include "fakes.h"

#include <cstdio>

namespace
{

void runSample()
{
    sample::InMemoryBootStateStore bootState;
    boothealth::BootLoopGuard guard(bootState, 3, 2);

    for(unsigned boot = 1; boot <= 3; ++boot) {
        const auto decision = guard.evaluate(false);
        SAMPLE_LOG("Unexpected boot %u: action=%u count=%u switches=%u\n", boot,
                    static_cast<unsigned>(decision.action), decision.state.bootCount,
                    decision.state.switchCount);
    }

    guard.markHealthy();
    SAMPLE_LOG("After healthy mark: count=%u switches=%u\n", bootState.state.bootCount,
                bootState.state.switchCount);
}

} // namespace

void init()
{
    runSample();
}
