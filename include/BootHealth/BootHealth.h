#pragma once

#include <cstddef>
#include <cstdint>

namespace boothealth {

enum class CrashReportDetailKind : uint8_t {
    None,
    Esp32Coredump,
};

struct CrashEvidence {
    static constexpr size_t MaxStackWords = 50;

    bool present = false;
    bool stackOverflow = false;
    bool coredump = false;
    uint32_t coredumpAddress = 0;
    uint32_t coredumpSize = 0;
    uint32_t coredumpPartitionSize = 0;
    uint32_t reason = 0;
    uint32_t exccause = 0;
    uint32_t epc1 = 0;
    uint32_t epc2 = 0;
    uint32_t epc3 = 0;
    uint32_t excvaddr = 0;
    uint32_t depc = 0;
    uint32_t stackBase = 0;
    uint32_t stackCount = 0;
    uint32_t stackWords[MaxStackWords]{};

    // Arch-owned report details. The core never interprets this pointer; the
    // build-selected report formatter does. It remains valid for process lifetime.
    CrashReportDetailKind reportDetailKind = CrashReportDetailKind::None;
    const void* reportDetail = nullptr;
};

// RTC layout used by the ESP8266 crash adapter. Defaults match the firmware's
// existing layout; callers can relocate/resize the block without rebuilding.
struct CrashStoreConfig {
    uint32_t slot = 68;
    uint32_t sizeBytes = (CrashEvidence::MaxStackWords + 10) * sizeof(uint32_t);
    uint32_t magic = 0xDEADC0DEu;
    uint32_t overflowMagic = 0xBAD57AC0u;
};

enum class Level : uint8_t {
    Info,
    Warning,
    Error,
};

class IReportSink {
public:
    virtual ~IReportSink() = default;
    // line is a NUL-terminated message without trailing newline.
    virtual void write(Level level, const char* line) = 0;
};

class ICrashEvidenceStore {
public:
    virtual ~ICrashEvidenceStore() = default;
    virtual CrashEvidence read() = 0;
    virtual void clear() = 0;
};

class NullCrashEvidenceStore final : public ICrashEvidenceStore {
public:
    CrashEvidence read() override { return {}; }
    void clear() override {}
};

struct BootLoopState {
    uint32_t magic = 0;
    uint16_t bootCount = 0;
    uint16_t switchCount = 0;
};

enum class BootLoopAction : uint8_t {
    Normal,
    SwitchPartition,
    GiveUp,
};

struct BootLoopDecision {
    BootLoopAction action = BootLoopAction::Normal;
    BootLoopState state{};
    uint16_t observedBootCount = 0;
    bool reseeded = false;
};

class IBootStateStore {
public:
    virtual ~IBootStateStore() = default;
    virtual BootLoopState load() = 0;
    virtual void save(const BootLoopState& state) = 0;
};

class NullBootStateStore final : public IBootStateStore {
public:
    BootLoopState load() override { return {}; }
    void save(const BootLoopState&) override {}
};

class BootLoopGuard {
public:
    static constexpr uint32_t Magic = 0xC1A5107Du;

    BootLoopGuard(IBootStateStore& store, uint16_t threshold, uint16_t maxSwitches,
                  uint32_t magic = Magic)
        : store_(store), threshold_(threshold), maxSwitches_(maxSwitches), magic_(magic)
    {
    }

    BootLoopDecision evaluate(bool deliberateReboot)
    {
        BootLoopDecision d{};
        d.state = store_.load();
        if(d.state.magic != magic_) {
            d.state.magic = magic_;
            d.state.bootCount = 0;
            d.state.switchCount = 0;
            d.reseeded = true;
        }
        d.observedBootCount = d.state.bootCount;

        if(deliberateReboot) {
            store_.save(d.state);
            d.action = BootLoopAction::Normal;
            return d;
        }

        if(d.state.bootCount < 0xFFFF) {
            d.state.bootCount++;
        }
        d.observedBootCount = d.state.bootCount;

        if(d.state.bootCount < threshold_) {
            d.action = BootLoopAction::Normal;
        } else if(d.state.switchCount >= maxSwitches_) {
            d.state.bootCount = 0;
            d.action = BootLoopAction::GiveUp;
        } else {
            d.state.switchCount++;
            d.state.bootCount = 0;
            d.action = BootLoopAction::SwitchPartition;
        }

        store_.save(d.state);
        return d;
    }

    void markHealthy()
    {
        BootLoopState state = store_.load();
        state.magic = magic_;
        state.bootCount = 0;
        state.switchCount = 0;
        store_.save(state);
    }

private:
    IBootStateStore& store_;
    uint16_t threshold_;
    uint16_t maxSwitches_;
    uint32_t magic_;
};

// RTC layout used by the ESP8266 boot-state adapter. Defaults match the
// firmware's existing boot count/status block.
struct BootStateStoreConfig {
    uint32_t slot = 128;
    uint32_t sizeBytes = sizeof(BootLoopState);
    uint32_t magic = BootLoopGuard::Magic;
};

// Boot-partition value passed across the firmware adapter seam. It deliberately
// avoids Sming String so the library core stays platform-neutral.
struct BootPartition {
    static constexpr size_t MaxNameLength = 32;

