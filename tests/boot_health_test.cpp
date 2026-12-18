#include <BootHealth/BootHealth.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

void require(bool condition, const char* message)
{
    if(!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

class FakeCrashEvidenceStore final : public boothealth::ICrashEvidenceStore {
public:
    boothealth::CrashEvidence next{};
    unsigned readCount = 0;
    unsigned clearCount = 0;

    boothealth::CrashEvidence read() override
    {
        ++readCount;
        return next;
    }

    void clear() override { ++clearCount; }
};

class FakeBootStateStore final : public boothealth::IBootStateStore {
public:
    boothealth::BootLoopState state{};
    unsigned saveCount = 0;
    unsigned loadCount = 0;

    boothealth::BootLoopState load() override
    {
        ++loadCount;
        return state;
    }

    void save(const boothealth::BootLoopState& value) override
    {
        ++saveCount;
        state = value;
    }
};

struct SinkLine {
    boothealth::Level level;
    std::string text;
};

class CaptureSink final : public boothealth::IReportSink {
public:
    std::vector<SinkLine> lines;
    void write(boothealth::Level level, const char* line) override
    {
        lines.push_back({level, line ? line : ""});
    }
};

bool contains(const std::vector<SinkLine>& lines, const std::string& needle)
{
    for(const auto& l : lines) {
        if(l.text.find(needle) != std::string::npos) {
            return true;
        }
    }
    return false;
}

} // namespace

int main()
{
    {
        FakeCrashEvidenceStore store;
        FakeBootStateStore bootState;
        boothealth::NullBootPartitionSelector partitions;
        boothealth::NullRebooter rebooter;
        boothealth::BootHealth bootHealth(store, bootState, partitions, rebooter);
        bootHealth.captureCrashEvidence();
        require(store.readCount == 1, "capture reads store once");
        require(!bootHealth.hasCrashEvidence(), "no evidence by default");
        store.next.present = true;
        store.next.reason = 2;
        store.next.epc1 = 0x40201010;
        store.next.stackCount = 1;
        store.next.stackWords[0] = 0xDEADBEEF;
        bootHealth.captureCrashEvidence();
        require(bootHealth.hasCrashEvidence(), "captured evidence reported");
        require(bootHealth.crashEvidence().stackWords[0] == 0xDEADBEEF, "stack word preserved");
        bootHealth.clearCrashEvidence();
        require(store.clearCount == 1, "clear delegates");
    }

    {
        FakeBootStateStore store;
        boothealth::BootLoopGuard guard(store, 3, 2);
        auto first = guard.evaluate(false);
        require(first.state.magic == boothealth::BootLoopGuard::Magic, "magic seeded");
        require(first.action == boothealth::BootLoopAction::Normal, "first unexpected boot normal");
        require(first.state.bootCount == 1, "count incremented");
        auto deliberate = guard.evaluate(true);
        require(deliberate.action == boothealth::BootLoopAction::Normal, "deliberate reboot normal");
        require(deliberate.state.bootCount == 1, "deliberate reboot does not increment");
        store.state.bootCount = 2;
        store.state.switchCount = 0;
        store.state.magic = boothealth::BootLoopGuard::Magic;
        auto third = guard.evaluate(false);
        require(third.action == boothealth::BootLoopAction::SwitchPartition, "threshold switches partition");
        require(third.state.bootCount == 0, "switch resets count");
        require(third.state.switchCount == 1, "switch increments switchCount");
        store.state.bootCount = 2;
        store.state.switchCount = 2;
        store.state.magic = boothealth::BootLoopGuard::Magic;
        auto giveUp = guard.evaluate(false);
        require(giveUp.action == boothealth::BootLoopAction::GiveUp, "budget exhausted gives up");
        guard.markHealthy();
        require(store.state.bootCount == 0, "healthy clears boot count");
        require(store.state.switchCount == 0, "healthy clears switch count");
    }

    {
        FakeBootStateStore store;
        constexpr uint32_t customMagic = 0x12345678u;
        boothealth::BootLoopGuard guard(store, 3, 2, customMagic);
        const auto decision = guard.evaluate(false);
        require(decision.state.magic == customMagic, "configurable boot status magic");
        require(store.state.magic == customMagic, "configurable magic persisted");
    }

    {
        boothealth::CrashStoreConfig crashConfig{};
        require(crashConfig.slot == 68, "default crash RTC slot");
        require(crashConfig.sizeBytes == (boothealth::CrashEvidence::MaxStackWords + 10) * sizeof(uint32_t),
                "default crash RTC size");
        boothealth::BootStateStoreConfig bootConfig{};
        require(bootConfig.slot == 128, "default boot-state RTC slot");
        require(bootConfig.sizeBytes == sizeof(boothealth::BootLoopState), "default boot-state RTC size");
        require(bootConfig.magic == boothealth::BootLoopGuard::Magic, "default boot status magic");
        (void)boothealth::platformCrashEvidenceStore(crashConfig);
        (void)boothealth::platformBootStateStore(bootConfig);
    }

    {
        CaptureSink msg;
        CaptureSink dump;
        boothealth::CrashEvidence ev{};
        ev.present = true;
        ev.epc1 = 0x40201010;
        ev.stackBase = 0x3ffffd00;
        ev.stackCount = 2;
        ev.stackWords[0] = 0x11111111;
        ev.stackWords[1] = 0x22222222;
        boothealth::CrashReportContext ctx{};
        // No arch detail: the build-selected formatter uses the common layout.
        boothealth::writeCrashReport(ev, ctx, msg, dump);
        require(contains(msg.lines, "crash report"), "message sink got start line");
        require(!contains(msg.lines, "Application::reportCrashDump"), "library leaves prefix to consumer");
        require(contains(dump.lines, "pc=0x40201010"), "dump sink got pc line");
        require(contains(dump.lines, "11111111"), "dump sink got stack words");
        require(!contains(dump.lines, "*** CRASH REBOOT DETECTED ***"), "no fallback when evidence present");
    }

    {
        CaptureSink sink;
        boothealth::CrashEvidence ev{};
        boothealth::CrashReportContext ctx{};
        ctx.hasResetInfo = true;
        ctx.resetReason = 2;
        ctx.epc1 = 0x40000001;
        ctx.excvaddr = 0x00000000;
        boothealth::writeCrashReport(ev, ctx, sink);
        require(contains(sink.lines, "*** CRASH REBOOT DETECTED ***"), "fallback emitted");
        require(contains(sink.lines, "pc=0x40000001"), "fallback includes pc");
    }

    std::printf("PASS: BootHealth library core\n");
    return 0;
}
