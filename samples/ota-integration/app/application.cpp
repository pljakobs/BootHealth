#include <BootHealth/BootHealth.h>

#include "fakes.h"

#include <cstdio>

namespace
{

class FakeFirmwareOta {
public:
    explicit FakeFirmwareOta(boothealth::BootHealth& health) : health_(health) {}

    void completeUpgrade()
    {
        // The OTA module owns download, verification and staging. It has already
        // made its target bootable; BootHealth only records a deliberate restart.
        if(health_.requestRestart(boothealth::RestartReason::OtaComplete) !=
           boothealth::RestartResult::Accepted) {
            SAMPLE_LOG("OTA restart was rejected\n");
        }
    }

    void recoverFromFailure()
    {
        (void)health_.requestRestart(boothealth::RestartReason::OtaRecovery, 5000);
    }

private:
    boothealth::BootHealth& health_;
};

void runSample()
{
    sample::InMemoryCrashStore crashes;
    sample::InMemoryBootStateStore bootState;
    sample::FakePartitionSelector partitions;
    sample::FakeRebooter rebooter;

    boothealth::BootHealth health(crashes, bootState, partitions, rebooter);
    FakeFirmwareOta ota(health);

    ota.completeUpgrade();
    SAMPLE_LOG("OTA completion: reboot calls=%u, partition selections=%u\n", rebooter.callCount,
                partitions.selectCount);

    ota.recoverFromFailure();
    SAMPLE_LOG("OTA recovery:   reboot calls=%u, last delay=%u ms\n", rebooter.callCount,
                rebooter.delayMs);
}

} // namespace

void init()
{
    runSample();
}
