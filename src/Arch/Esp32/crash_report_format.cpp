#include "../../crash_report_internal.h"
#include "coredump_detail.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace boothealth {
namespace internal {
namespace {

using Detail = arch::esp32::CoredumpReportDetail;

void line(IReportSink& sink, Level level, const char* text)
{
    sink.write(level, text);
}

void format(IReportSink& sink, Level level, char* buf, size_t bufSize, const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, bufSize, fmt, args);
    va_end(args);
    sink.write(level, buf);
}

bool isCrashResetReason(uint32_t reason)
{
    // 2=exception, 4=soft WDT, 5=task/ext WDT. ESP32 rst_info carries no
    // exception registers, so these values come from the application context.
    return reason == 2 || reason == 4 || reason == 5;
}

void writeCoredumpReport(const Detail& detail, const CrashEvidence& evidence,
                         const CrashReportContext& context, IReportSink& messageSink,
                         IReportSink& dumpSink)
{
    char buf[192];
    const uint32_t reason = evidence.reason != 0 ? evidence.reason : context.resetReason;

    if(detail.diagnostic[0] != '\0') {
        format(messageSink, Level::Error, buf, sizeof(buf),
               "Application::reportCrashDump: %s", detail.diagnostic);
    }

    if(!detail.valid) {
        if(context.hasResetInfo && isCrashResetReason(context.resetReason)) {
            format(messageSink, Level::Warning, buf, sizeof(buf),
                   "Application::reportCrashDump: *** CRASH REBOOT DETECTED *** reason=%u, no core dump found (partition %u bytes, dump may not have fit)",
                   static_cast<unsigned>(context.resetReason), static_cast<unsigned>(detail.partitionSize));
        }
        return;
    }

    if(detail.panicReason[0] != '\0') {
        format(messageSink, Level::Warning, buf, sizeof(buf),
               "Application::reportCrashDump: *** CORE DUMP FOUND *** task=%s image=%u/%u bytes reason=%s",
               detail.task, static_cast<unsigned>(detail.imageSize),
               static_cast<unsigned>(detail.partitionSize), detail.panicReason);
    } else {
        format(messageSink, Level::Warning, buf, sizeof(buf),
               "Application::reportCrashDump: *** CORE DUMP FOUND *** task=%s image=%u/%u bytes",
               detail.task, static_cast<unsigned>(detail.imageSize),
               static_cast<unsigned>(detail.partitionSize));
    }

    format(dumpSink, Level::Warning, buf, sizeof(buf),
           "Application::reportCrashDump: pc=0x%08x sp=0x%08x excvaddr=0x%08x exccause=%u reason=%u",
           static_cast<unsigned>(evidence.epc1), static_cast<unsigned>(evidence.stackBase),
           static_cast<unsigned>(evidence.excvaddr), static_cast<unsigned>(evidence.exccause),
           static_cast<unsigned>(reason));

#if CONFIG_IDF_TARGET_ARCH_XTENSA
    if(detail.frameValid) {
        const auto& f = detail.frame;
        line(dumpSink, Level::Warning, "Application::reportCrashDump: Core  0 register dump:");
        format(dumpSink, Level::Warning, buf, sizeof(buf),
               "Application::reportCrashDump: PC      : 0x%08x  PS      : 0x%08x  A0      : 0x%08x  A1      : 0x%08x",
               static_cast<unsigned>(f.pc), static_cast<unsigned>(f.ps),
               static_cast<unsigned>(f.a[0]), static_cast<unsigned>(f.a[1]));
        format(dumpSink, Level::Warning, buf, sizeof(buf),
               "Application::reportCrashDump: A2      : 0x%08x  A3      : 0x%08x  A4      : 0x%08x  A5      : 0x%08x",
               static_cast<unsigned>(f.a[2]), static_cast<unsigned>(f.a[3]),
               static_cast<unsigned>(f.a[4]), static_cast<unsigned>(f.a[5]));
        format(dumpSink, Level::Warning, buf, sizeof(buf),
               "Application::reportCrashDump: A6      : 0x%08x  A7      : 0x%08x  A8      : 0x%08x  A9      : 0x%08x",
               static_cast<unsigned>(f.a[6]), static_cast<unsigned>(f.a[7]),
               static_cast<unsigned>(f.a[8]), static_cast<unsigned>(f.a[9]));
        format(dumpSink, Level::Warning, buf, sizeof(buf),
               "Application::reportCrashDump: A10     : 0x%08x  A11     : 0x%08x  A12     : 0x%08x  A13     : 0x%08x",
               static_cast<unsigned>(f.a[10]), static_cast<unsigned>(f.a[11]),
               static_cast<unsigned>(f.a[12]), static_cast<unsigned>(f.a[13]));
        format(dumpSink, Level::Warning, buf, sizeof(buf),
               "Application::reportCrashDump: A14     : 0x%08x  A15     : 0x%08x  SAR     : 0x%08x  EXCCAUSE: 0x%08x",
               static_cast<unsigned>(f.a[14]), static_cast<unsigned>(f.a[15]),
               static_cast<unsigned>(f.sar), static_cast<unsigned>(f.exccause));
        format(dumpSink, Level::Warning, buf, sizeof(buf),
               "Application::reportCrashDump: EXCVADDR: 0x%08x  LBEG    : 0x%08x  LEND    : 0x%08x  LCOUNT  : 0x%08x",
               static_cast<unsigned>(f.excvaddr), static_cast<unsigned>(f.lbeg),
               static_cast<unsigned>(f.lend), static_cast<unsigned>(f.lcount));
    }

    {
        char bt[sizeof(detail.backtrace) * 11 + 32];
        size_t pos = 0;
        for(uint32_t i = 0; i < detail.backtraceDepth && pos < sizeof(bt); ++i) {
            const int written = snprintf(bt + pos, sizeof(bt) - pos, " 0x%08x",
                                         static_cast<unsigned>(detail.backtrace[i]));
            if(written < 0 || static_cast<size_t>(written) >= sizeof(bt) - pos) {
                break;
            }
            pos += static_cast<size_t>(written);
        }
        if(detail.backtraceCorrupted && pos < sizeof(bt)) {
            snprintf(bt + pos, sizeof(bt) - pos, " |<-CORRUPTED");
        }
        bt[sizeof(bt) - 1] = '\0';
        format(dumpSink, Level::Warning, buf, sizeof(buf),
               "Application::reportCrashDump: Backtrace:%s", bt);
    }
#else
    line(dumpSink, Level::Warning, "Application::reportCrashDump: Core  0 register dump:");
    format(dumpSink, Level::Warning, buf, sizeof(buf),
           "Application::reportCrashDump: MEPC    : 0x%08x  RA      : 0x%08x  SP      : 0x%08x",
           static_cast<unsigned>(evidence.epc1), static_cast<unsigned>(evidence.depc),
           static_cast<unsigned>(evidence.stackBase));
    format(dumpSink, Level::Warning, buf, sizeof(buf),
           "Application::reportCrashDump: MCAUSE  : 0x%08x  MTVAL   : 0x%08x",
           static_cast<unsigned>(evidence.exccause), static_cast<unsigned>(evidence.excvaddr));
#endif

    if(detail.stackCount > 0) {
        line(dumpSink, Level::Warning, "Application::reportCrashDump: Stack memory:");
        uint32_t addr = detail.stackBase;
        for(uint32_t i = 0; i < detail.stackCount; i += 8, addr += 32) {
            uint32_t w[8]{};
            memcpy(w, &detail.stack[i], std::min<uint32_t>(8, detail.stackCount - i) * sizeof(uint32_t));
            format(dumpSink, Level::Warning, buf, sizeof(buf),
                   "Application::reportCrashDump: %08x: 0x%08x 0x%08x 0x%08x 0x%08x 0x%08x 0x%08x 0x%08x 0x%08x",
                   static_cast<unsigned>(addr), static_cast<unsigned>(w[0]), static_cast<unsigned>(w[1]),
                   static_cast<unsigned>(w[2]), static_cast<unsigned>(w[3]), static_cast<unsigned>(w[4]),
                   static_cast<unsigned>(w[5]), static_cast<unsigned>(w[6]), static_cast<unsigned>(w[7]));
        }
    }
    line(dumpSink, Level::Warning, "Application::reportCrashDump: *** END OF CORE DUMP ***");
}

class Esp32CrashReportFormatter final : public ICrashReportFormatter {
public:
    void write(const CrashEvidence& evidence, const CrashReportContext& context,
               IReportSink& messageSink, IReportSink& dumpSink) override
    {
        if(evidence.reportDetailKind != CrashReportDetailKind::Esp32Coredump ||
           evidence.reportDetail == nullptr) {
            writeCommonCrashReport(evidence, context, messageSink, dumpSink);
            return;
        }

        line(messageSink, Level::Info, "Application::reportCrashDump: Application::reportCrashDump");
        auto detail = static_cast<const Detail*>(evidence.reportDetail);
        writeCoredumpReport(*detail, evidence, context, messageSink, dumpSink);
    }
};

} // namespace

ICrashReportFormatter& platformCrashReportFormatter()
{
    static Esp32CrashReportFormatter formatter;
    return formatter;
}

} // namespace internal
} // namespace boothealth
