#include <BootHealth/BootHealth.h>

namespace boothealth {

BootPartition makeBootPartition(const char* name, uint32_t address)
{
    BootPartition partition{};
    partition.setName(name);
    partition.address = address;
    partition.valid = true;
    return partition;
}

bool operator==(const BootPartition& lhs, const BootPartition& rhs)
{
    if(lhs.valid != rhs.valid || lhs.address != rhs.address) {
        return false;
    }
    for(size_t i = 0; i <= BootPartition::MaxNameLength; ++i) {
        if(lhs.name[i] != rhs.name[i]) {
            return false;
        }
    }
    return true;
}

RestartResult BootHealth::requestRestart(RestartReason reason, uint32_t delayMs)
{
    // evaluate(true) re-saves the boot state without incrementing counters, so
    // the next boot treats this restart as deliberate. Keep the preceding
    // evaluateBoot() decision alive until any partition-switch side effects have
    // completed: a failed selection must undo that decision's switch accounting.
    const BootLoopDecision pendingDecision = decision_;
    (void)guard_.evaluate(true);
    decision_ = pendingDecision;

    if(reason == RestartReason::PartitionSwitch) {
        const BootPartition target = partitionSelector_.next();
        if(!target.valid || !partitionSelector_.selectNext(target)) {
            rollbackFailedPartitionSwitch();
            decision_ = {};
            return RestartResult::PartitionSelectFailed;
        }
    }

    // The decision has been applied (or deliberately abandoned for another
    // restart reason); do not let it affect a later request.
    decision_ = {};
    rebooter_.restart(delayMs);
    return RestartResult::Accepted;
}

void BootHealth::rollbackFailedPartitionSwitch()
{
    if(decision_.action != BootLoopAction::SwitchPartition || decision_.state.switchCount == 0) {
        return;
    }

    BootLoopState state = decision_.state;
    --state.switchCount;
    bootStateStore_.save(state);
    decision_.state = state;
    decision_.action = BootLoopAction::Normal;
}

} // namespace boothealth