    char name[MaxNameLength + 1]{};
    uint32_t address = 0;
    bool valid = false;

    void setName(const char* value)
    {
        size_t i = 0;
        if(value != nullptr) {
            for(; i < MaxNameLength && value[i] != '\0'; ++i) {
                name[i] = value[i];
            }
        }
        name[i] = '\0';
    }
};

BootPartition makeBootPartition(const char* name, uint32_t address);
bool operator==(const BootPartition& lhs, const BootPartition& rhs);
inline bool operator!=(const BootPartition& lhs, const BootPartition& rhs) { return !(lhs == rhs); }

// Firmware adapter over its OTA partition API. BootHealth only asks for the
// current/next partition and requests a switch; it does not perform an upgrade.
class IBootPartitionSelector {
public:
    virtual ~IBootPartitionSelector() = default;
    virtual BootPartition current() const = 0;
    virtual BootPartition next() const = 0;
    virtual bool selectNext(const BootPartition& partition) = 0;
};

class NullBootPartitionSelector final : public IBootPartitionSelector {
public:
    BootPartition current() const override { return {}; }
    BootPartition next() const override { return {}; }
    bool selectNext(const BootPartition&) override { return false; }
};

// Firmware adapter over System.restart(). The core records intent and calls
// this seam; it never calls a platform restart function directly.
class IRebooter {
public:
    virtual ~IRebooter() = default;
    virtual void restart(uint32_t delayMs) = 0;
};

class NullRebooter final : public IRebooter {
public:
    void restart(uint32_t) override {}
};

enum class RestartReason : uint8_t {
    UserRequest,
    OtaComplete,
    OtaRecovery,
    PartitionSwitch,
};

enum class RestartResult : uint8_t {
    Accepted,
    PartitionSelectFailed,
};

struct BootHealthConfig {
    uint16_t crashLoopThreshold = 5;
    uint16_t maxPartitionSwitches = 2;
    uint32_t bootStateMagic = BootLoopGuard::Magic;
};

class BootHealth {
public:
    BootHealth(ICrashEvidenceStore& crashStore, IBootStateStore& bootStateStore,
               IBootPartitionSelector& partitionSelector, IRebooter& rebooter,
               const BootHealthConfig& config = BootHealthConfig{})
        : crashStore_(crashStore),
          bootStateStore_(bootStateStore),
          partitionSelector_(partitionSelector),
          rebooter_(rebooter),
          guard_(bootStateStore, config.crashLoopThreshold, config.maxPartitionSwitches,
                 config.bootStateMagic)
    {
    }

    void captureCrashEvidence() { evidence_ = crashStore_.read(); }
    const CrashEvidence& crashEvidence() const { return evidence_; }
    bool hasCrashEvidence() const { return evidence_.present; }
    void clearCrashEvidence() { crashStore_.clear(); }

    BootLoopDecision evaluateBoot(bool deliberate)
    {
        decision_ = guard_.evaluate(deliberate);
        return decision_;
    }

    BootPartition currentPartition() const { return partitionSelector_.current(); }
    BootPartition nextPartition() const { return partitionSelector_.next(); }

    // Records a deliberate restart, applies a pending partition switch when the
    // reason is PartitionSwitch, then invokes the injected rebooter.
    RestartResult requestRestart(RestartReason reason = RestartReason::UserRequest,
                                 uint32_t delayMs = 0);

    void markHealthy() { guard_.markHealthy(); }

private:
    void rollbackFailedPartitionSwitch();

    ICrashEvidenceStore& crashStore_;
    IBootStateStore& bootStateStore_;
    IBootPartitionSelector& partitionSelector_;
    IRebooter& rebooter_;
    BootLoopGuard guard_;
    CrashEvidence evidence_{};
    BootLoopDecision decision_{};
};

struct CrashReportContext {
    uint32_t resetReason = 0;
    uint32_t exccause = 0;
    uint32_t epc1 = 0;
    uint32_t epc2 = 0;
    uint32_t epc3 = 0;
    uint32_t excvaddr = 0;
    uint32_t depc = 0;
    bool hasResetInfo = false;
};

// Emits unprefixed crash report lines. The consumer owns the log prefix/transport.
// messageSink receives lifecycle/status lines; dumpSink receives dump/register/stack
// lines. Pass the same sink for both.
void writeCrashReport(const CrashEvidence& evidence, const CrashReportContext& context,
                      IReportSink& messageSink, IReportSink& dumpSink);

inline void writeCrashReport(const CrashEvidence& evidence, const CrashReportContext& context, IReportSink& sink)
{
    writeCrashReport(evidence, context, sink, sink);
}

// Build-selected factories. Configuration is meaningful on ESP8266 and ignored
// by Host/ESP32 adapters; defaults preserve the firmware's existing RTC layout.
ICrashEvidenceStore& platformCrashEvidenceStore(const CrashStoreConfig& config = CrashStoreConfig{});
IBootStateStore& platformBootStateStore(const BootStateStoreConfig& config = BootStateStoreConfig{});

} // namespace boothealth
