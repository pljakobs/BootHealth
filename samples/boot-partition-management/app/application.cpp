#include <BootHealth/BootHealth.h>

#include "fakes.h"

#include <cstdio>

namespace
{

void runSample()
{
    sample::InMemoryCrashStore crashes;
    sample::InMemoryBootStateStore bootState;
    sample::FakePartitionSelector partitions;
    sample::FakeRebooter rebooter;

    boothealth::BootHealth health(crashes, bootState, partitions, rebooter,
                                  boothealth::BootHealthConfig{3, 2, boothealth::BootLoopGuard::Magic});

    SAMPLE_LOG("Current partition: %s @0x%06x\n", health.currentPartition().name,
                (unsigned)health.currentPartition().address);
    SAMPLE_LOG("Next partition:    %s @0x%06x\n", health.nextPartition().name,
                (unsigned)health.nextPartition().address);

    const auto result = health.requestRestart(boothealth::RestartReason::PartitionSwitch, 100);
    SAMPLE_LOG("Switch result:     %s\n",
                result == boothealth::RestartResult::Accepted ? "accepted" : "failed");
    SAMPLE_LOG("Selected:          %s\n", partitions.selected.name);
    SAMPLE_LOG("Reboot calls:      %u (delay %u ms)\n", (unsigned)rebooter.callCount, (unsigned)rebooter.delayMs);
}

} // namespace

void init()
{
    runSample();
}
