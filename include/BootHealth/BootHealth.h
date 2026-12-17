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
    SwitchRom,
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
            d.action = BootLoopAction::SwitchRom;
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

class BootHealth {
public:
    explicit BootHealth(ICrashEvidenceStore& store) : store_(store) {}

    void captureCrashEvidence() { evidence_ = store_.read(); }
    const CrashEvidence& crashEvidence() const { return evidence_; }
    bool hasCrashEvidence() const { return evidence_.present; }
    void clearCrashEvidence() { store_.clear(); }

private:
    ICrashEvidenceStore& store_;
    CrashEvidence evidence_{};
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
