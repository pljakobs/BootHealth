#include "../../crash_report_internal.h"

namespace boothealth {
namespace internal {
namespace {

class CommonCrashReportFormatter final : public ICrashReportFormatter {
public:
    void write(const CrashEvidence& evidence, const CrashReportContext& context,
               IReportSink& messageSink, IReportSink& dumpSink) override
    {
        writeCommonCrashReport(evidence, context, messageSink, dumpSink);
    }
};

} // namespace

ICrashReportFormatter& platformCrashReportFormatter()
{
    static CommonCrashReportFormatter formatter;
    return formatter;
}

} // namespace internal
} // namespace boothealth
