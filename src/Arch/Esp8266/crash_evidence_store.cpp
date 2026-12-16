#include <BootHealth/BootHealth.h>

extern "C" {
#include <user_interface.h>
}

namespace boothealth {
namespace {

constexpr uint8_t kCrashRtcSlot = 68;
constexpr uint32_t kMagic = 0xDEADC0DEu;
constexpr uint32_t kMagicOverflow = 0xBAD57AC0u;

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

static_assert(sizeof(Esp8266CrashDump) == (CrashEvidence::MaxStackWords + 10) * sizeof(uint32_t),
              "Esp8266CrashDump must fit RTC slot");

class Esp8266RtcCrashEvidenceStore final : public ICrashEvidenceStore {
public:
    CrashEvidence read() override
    {
        CrashEvidence evidence{};
        Esp8266CrashDump dump{};
        system_rtc_mem_read(kCrashRtcSlot, &dump, sizeof(dump));
        if(dump.magic != kMagic && dump.magic != kMagicOverflow) {
            return evidence;
        }
        evidence.present = true;
        evidence.stackOverflow = (dump.magic == kMagicOverflow);
        evidence.reason = dump.reason;
        evidence.exccause = dump.exccause;
        evidence.epc1 = dump.epc1;
        evidence.epc2 = dump.epc2;
        evidence.epc3 = dump.epc3;
        evidence.excvaddr = dump.excvaddr;
        evidence.depc = dump.depc;
        evidence.stackBase = dump.stackBase;
        evidence.stackCount = dump.stackCount > CrashEvidence::MaxStackWords ? CrashEvidence::MaxStackWords : dump.stackCount;
        for(uint32_t i = 0; i < evidence.stackCount; ++i) {
            evidence.stackWords[i] = dump.stackWords[i];
        }
        return evidence;
    }

    void clear() override
    {
        uint32_t magic = 0;
        system_rtc_mem_write(kCrashRtcSlot, &magic, sizeof(magic));
    }
};

} // namespace

ICrashEvidenceStore& platformCrashEvidenceStore()
{
    static Esp8266RtcCrashEvidenceStore store;
    return store;
}

extern "C" void custom_crash_callback(struct rst_info* rst_info, uint32_t stack, uint32_t stack_end)
{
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
        dump.magic = kMagic;
        uint32_t count = 0;
        for(uint32_t addr = stack; addr < stack_end && count < CrashEvidence::MaxStackWords; addr += 4) {
            dump.stackWords[count++] = *reinterpret_cast<const uint32_t*>(addr);
        }
        dump.stackCount = count;
    } else {
        dump.magic = kMagicOverflow;
        dump.stackCount = 0;
    }

    system_rtc_mem_write(kCrashRtcSlot, &dump, sizeof(dump));
}

} // namespace boothealth
