#pragma once

#include <BootHealth/BootHealth.h>

#include <cstdint>

// Sming component builds do not export the IDF sdkconfig macros, so derive
// the architecture from the compiler-defined target macro instead.
#if defined(__riscv)
#define BOOTHEALTH_ESP32_RISCV 1
#else
#define BOOTHEALTH_ESP32_RISCV 0
#endif

namespace boothealth {
namespace arch {
namespace esp32 {

#if !BOOTHEALTH_ESP32_RISCV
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

// esp_core_dump.h is exported, but the summary layout is arch-specific and
// gated behind sdkconfig macros that Sming component builds do not define.
// Mirror the on-flash summary layout (ESP-IDF 5.2) instead; sizes must match.
constexpr uint32_t CoreDumpTaskNameLength = 16;
constexpr uint32_t CoreDumpBacktraceLength = 16;
constexpr uint32_t CoreDumpStackDumpLength = 32;

struct CoreDumpBtInfo {
#if !BOOTHEALTH_ESP32_RISCV
    uint32_t bt[CoreDumpBacktraceLength];
    uint32_t depth;
    bool corrupted;
#else
    uint8_t stackdump[CoreDumpStackDumpLength];
    uint32_t dump_size;
#endif
};

struct CoreDumpExtraInfo {
#if !BOOTHEALTH_ESP32_RISCV
    uint32_t exc_cause;
    uint32_t exc_vaddr;
    uint32_t exc_a[16];
    uint32_t epcx[4];
    uint8_t epcx_reg_bits;
#else
    uint32_t mstatus;
    uint32_t mtvec;
    uint32_t mcause;
    uint32_t mtval;
    uint32_t ra;
    uint32_t sp;
    uint32_t exc_a[8];
#endif
};

struct CoreDumpSummary {
    uint32_t exc_tcb;
    char exc_task[CoreDumpTaskNameLength];
    uint32_t exc_pc;
    CoreDumpBtInfo exc_bt_info;
    uint32_t core_dump_version;
    uint8_t app_elf_sha256[33];
    CoreDumpExtraInfo ex_info;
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

#if !BOOTHEALTH_ESP32_RISCV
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
