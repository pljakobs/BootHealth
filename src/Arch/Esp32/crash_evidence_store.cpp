#include <BootHealth/BootHealth.h>

#include <esp_core_dump.h>
#include <esp_err.h>

namespace boothealth {
namespace {

class Esp32CoredumpCrashEvidenceStore final : public ICrashEvidenceStore {
public:
    CrashEvidence read() override
    {
        CrashEvidence evidence{};
        size_t address = 0;
        size_t size = 0;
        if(esp_core_dump_image_get(&address, &size) != ESP_OK) {
            return evidence;
        }
        evidence.present = true;
        evidence.coredump = true;
        evidence.coredumpAddress = static_cast<uint32_t>(address);
        evidence.coredumpSize = static_cast<uint32_t>(size);
        return evidence;
    }

    void clear() override
    {
        esp_core_dump_image_erase();
    }
};

} // namespace

ICrashEvidenceStore& platformCrashEvidenceStore()
{
    static Esp32CoredumpCrashEvidenceStore store;
    return store;
}

} // namespace boothealth
