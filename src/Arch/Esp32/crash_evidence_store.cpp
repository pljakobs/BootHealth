#include <BootHealth/BootHealth.h>
#include "coredump_detail.h"

#include <esp_core_dump.h>
#include <esp_partition.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace boothealth {
namespace {
namespace esp32 {

using Detail = arch::esp32::CoredumpReportDetail;

Detail detail_;

void setDiagnostic(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vsnprintf(detail_.diagnostic, sizeof(detail_.diagnostic), fmt, args);
    va_end(args);
}

template <typename T, size_t N>
constexpr size_t countOf(T (&)[N])
{
    return N;
}

#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH && CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF

struct CoreDumpElfHdr {
    uint8_t ident[16];
    uint16_t type, machine;
    uint32_t version, entry, phoff, shoff, flags;
    uint16_t ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
};

struct CoreDumpElfPhdr {
    uint32_t type, offset, vaddr, paddr, filesz, memsz, flags, align;
};

constexpr uint32_t COREDUMP_PT_LOAD = 1;
// core_dump_header_t precedes the ELF image.
constexpr uint32_t COREDUMP_HEADER_SIZE = 6 * sizeof(uint32_t);

// The summary carries backtrace PCs, not raw stack, on Xtensa. Pull the exception
// frame and stack of the crashed task straight out of the ELF image. Like IDF's
// own summary parser, this assumes the task's stack segment follows its TCB.
#if !BOOTHEALTH_ESP32_RISCV
void readCoreDumpTaskStack(const esp_partition_t* part, uint32_t imageSize, uint32_t tcb)
{
    const void* map = nullptr;
    esp_partition_mmap_handle_t handle;
    if(esp_partition_mmap(part, 0, imageSize, ESP_PARTITION_MMAP_DATA, &map, &handle) != ESP_OK) {
        return;
    }

    auto image = static_cast<const uint8_t*>(map);
    auto elf = image + COREDUMP_HEADER_SIZE;
    const uint32_t elfSize = imageSize - COREDUMP_HEADER_SIZE;
    CoreDumpElfHdr eh;
    memcpy(&eh, elf, sizeof(eh));
    if(memcmp(eh.ident, "\x7f" "ELF", 4) != 0 || eh.phentsize != sizeof(CoreDumpElfPhdr) ||
       eh.phoff + uint32_t(eh.phnum) * sizeof(CoreDumpElfPhdr) > elfSize) {
        esp_partition_munmap(handle);
        return;
    }

    bool tcbFound = false;
    for(unsigned i = 0; i < eh.phnum; ++i) {
        CoreDumpElfPhdr ph;
        memcpy(&ph, elf + eh.phoff + i * sizeof(ph), sizeof(ph));
        if(ph.type != COREDUMP_PT_LOAD) {
            continue;
        }
        if(!tcbFound) {
            tcbFound = (ph.vaddr == tcb);
            continue;
        }
        if(ph.offset + ph.filesz > elfSize || ph.filesz < sizeof(arch::esp32::XtExcFrameHead)) {
            break;
        }

        auto& frame = detail_.frame;
        memcpy(&frame, elf + ph.offset, sizeof(frame));
        if(frame.pc & 0x80000000u) {
            // Windowed-ABI return address encoding, see esp_cpu_process_stack_pc.
            frame.pc = (frame.pc & 0x3fffffffu) | 0x40000000u;
        }
        detail_.frameValid = true;

        const uint32_t sp = frame.a[1];
        const uint32_t segEnd = ph.vaddr + ph.filesz;
        const uint32_t from = (sp >= ph.vaddr && sp < segEnd) ? (sp & ~3u) : ph.vaddr;
        const uint32_t words = std::min<uint32_t>((segEnd - from) / sizeof(uint32_t), Detail::StackWords);
        memcpy(detail_.stack, elf + ph.offset + (from - ph.vaddr), words * sizeof(uint32_t));
        detail_.stackBase = from;
        detail_.stackCount = words;
        break;
    }
    esp_partition_munmap(handle);
}
#endif // CONFIG_IDF_TARGET_ARCH_XTENSA

void readSummary(const esp_partition_t* part, uint32_t imageSize, CrashEvidence& evidence)
{
    // Large on RISC-V (embedded stack dump), so keep it off the stack.
    auto summary = static_cast<arch::esp32::CoreDumpSummary*>(
        malloc(sizeof(arch::esp32::CoreDumpSummary)));
    if(summary == nullptr) {
        setDiagnostic("no memory for core dump summary, keeping image for next boot");
        return;
    }

    const esp_err_t err = esp_core_dump_get_summary(reinterpret_cast<esp_core_dump_summary_t*>(summary));
    if(err != ESP_OK) {
        setDiagnostic("failed to read core dump summary (%s)", esp_err_to_name(err));
        free(summary);
        return;
    }

    evidence.present = true;
    evidence.coredump = true;
    evidence.coredumpSize = imageSize;
    evidence.coredumpPartitionSize = detail_.partitionSize;
    evidence.reason = 0; // Filled from CrashReportContext::resetReason by the formatter.
    evidence.epc1 = summary->exc_pc;

    const auto& ex = summary->ex_info;
#if !BOOTHEALTH_ESP32_RISCV
    evidence.exccause = ex.exc_cause;
    evidence.excvaddr = ex.exc_vaddr;
    evidence.epc2 = (ex.epcx_reg_bits & (1 << 1)) ? ex.epcx[1] : 0;
    evidence.epc3 = (ex.epcx_reg_bits & (1 << 2)) ? ex.epcx[2] : 0;
    evidence.stackBase = ex.exc_a[1];
    const uint32_t depth = std::min<uint32_t>(summary->exc_bt_info.depth, CrashEvidence::MaxStackWords);
    memcpy(evidence.stackWords, summary->exc_bt_info.bt, depth * sizeof(uint32_t));
    evidence.stackCount = depth;

    detail_.backtraceDepth = std::min<uint32_t>(summary->exc_bt_info.depth, countOf(detail_.backtrace));
    memcpy(detail_.backtrace, summary->exc_bt_info.bt, detail_.backtraceDepth * sizeof(uint32_t));
    detail_.backtraceCorrupted = summary->exc_bt_info.corrupted;

    readCoreDumpTaskStack(part, imageSize, summary->exc_tcb);
    if(detail_.frameValid && evidence.exccause == 0 && evidence.excvaddr == 0) {
        // The extra-info note can lack EXCCAUSE/EXCVADDR; the saved frame has them.
        evidence.exccause = detail_.frame.exccause;
        evidence.excvaddr = detail_.frame.excvaddr;
    }
#else
    evidence.exccause = ex.mcause;
    evidence.excvaddr = ex.mtval;
    evidence.depc = ex.ra;
    evidence.stackBase = ex.sp;
    const uint32_t words = std::min<uint32_t>(summary->exc_bt_info.dump_size / sizeof(uint32_t),
                                             CrashEvidence::MaxStackWords);
    if(words > 0) {
        memcpy(evidence.stackWords, summary->exc_bt_info.stackdump, words * sizeof(uint32_t));
    }
    evidence.stackCount = words;

    detail_.stackBase = ex.sp;
    detail_.stackCount = std::min<uint32_t>(summary->exc_bt_info.dump_size / sizeof(uint32_t), Detail::StackWords);
    if(detail_.stackCount > 0) {
        memcpy(detail_.stack, summary->exc_bt_info.stackdump, detail_.stackCount * sizeof(uint32_t));
    }
#endif

    detail_.valid = true;
    memcpy(detail_.task, summary->exc_task, sizeof(summary->exc_task));
    detail_.task[sizeof(detail_.task) - 1] = '\0';
    if(esp_core_dump_get_panic_reason(detail_.panicReason, sizeof(detail_.panicReason)) != ESP_OK) {
        detail_.panicReason[0] = '\0';
    }
    free(summary);
}

CrashEvidence readEvidence()
{
    CrashEvidence evidence{};
    detail_ = Detail{};
    evidence.reportDetailKind = CrashReportDetailKind::Esp32Coredump;
    evidence.reportDetail = &detail_;

    const esp_partition_t* part =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, nullptr);
    if(part == nullptr) {
        setDiagnostic("no coredump partition, crashes cannot be captured");
        return evidence;
    }
    detail_.partitionSize = part->size;
    evidence.coredumpPartitionSize = part->size;

