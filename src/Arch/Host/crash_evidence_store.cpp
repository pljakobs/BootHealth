#include <BootHealth/BootHealth.h>

namespace boothealth {

ICrashEvidenceStore& platformCrashEvidenceStore()
{
    static NullCrashEvidenceStore store;
    return store;
}

} // namespace boothealth
