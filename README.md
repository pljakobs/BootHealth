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

## Use cases

- **Crash-loop protection.** The firmware reboots repeatedly because the new
  image crashes at boot. `BootLoopGuard` counts unexpected reboots; once the
  count reaches `crashLoopThreshold` it decides to switch to the other boot
  partition, and after `maxPartitionSwitches` switches it gives up and stays
  put until a power-cycle, re-flash or successful OTA.
- **Crash reporting.** After a crash the application captures the evidence
  (reset reason, exception registers, stack words or coredump summary), clears
  the store, and formats a report through `writeCrashReport()` into its own
  log transport.
- **Deliberate restarts that must not count as crashes.** OTA completion,
  recovery reboots, user-requested restarts and crash-loop partition switches
  all go through `requestRestart()`, which persists the restart as deliberate
  so the next boot does not increment the crash counter.
- **Healthy-boot reset.** Once the firmware has run stably for a while, the
  application calls `markHealthy()` to reset the boot/switch counters so an
  isolated crash later does not inherit stale counts.
- **Host-side testing.** The `Host` architecture provides no-op/in-memory
  stores, so the same core logic can be exercised in unit tests and samples
  without hardware.

## How it works per platform

The core is identical everywhere; only the two factories and the report
formatter change with `SMING_ARCH`:

| Concern | Esp8266 | Esp32 | Host |
|---|---|---|---|
| Crash evidence | RTC memory block written by the adapter's pre-reset `custom_crash_callback` | ESP-IDF flash coredump (summary, exception frame, backtrace, raw stack) | none (`NullCrashEvidenceStore`) |
| Boot state | RTC memory block | `RTC_NOINIT_ATTR` RAM block (survives soft reset, not power loss) | in-memory |
| Report format | common formatter (registers + stack words) | ESP-IDF panic layout so existing decoders keep working | common formatter |

### ESP8266

- The adapter registers `custom_crash_callback`, which Sming invokes before a
  crash reset. It writes reset info, exception registers and up to
  `CrashEvidence::MaxStackWords` stack words into a configurable RTC slot
  (`CrashStoreConfig`: default slot 68, 240 bytes, magics configurable) so the
  firmware can place the dump without rebuilding the library.
- Boot state lives in a second configurable RTC slot (`BootStateStoreConfig`:
  default slot 128, 8 bytes). RTC memory survives soft resets, which is exactly
  what the crash-loop counter needs.
- `read()` validates the magic (including a distinct overflow magic) and
  returns an empty evidence struct when the block was never written or is too
  small; `clear()` rewrites the magic so the next boot sees no evidence.

### ESP32

- The adapter reads the ESP-IDF flash coredump partition directly (headers via
  build-selected include paths in `component.mk`). It extracts the panic
  reason, exception frame, backtrace and the crashed task's stack, and hands
  the arch-owned detail to the ESP32 report formatter, which emits the
  ESP-IDF panic layout so existing decoder tooling keeps working.
- Consuming a usable coredump image erases it, so `clear()` is a no-op.
- Boot state uses `RTC_NOINIT_ATTR`, which survives soft resets on ESP32.
  `BootStateStoreConfig` is ignored on this architecture.

### Host

- No-op crash evidence and an in-memory boot state store. Useful for unit
  tests, the sample applications and CI; nothing persists across runs.

### Required flash layout (ESP32)

For crash capture to work on ESP32, the firmware's partition table must
contain a data partition with subtype `coredump`, and the sdkconfig must
enable flash ELF coredumps:

```json
"coredump": {
    "device": "spiFlash",
    "address": "0x003f6000",
    "size": "32K",
    "type": "data",
    "subtype": "coredump"
}
```

```
CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH=y
CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF=y
```

The adapter locates the partition by type/subtype (label is irrelevant), so
the address and size are free to choose; 32K is the size used by the
Lightinator firmware layouts. If the partition is missing, the adapter does
not fail the boot: `readEvidence()` reports the diagnostic
`"no coredump partition, crashes cannot be captured"` and the report
formatter emits it as an `Level::Error` line (plus
`"*** CRASH REBOOT DETECTED *** ... no core dump found"` when a crash reset
was detected). If flash coredumps are disabled in sdkconfig, the diagnostic
is `"flash ELF core dumps are disabled in sdkconfig"`.

