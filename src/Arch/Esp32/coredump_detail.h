#pragma once

#include <BootHealth/BootHealth.h>

#include <cstdint>

namespace boothealth {
namespace arch {
namespace esp32 {

#if CONFIG_IDF_TARGET_ARCH_XTENSA
// Leading part of XtExcFrame (xtensa_context.h): the crashed task's stack
// segment in the core dump starts with the exception frame saved by the panic
// handler.
struct XtExcFrameHead {
    uint32_t exit, pc, ps;
    uint32_t a[16];
    uint32_t sar, exccause, excvaddr;
    uint32_t lbeg, lend, lcount;
};
#endif

// The espcoredump component headers are not exported to component builds, so
// mirror the two summary types the adapter reads (esp_core_dump_types.h,
// ESP-IDF 5.2). Sizes must match the on-flash summary layout.
constexpr uint32_t CoreDumpTaskNameLength = 16;
constexpr uint32_t CoreDumpBacktraceLength = 32;
constexpr uint32_t CoreDumpStackDumpLength = 32;

struct CoreDumpExtraInfo {
#if CONFIG_IDF_TARGET_ARCH_XTENSA
    uint32_t exc_cause;
    uint32_t exc_vaddr;
    uint32_t exc_a[16];
    uint32_t epcx_reg_bits;
    uint32_t epcx[4];
    struct {
        uint32_t depth;
        uint32_t bt[CoreDumpBacktraceLength];
        bool corrupted;
    } exc_bt_info;
#else
    uint32_t mcause;
    uint32_t mtval;
    uint32_t ra;
    uint32_t sp;
    struct {
        uint32_t dump_size;
        uint32_t stackdump[CoreDumpStackDumpLength];
    } exc_bt_info;
#endif
};

struct CoreDumpSummary {
    uint32_t version;
    char exc_task[CoreDumpTaskNameLength];
    uint32_t exc_pc;
    uint32_t exc_pc4;
    uint32_t exc_a[16];
    uint32_t exc_excvaddr;
    uint32_t exc_cause;
    CoreDumpExtraInfo ex_info;
    void* exc_tcb;
};

struct CoredumpReportDetail {
    static constexpr uint32_t StackWords = 256;

    CrashReportDetailKind kind = CrashReportDetailKind::Esp32Coredump;
    bool valid = false;
    char diagnostic[192]{};
    char task[CoreDumpTaskNameLength + 1]{};
    char panicReason[128]{};
    uint32_t imageSize = 0;
    uint32_t partitionSize = 0;
    uint32_t stackBase = 0;
    uint32_t stackCount = 0;
    uint32_t stack[StackWords]{};

#if CONFIG_IDF_TARGET_ARCH_XTENSA
    XtExcFrameHead frame{};
    bool frameValid = false;
    uint32_t backtrace[CoreDumpBacktraceLength]{};
    uint32_t backtraceDepth = 0;
    bool backtraceCorrupted = false;
#endif
};

} // namespace esp32
} // namespace arch
} // namespace boothealth
