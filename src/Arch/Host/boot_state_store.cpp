#include <BootHealth/BootHealth.h>

namespace boothealth {
namespace {

class HostBootStateStore final : public IBootStateStore {
public:
    BootLoopState load() override { return state_; }
    void save(const BootLoopState& state) override { state_ = state; }

private:
    BootLoopState state_{};
};

} // namespace

IBootStateStore& platformBootStateStore(const BootStateStoreConfig&)
{
    static HostBootStateStore store;
    return store;
}

} // namespace boothealth
