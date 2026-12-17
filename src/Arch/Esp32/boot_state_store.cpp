#include <BootHealth/BootHealth.h>

#include <esp_attr.h>

namespace boothealth {
namespace {

static RTC_NOINIT_ATTR BootLoopState s_rtcBootLoopState;

class Esp32RtcBootStateStore final : public IBootStateStore {
public:
    BootLoopState load() override { return s_rtcBootLoopState; }
    void save(const BootLoopState& state) override { s_rtcBootLoopState = state; }
};

} // namespace

IBootStateStore& platformBootStateStore(const BootStateStoreConfig&)
{
    static Esp32RtcBootStateStore store;
    return store;
}

} // namespace boothealth
