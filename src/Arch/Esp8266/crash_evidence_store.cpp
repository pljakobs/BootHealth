#include <BootHealth/BootHealth.h>

#include <algorithm>

extern "C" {
#include <user_interface.h>
}

namespace boothealth {
namespace {

constexpr uint32_t MetadataWords = 10;
constexpr uint32_t MetadataBytes = MetadataWords * sizeof(uint32_t);

struct Esp8266CrashDump {
    uint32_t magic;
    uint32_t reason;
    uint32_t exccause;
    uint32_t epc1, epc2, epc3;
    uint32_t excvaddr, depc;
    uint32_t stackBase;
    uint32_t stackCount;
    uint32_t stackWords[CrashEvidence::MaxStackWords];
};

static_assert(sizeof(Esp8266CrashDump) == (CrashEvidence::MaxStackWords + MetadataWords) * sizeof(uint32_t),
              "Esp8266CrashDump layout must match the configured RTC block");

CrashStoreConfig& crashStoreConfig()
{
    static CrashStoreConfig config{};
    return config;
}

uint32_t usableSize()
{
    return std::min<uint32_t>(crashStoreConfig().sizeBytes, sizeof(Esp8266CrashDump));
}

uint32_t usableStackWords()
{
    const auto& config = crashStoreConfig();
    if(config.sizeBytes <= MetadataBytes) {
        return 0;
    }
    return std::min<uint32_t>((config.sizeBytes - MetadataBytes) / sizeof(uint32_t),
                              CrashEvidence::MaxStackWords);
}

class Esp8266RtcCrashEvidenceStore final : public ICrashEvidenceStore {
public:
    explicit Esp8266RtcCrashEvidenceStore(const CrashStoreConfig& config) : config_(config) {}

    CrashEvidence read() override
    {
        CrashEvidence evidence{};
        Esp8266CrashDump dump{};
        system_rtc_mem_read(config_.slot, &dump, usableSize());
        if(dump.magic != config_.magic && dump.magic != config_.overflowMagic) {
            return evidence;
        }
        evidence.present = true;
        evidence.stackOverflow = (dump.magic == config_.overflowMagic);
        evidence.reason = dump.reason;
        evidence.exccause = dump.exccause;
        evidence.epc1 = dump.epc1;
        evidence.epc2 = dump.epc2;
        evidence.epc3 = dump.epc3;
        evidence.excvaddr = dump.excvaddr;
        evidence.depc = dump.depc;
        evidence.stackBase = dump.stackBase;
        evidence.stackCount = std::min<uint32_t>(dump.stackCount, usableStackWords());
        for(uint32_t i = 0; i < evidence.stackCount; ++i) {
            evidence.stackWords[i] = dump.stackWords[i];
        }
        return evidence;
    }

    void clear() override
    {
        uint32_t magic = 0;
        system_rtc_mem_write(config_.slot, &magic, sizeof(magic));
    }

private:
    const CrashStoreConfig& config_;
};

} // namespace

ICrashEvidenceStore& platformCrashEvidenceStore(const CrashStoreConfig& config)
{
    crashStoreConfig() = config;
    static Esp8266RtcCrashEvidenceStore store(crashStoreConfig());
    return store;
}

extern "C" void custom_crash_callback(struct rst_info* rst_info, uint32_t stack, uint32_t stack_end)
{
    const auto& config = crashStoreConfig();
    Esp8266CrashDump dump{};
    dump.reason = rst_info->reason;
    dump.exccause = rst_info->exccause;
    dump.epc1 = rst_info->epc1;
    dump.epc2 = rst_info->epc2;
    dump.epc3 = rst_info->epc3;
    dump.excvaddr = rst_info->excvaddr;
    dump.depc = rst_info->depc;
    dump.stackBase = stack;

    if(stack >= 0x3FFE8000u && stack < 0x40000000u) {
        dump.magic = config.magic;
        uint32_t count = 0;
        const uint32_t maxWords = usableStackWords();
        for(uint32_t addr = stack; addr < stack_end && count < maxWords; addr += 4) {
            dump.stackWords[count++] = *reinterpret_cast<const uint32_t*>(addr);
        }
        dump.stackCount = count;
    } else {
        dump.magic = config.overflowMagic;
        dump.stackCount = 0;
    }

    system_rtc_mem_write(config.slot, &dump, usableSize());
}

} // namespace boothealth
