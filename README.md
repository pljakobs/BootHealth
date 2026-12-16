# BootHealth

Standalone Boot Health library for ESP8266/ESP32 firmware.

The platform-neutral core owns **Crash Evidence**, the **Boot State Store**,
**Crash Loop Guard** decisions, **Healthy Boot** reset, and crash-report
formatting. Architecture-specific source directories implement the two platform
factories; `component.mk` selects `src/Arch/$(SMING_ARCH)` so shared code has no
`ARCH_*` branches.

## API

Include `<BootHealth/BootHealth.h>` and use the `boothealth` namespace:

- `ICrashEvidenceStore` / `NullCrashEvidenceStore` — read and clear crash evidence.
- `IBootStateStore` / `NullBootStateStore` — load and save persisted boot state.
- `BootLoopGuard` — evaluates unexpected/deliberate reboots and marks Healthy Boot.
- `BootHealth` — captures and clears evidence through a store.
- `CrashEvidence::reportDetail` — opaque, architecture-owned detail consumed by
  the build-selected report formatter.
- `IReportSink::write(Level, const char*)` — line-oriented output contract.
- `writeCrashReport(evidence, context, messageSink, dumpSink)` — formats report lines.
  `messageSink` receives status lines; `dumpSink` receives register/stack lines.
  The one-sink overload sends both streams to the same sink.
- `platformCrashEvidenceStore()` / `platformBootStateStore()` — architecture factories.

The library does not depend on Sming `Print`/`Stream`, `cdebug_*`, UDP syslog, or
process-global stdout. Consumers adapt the sinks to their own transports. Report
lines intentionally keep the `Application::reportCrashDump:` prefix so existing
log-service decoders keep working.

## Architecture adapters

- `Esp8266`: RTC-backed crash evidence at slot 68, including the pre-reset
  `custom_crash_callback`, and RTC-backed boot state at slot 128.
- `Esp32`: flash coredump summary, exception frame, backtrace and raw stack,
  plus retained boot state. The adapter reads the ESP-IDF coredump headers via
  build-selected include paths and emits the ESP-IDF panic layout so decoders
  keep working.
- `Host`: no-op crash evidence and in-memory boot state.

## Tests

The core test suite uses fake stores and capture sinks through the public
interfaces:

```sh
c++ -std=c++17 -Wall -Wextra -Werror -Iinclude \
  src/crash_report.cpp src/Arch/Host/crash_report_format.cpp \
  tests/boot_health_test.cpp -o /tmp/boothealth-test
/tmp/boothealth-test
```
