#include <BootHealth/BootHealth.h>

extern "C" {
#include <user_interface.h>
}

namespace boothealth {
namespace {

constexpr uint8_t kCrashLoopRtcSlot = 128;

class Esp8266RtcBootStateStore final : public IBootStateStore {
public:
    BootLoopState load() override
    {
        BootLoopState state{};
        system_rtc_mem_read(kCrashLoopRtcSlot, &state, sizeof(state));
        return state;
    }

    void save(const BootLoopState& state) override
    {
        system_rtc_mem_write(kCrashLoopRtcSlot, &state, sizeof(state));
    }
};

} // namespace

IBootStateStore& platformBootStateStore()
{
    static Esp8266RtcBootStateStore store;
    return store;
}

} // namespace boothealth
