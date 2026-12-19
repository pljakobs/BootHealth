# BootHealth samples

Each sample is a Sming application based on the
[SmingSkeletonApp](https://github.com/SmingHub/SmingSkeletonApp) layout:
`Makefile` (includes `project.mk`), `component.mk` (pulls BootHealth in via
`COMPONENT_DEPENDS` from the `libs/BootHealth` submodule), `Kconfig`,
`app/application.cpp` with `void init()`, and the skeleton's `src/Arch/`,
`libs/.patches/` and `tests/` directories.

After cloning, initialize the library submodule (non-recursively — the
`libs/BootHealth` gitlinks are self-referential, so `--recursive` would clone
the repo into itself):

```sh
git submodule update --init \
  samples/crash-report/libs/BootHealth \
  samples/boot-partition-management/libs/BootHealth \
  samples/ota-integration/libs/BootHealth \
  samples/boot-loop-guard/libs/BootHealth \
  tests/libs/BootHealth
```

## Targets

All samples build for:

| Target | Command (inside the sample directory) |
|---|---|
| Host | `make SMING_ARCH=Host` |
| Esp8266 | `make SMING_ARCH=Esp8266` |
| Esp32 | `make SMING_ARCH=Esp32` |
| esp32c3 | `make SMING_ARCH=Esp32 SMING_SOC=esp32c3` |

`SMING_HOME` must point at the Sming framework root.

Run all of them as host tests from the library root:

```sh
sh samples/run.sh
```

The script builds each sample for Host and runs it headless
(`--nonet --pause=0 --exitpause=0 --loopcount=1`), so it doubles as the host
test entry point.

## Logging

Sample output goes through the `SAMPLE_LOG` macro defined in each sample's
`src/fakes.h`: `m_printf` on ESP8266/ESP32, `std::printf` elsewhere. This
keeps bare `puts`/`printf` references out of the ESP link — a direct
`std::printf` call would pull newlib's `puts.o` into the Esp8266 link and
collide with Sming's `libc_replacements.o` (the firmware itself never
references bare `puts`, which is why it never hits this).

## Samples

| Sample | What it demonstrates |
|---|---|
| `crash-report` | Capture-shaped evidence and two sink lines via `writeCrashReport()`. |
| `boot-partition-management` | `BootPartition`, `IBootPartitionSelector`, `IRebooter` and `requestRestart(PartitionSwitch)`. |
| `ota-integration` | An OTA workflow calling `requestRestart(OtaComplete)` and `requestRestart(OtaRecovery)` without owning partition selection. |
| `boot-loop-guard` | Unexpected-boot counting, the `SwitchPartition` decision and `markHealthy()` with an in-memory state store. |

Fake adapters live in each sample's `src/fakes.h`. They are sample helpers,
not part of the public library interface.
