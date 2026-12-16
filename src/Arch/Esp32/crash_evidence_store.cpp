#include <BootHealth/BootHealth.h>

#include <cstddef>
#include <cstdint>

extern "C" {
typedef int esp_err_t;
esp_err_t esp_core_dump_image_get(size_t* out_addr, size_t* out_size);
esp_err_t esp_core_dump_image_erase(void);
}

#ifndef ESP_OK
#define ESP_OK 0
#endif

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
