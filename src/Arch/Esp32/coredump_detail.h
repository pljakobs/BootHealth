#pragma once

#include <BootHealth/BootHealth.h>

#include <esp_core_dump.h>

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

struct CoredumpReportDetail {
    static constexpr uint32_t StackWords = 256;

    CrashReportDetailKind kind = CrashReportDetailKind::Esp32Coredump;
    bool valid = false;
    char diagnostic[192]{};
    char task[sizeof(esp_core_dump_summary_t::exc_task) + 1]{};
    char panicReason[128]{};
    uint32_t imageSize = 0;
    uint32_t partitionSize = 0;
    uint32_t stackBase = 0;
    uint32_t stackCount = 0;
    uint32_t stack[StackWords]{};

#if CONFIG_IDF_TARGET_ARCH_XTENSA
    XtExcFrameHead frame{};
    bool frameValid = false;
    uint32_t backtrace[sizeof(esp_core_dump_bt_info_t::bt) / sizeof(uint32_t)]{};
    uint32_t backtraceDepth = 0;
    bool backtraceCorrupted = false;
#endif
};

} // namespace esp32
} // namespace arch
} // namespace boothealth
