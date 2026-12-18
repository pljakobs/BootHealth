#include "common/fakes.h"

#include <cstdio>

int main()
{
    sample::InMemoryBootStateStore bootState;
    boothealth::BootLoopGuard guard(bootState, 3, 2);

    for(unsigned boot = 1; boot <= 3; ++boot) {
        const auto decision = guard.evaluate(false);
        std::printf("Unexpected boot %u: action=%u count=%u switches=%u\n", boot,
                    static_cast<unsigned>(decision.action), decision.state.bootCount,
                    decision.state.switchCount);
    }

    guard.markHealthy();
    std::printf("After healthy mark: count=%u switches=%u\n", bootState.state.bootCount,
                bootState.state.switchCount);
    return 0;
}
