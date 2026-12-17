#include <BootHealth/BootHealth.h>

#include <algorithm>

extern "C" {
#include <user_interface.h>
}

namespace boothealth {
namespace {

BootStateStoreConfig& bootStateStoreConfig()
{
    static BootStateStoreConfig config{};
    return config;
}

uint32_t usableSize()
{
    return std::min<uint32_t>(bootStateStoreConfig().sizeBytes, sizeof(BootLoopState));
}

class Esp8266RtcBootStateStore final : public IBootStateStore {
public:
    explicit Esp8266RtcBootStateStore(const BootStateStoreConfig& config) : config_(config) {}

    BootLoopState load() override
    {
        BootLoopState state{};
        system_rtc_mem_read(config_.slot, &state, usableSize());
        return state;
    }

    void save(const BootLoopState& state) override
    {
        system_rtc_mem_write(config_.slot, &state, usableSize());
    }

private:
    const BootStateStoreConfig& config_;
};

} // namespace

IBootStateStore& platformBootStateStore(const BootStateStoreConfig& config)
{
    bootStateStoreConfig() = config;
    static Esp8266RtcBootStateStore store(bootStateStoreConfig());
    return store;
}

} // namespace boothealth
