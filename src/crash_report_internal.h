#pragma once

#include <BootHealth/BootHealth.h>

namespace boothealth {
namespace internal {

class ICrashReportFormatter {
public:
    virtual ~ICrashReportFormatter() = default;
    virtual void write(const CrashEvidence& evidence, const CrashReportContext& context,
                       IReportSink& messageSink, IReportSink& dumpSink) = 0;
};

// Platform-neutral ESP8266/Host line formatting, used by the simple arch formatters.
void writeCommonCrashReport(const CrashEvidence& evidence, const CrashReportContext& context,
                            IReportSink& messageSink, IReportSink& dumpSink);

// Build-selected formatter factory. One implementation is linked per architecture.
ICrashReportFormatter& platformCrashReportFormatter();

} // namespace internal
} // namespace boothealth
