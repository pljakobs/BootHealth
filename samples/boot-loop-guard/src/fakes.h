#pragma once

#include <BootHealth/BootHealth.h>

#include <cstdio>

#if defined(ESP8266) || defined(ESP32)
#include <wiring_private.h>
#define SAMPLE_LOG(...) m_printf(__VA_ARGS__)
#else
#define SAMPLE_LOG(...) std::printf(__VA_ARGS__)
#endif

namespace sample {

class ConsoleSink final : public boothealth::IReportSink {
public:
    void write(boothealth::Level level, const char* line) override
    {
        const char* prefix = "INFO: ";
        if(level == boothealth::Level::Error) {
            prefix = "ERROR: ";
        } else if(level == boothealth::Level::Warning) {
            prefix = "WARN: ";
        }
        SAMPLE_LOG("%s%s\n", prefix, line != nullptr ? line : "");
    }
};

class InMemoryCrashStore final : public boothealth::ICrashEvidenceStore {
public:
    boothealth::CrashEvidence evidence{};

    boothealth::CrashEvidence read() override { return evidence; }
    void clear() override { evidence = {}; }
};

class InMemoryBootStateStore final : public boothealth::IBootStateStore {
public:
    boothealth::BootLoopState state{};

    boothealth::BootLoopState load() override { return state; }
    void save(const boothealth::BootLoopState& value) override { state = value; }
};

class FakePartitionSelector final : public boothealth::IBootPartitionSelector {
public:
    boothealth::BootPartition currentPartition = boothealth::makeBootPartition("rom0", 0x2000);
    boothealth::BootPartition nextPartition = boothealth::makeBootPartition("rom1", 0x102000);
    boothealth::BootPartition selected{};
    unsigned selectCount = 0;
    bool failNext = false;

    boothealth::BootPartition current() const override { return currentPartition; }
    boothealth::BootPartition next() const override { return nextPartition; }

    bool selectNext(const boothealth::BootPartition& partition) override
    {
        ++selectCount;
        if(failNext) {
            return false;
        }
        selected = partition;
        return true;
    }
};

class FakeRebooter final : public boothealth::IRebooter {
public:
    unsigned callCount = 0;
    unsigned delayMs = 0;

    void restart(uint32_t delay) override
    {
        ++callCount;
        delayMs = delay;
    }
};

} // namespace sample