    uint32_t imageSize = 0;
    if(esp_partition_read(part, 0, &imageSize, sizeof(imageSize)) != ESP_OK || imageSize == 0xFFFFFFFFu) {
        // Blank (erased) partition: no crash since the last report.
        return evidence;
    }

    const esp_err_t err = esp_core_dump_image_check();
    if(err != ESP_OK) {
        setDiagnostic("core dump present but unusable (%s, %u/%u bytes), erasing",
                      esp_err_to_name(err), static_cast<unsigned>(imageSize), static_cast<unsigned>(part->size));
        esp_core_dump_image_erase();
        return evidence;
    }

    detail_.imageSize = imageSize;
    size_t address = 0;
    size_t size = 0;
    if(esp_core_dump_image_get(&address, &size) == ESP_OK) {
        evidence.coredumpAddress = static_cast<uint32_t>(address);
    }

    readSummary(part, imageSize, evidence);

    // Erase so the dump is not re-reported on subsequent reboots.
    esp_core_dump_image_erase();
    evidence.reportDetailKind = CrashReportDetailKind::Esp32Coredump;
    evidence.reportDetail = &detail_;
    return evidence;
}

#else // CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH && CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF

CrashEvidence readEvidence()
{
    CrashEvidence evidence{};
    detail_ = Detail{};
    evidence.reportDetailKind = CrashReportDetailKind::Esp32Coredump;
    evidence.reportDetail = &detail_;
    setDiagnostic("flash ELF core dumps are disabled in sdkconfig");
    return evidence;
}

#endif

class Esp32CoredumpCrashEvidenceStore final : public ICrashEvidenceStore {
public:
    CrashEvidence read() override { return readEvidence(); }
    void clear() override
    {
#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH && CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF
        // readEvidence() erases after a usable image has been consumed. A blank
        // partition must not be erased, so there is nothing to do here.
#endif
    }
};

} // namespace esp32

} // namespace

ICrashEvidenceStore& platformCrashEvidenceStore(const CrashStoreConfig&)
{
    static esp32::Esp32CoredumpCrashEvidenceStore store;
    return store;
}

} // namespace boothealth
