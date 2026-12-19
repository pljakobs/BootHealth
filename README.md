# BootHealth

Standalone Boot Health library for ESP8266/ESP32 firmware.

The platform-neutral core owns **Crash Evidence**, the **Boot State Store**,
**Crash Loop Guard** decisions, **Healthy Boot** reset, **Boot Partition**
semantics, deliberate-restart policy, and crash-report formatting.
Architecture-specific source directories implement the two platform factories;
`component.mk` selects `src/Arch/$(SMING_ARCH)` so shared code has no `ARCH_*`
branches.

OTA remains outside this module. The application adapts its OTA partition API
to `IBootPartitionSelector` and `System.restart()` to `IRebooter`; BootHealth
only requests a partition switch or a deliberate restart.

## API

Include `<BootHealth/BootHealth.h>` and use the `boothealth` namespace:

- `ICrashEvidenceStore` / `NullCrashEvidenceStore` — read and clear crash evidence.
- `IBootStateStore` / `NullBootStateStore` — load and save persisted boot state.
- `BootLoopGuard` — evaluates unexpected/deliberate reboots and marks Healthy Boot;
  its partition-switch action is `BootLoopAction::SwitchPartition`.
- `BootPartition` / `IBootPartitionSelector` — platform-neutral current/next
  boot-partition value and the firmware adapter seam over its OTA partition API.
- `IRebooter` — firmware adapter seam over `System.restart()`.
- `BootHealth` — captures/clears evidence, evaluates boot decisions, records
  deliberate restarts, applies requested partition switches and calls the
  injected rebooter via `requestRestart(RestartReason, delayMs)`.
- `CrashEvidence::reportDetail` — opaque, architecture-owned detail consumed by
  the build-selected report formatter.
- `IReportSink::write(Level, const char*)` — line-oriented output contract.
- `writeCrashReport(evidence, context, messageSink, dumpSink)` — formats unprefixed
  report lines. `messageSink` receives status lines; `dumpSink` receives
  register/stack lines. The one-sink overload sends both streams to the same sink.
  The application adds its own log prefix.
- `platformCrashEvidenceStore(config)` / `platformBootStateStore(config)` —
  architecture factories. On ESP8266 the config selects RTC slot/size/magic so
  firmware can place the crash dump and boot-status state without rebuilding the
  library. Other architectures ignore it.

`requestRestart()` first persists the restart as deliberate so it is not counted
as another crash on the next boot. For `RestartReason::PartitionSwitch` it also
selects the next boot partition through `IBootPartitionSelector`; if that fails,
the crash-loop switch accounting is rolled back and no reboot occurs. OTA
callers use `RestartReason::OtaComplete` or `OtaRecovery` because their workflow
already selected its target partition.

The library does not depend on Sming `Print`/`Stream`, `cdebug_*`, UDP syslog, or
process-global stdout. Consumers adapt the sinks to their own transports.

## Architecture adapters

- `Esp8266`: RTC-backed crash evidence and boot state. Defaults preserve the
  firmware layout (crash slot 68 / 240 bytes, boot-state slot 128 / 8 bytes,
  magics configurable). The pre-reset `custom_crash_callback` is owned by the
  adapter and writes to the configured crash slot.
- `Esp32`: flash coredump summary, exception frame, backtrace and raw stack,
  plus retained boot state. The adapter reads the ESP-IDF coredump headers via
  build-selected include paths and emits the ESP-IDF panic layout so decoders
  keep working.
- `Host`: no-op crash evidence and in-memory boot state.

## Tests

The core test suite is a Sming Host application (`tests/`) that uses fake
stores and capture sinks through the public interfaces. It builds the library
through `component.mk` (`COMPONENT_DEPENDS += BootHealth`), so CI exercises the
same path selection real firmware uses. Run it with:

```sh
sh tests/run.sh
```

`SMING_HOME` must point at the Sming framework root. The suite prints
`PASS: BootHealth library core` and exits 0 on success.

## Samples

`samples/` contains Sming applications (based on the Sming skeleton layout)
for crash reports, boot-partition management, OTA interaction and
`BootLoopGuard`. Each sample builds for `Host`, `Esp8266`, `Esp32` and
`esp32c3` (`SMING_ARCH=Esp32 SMING_SOC=esp32c3`). Run all of them as host
tests with:

```sh
sh samples/run.sh
```

See `samples/README.md` for the sample index and per-target build commands.
