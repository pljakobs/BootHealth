#include <BootHealth/BootHealth.h>
#include "crash_report_internal.h"

#include <cstdarg>
#include <cstdio>

namespace boothealth {
namespace internal {
namespace {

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
    // ESP8266 reset reasons: 2=exception, 4=soft WDT, 5=task WDT, 6=ext WDT/panic class.
    return reason == 2 || reason == 4 || reason == 5 || reason == 6;
}

} // namespace

void writeCommonCrashReport(const CrashEvidence& evidence, const CrashReportContext& context,
                            IReportSink& messageSink, IReportSink& dumpSink)
{
    char buf[192];
    line(messageSink, Level::Info, "Application::reportCrashDump: Application::reportCrashDump");

    if(evidence.present) {
        if(evidence.coredump) {
            line(messageSink, Level::Warning, "Application::reportCrashDump: *** ESP32 CORE DUMP AVAILABLE ***");
            format(dumpSink, Level::Warning, buf, sizeof(buf),
                   "Application::reportCrashDump: coredump address=0x%08x size=%u bytes",
                   static_cast<unsigned>(evidence.coredumpAddress), static_cast<unsigned>(evidence.coredumpSize));
            return;
        }

        if(evidence.stackOverflow) {
            line(messageSink, Level::Error, "Application::reportCrashDump: *** STACK POINTER OUT OF BOUNDS ***");
            format(dumpSink, Level::Error, buf, sizeof(buf),
                   "Application::reportCrashDump: Corrupted SP: 0x%08x (Valid DRAM range: 0x3FFE8000 - 0x3FFFFFFF)",
                   static_cast<unsigned>(evidence.stackBase));
            format(dumpSink, Level::Warning, buf, sizeof(buf),
                   "Application::reportCrashDump: pc=0x%08x sp=0x%08x excvaddr=0x%08x",
                   static_cast<unsigned>(evidence.epc1), static_cast<unsigned>(evidence.stackBase),
                   static_cast<unsigned>(evidence.excvaddr));
            format(dumpSink, Level::Warning, buf, sizeof(buf),
                   "Application::reportCrashDump: epc1=0x%08x epc2=0x%08x epc3=0x%08x exccause=%u depc=0x%08x reason=%u",
                   static_cast<unsigned>(evidence.epc1), static_cast<unsigned>(evidence.epc2),
                   static_cast<unsigned>(evidence.epc3), static_cast<unsigned>(evidence.exccause),
                   static_cast<unsigned>(evidence.depc), static_cast<unsigned>(evidence.reason));
            line(dumpSink, Level::Error, "Application::reportCrashDump: Stack dump skipped to prevent secondary execution fault.");
            return;
        }

        format(dumpSink, Level::Warning, buf, sizeof(buf),
               "Application::reportCrashDump: pc=0x%08x sp=0x%08x excvaddr=0x%08x",
               static_cast<unsigned>(evidence.epc1), static_cast<unsigned>(evidence.stackBase),
               static_cast<unsigned>(evidence.excvaddr));
        format(dumpSink, Level::Warning, buf, sizeof(buf),
               "Application::reportCrashDump: epc2=0x%08x epc3=0x%08x exccause=%u depc=0x%08x reason=%u",
               static_cast<unsigned>(evidence.epc2), static_cast<unsigned>(evidence.epc3),
               static_cast<unsigned>(evidence.exccause), static_cast<unsigned>(evidence.depc),
               static_cast<unsigned>(evidence.reason));
        line(dumpSink, Level::Warning, "Application::reportCrashDump: Stack dump:");
        uint32_t addr = evidence.stackBase;
        const uint32_t count = evidence.stackCount > CrashEvidence::MaxStackWords ? CrashEvidence::MaxStackWords : evidence.stackCount;
        for(uint32_t i = 0; i < count; i += 4, addr += 16) {
            uint32_t w0 = evidence.stackWords[i];
            uint32_t w1 = (i + 1 < count) ? evidence.stackWords[i + 1] : 0;
            uint32_t w2 = (i + 2 < count) ? evidence.stackWords[i + 2] : 0;
            uint32_t w3 = (i + 3 < count) ? evidence.stackWords[i + 3] : 0;
            format(dumpSink, Level::Warning, buf, sizeof(buf),
                   "Application::reportCrashDump: %08x:  %08x %08x %08x %08x",
                   static_cast<unsigned>(addr), static_cast<unsigned>(w0), static_cast<unsigned>(w1),
                   static_cast<unsigned>(w2), static_cast<unsigned>(w3));
        }
        return;
    }

    if(context.hasResetInfo && isCrashResetReason(context.resetReason)) {
        line(messageSink, Level::Warning, "Application::reportCrashDump: *** CRASH REBOOT DETECTED ***");
        format(dumpSink, Level::Warning, buf, sizeof(buf),
               "Application::reportCrashDump: pc=0x%08x excvaddr=0x%08x reason=%u exccause=%u",
               static_cast<unsigned>(context.epc1), static_cast<unsigned>(context.excvaddr),
               static_cast<unsigned>(context.resetReason), static_cast<unsigned>(context.exccause));
        format(dumpSink, Level::Warning, buf, sizeof(buf),
               "Application::reportCrashDump: epc2=0x%08x epc3=0x%08x",
               static_cast<unsigned>(context.epc2), static_cast<unsigned>(context.epc3));
    }
}

} // namespace internal

void writeCrashReport(const CrashEvidence& evidence, const CrashReportContext& context,
                      IReportSink& messageSink, IReportSink& dumpSink)
{
    internal::platformCrashReportFormatter().write(evidence, context, messageSink, dumpSink);
}

} // namespace boothealth