ESP8266 needs no partition for this: crash evidence and boot state live in
configurable RTC memory slots (see above).

## Usage in an application

### 1. Compose the object

Inject the platform stores plus firmware adapters for partition selection and
rebooting. The library never calls platform APIs directly:

```cpp
#include <BootHealth/BootHealth.h>

class MyPartitionSelector : public boothealth::IBootPartitionSelector {
public:
    boothealth::BootPartition current() const override { /* from your OTA API */ }
    boothealth::BootPartition next() const override { /* from your OTA API */ }
    bool selectNext(const boothealth::BootPartition& p) override { /* set boot partition */ }
};

class MyRebooter : public boothealth::IRebooter {
public:
    void restart(uint32_t delayMs) override { /* System.restart(delayMs) */ }
};

MyPartitionSelector selector;
MyRebooter rebooter;

boothealth::BootHealthConfig config;
config.crashLoopThreshold = 5;   // unexpected boots before switching partition
config.maxPartitionSwitches = 2; // switch budget before giving up

boothealth::BootHealth bootHealth(
    boothealth::platformCrashEvidenceStore(), // ESP8266: pass CrashStoreConfig to relocate
    boothealth::platformBootStateStore(),     // ESP8266: pass BootStateStoreConfig to relocate
    selector, rebooter, config);
```

### 2. Boot sequence

At startup, capture and clear crash evidence, then evaluate the boot:

```cpp
bootHealth.captureCrashEvidence();
if (bootHealth.hasCrashEvidence()) {
    // keep bootHealth.crashEvidence() for reporting, then clear the store
    bootHealth.clearCrashEvidence();
}

// deliberate = the reset reason indicates a software restart, not a crash
const auto decision = bootHealth.evaluateBoot(deliberate);
switch (decision.action) {
case boothealth::BootLoopAction::Normal:
    break; // keep running
case boothealth::BootLoopAction::SwitchPartition:
    // requestRestart() selects the next partition and reboots; on failure it
    // rolls the switch accounting back and returns PartitionSelectFailed
    bootHealth.requestRestart(boothealth::RestartReason::PartitionSwitch, 100);
    break;
case boothealth::BootLoopAction::GiveUp:
    // switch budget exhausted; stay on the current partition
    break;
}
```

### 3. Mark healthy

After the firmware has run stably (e.g. a timer fired), reset the counters:

```cpp
bootHealth.markHealthy();
```

### 4. Deliberate restarts

Route every intentional reboot through `requestRestart()` so it is not counted
as a crash:

```cpp
bootHealth.requestRestart(boothealth::RestartReason::OtaComplete);   // OTA already picked the target
bootHealth.requestRestart(boothealth::RestartReason::OtaRecovery);
bootHealth.requestRestart(boothealth::RestartReason::UserRequest);
```

`requestRestart()` first persists the restart as deliberate. For
`RestartReason::PartitionSwitch` it also selects the next boot partition
through `IBootPartitionSelector`; if that fails, the crash-loop switch
accounting is rolled back and no reboot occurs. OTA callers use
`OtaComplete` or `OtaRecovery` because their workflow already selected its
target partition.

### 5. Crash reports

Implement `IReportSink` for your log transport and format the captured
evidence. Lines are unprefixed; the application owns the prefix:

```cpp
class MySink : public boothealth::IReportSink {
public:
    void write(boothealth::Level level, const char* line) override {
        // route to your log with the level and your own prefix
    }
};

boothealth::CrashReportContext context{};
context.hasResetInfo = true;
context.resetReason = resetReason;
// fill exccause/epc1..3/excvaddr/depc on ESP32 if available

MySink sink;
boothealth::writeCrashReport(bootHealth.crashEvidence(), context, sink);
```

`messageSink` receives status lines; `dumpSink` receives register/stack lines.
The one-sink overload sends both streams to the same sink.

The library does not depend on Sming `Print`/`Stream`, `cdebug_*`, UDP syslog,
or process-global stdout. Consumers adapt the sinks to their own transports.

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
