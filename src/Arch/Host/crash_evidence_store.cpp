#include <BootHealth/BootHealth.h>

namespace boothealth {

ICrashEvidenceStore& platformCrashEvidenceStore(const CrashStoreConfig&)
{
    static NullCrashEvidenceStore store;
    return store;
}

} // namespace boothealth
