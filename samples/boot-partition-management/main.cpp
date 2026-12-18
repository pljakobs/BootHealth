#include "common/fakes.h"

#include <cstdio>

int main()
{
    sample::InMemoryCrashStore crashes;
    sample::InMemoryBootStateStore bootState;
    sample::FakePartitionSelector partitions;
    sample::FakeRebooter rebooter;

    boothealth::BootHealth health(crashes, bootState, partitions, rebooter,
                                  boothealth::BootHealthConfig{3, 2, boothealth::BootLoopGuard::Magic});

    std::printf("Current partition: %s @0x%06x\n", health.currentPartition().name,
                health.currentPartition().address);
    std::printf("Next partition:    %s @0x%06x\n", health.nextPartition().name,
                health.nextPartition().address);

    const auto result = health.requestRestart(boothealth::RestartReason::PartitionSwitch, 100);
    std::printf("Switch result:     %s\n",
                result == boothealth::RestartResult::Accepted ? "accepted" : "failed");
    std::printf("Selected:          %s\n", partitions.selected.name);
    std::printf("Reboot calls:      %u (delay %u ms)\n", rebooter.callCount, rebooter.delayMs);
    return 0;
}
