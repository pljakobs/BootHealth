#include <BootHealth/BootHealth.h>

#include "fakes.h"

#include <cstdio>

namespace
{

void runSample()
{
    // The application owns evidence capture and the log prefix. BootHealth only
    // formats unprefixed lines through the supplied sinks.
    sample::InMemoryCrashStore crashStore;
    crashStore.evidence.present = true;
    crashStore.evidence.reason = 2;
    crashStore.evidence.epc1 = 0x40201010;
    crashStore.evidence.stackBase = 0x3ffffd00;
    crashStore.evidence.stackCount = 2;
    crashStore.evidence.stackWords[0] = 0x11111111;
    crashStore.evidence.stackWords[1] = 0x22222222;

    boothealth::CrashReportContext context{};
    context.hasResetInfo = true;
    context.resetReason = 2;

    sample::ConsoleSink sink;
    boothealth::writeCrashReport(crashStore.evidence, context, sink);
    SAMPLE_LOG("Crash report sample complete\n");
}

} // namespace

void init()
{
    runSample();
}
