# BootHealth samples

These samples are plain C++17 programs. They use the Host build-selected report
formatter and fake adapters, so they need neither Sming nor target hardware.

Run all of them from the library root:

```sh
sh samples/run.sh
```

Set `CXX` to select a compiler and `BOOTHEALTH_SAMPLE_OUT` to change the output
directory.

| Sample | What it demonstrates |
|---|---|
| `crash-report` | Capture-shaped evidence and two sink lines via `writeCrashReport()`. |
| `boot-partition-management` | `BootPartition`, `IBootPartitionSelector`, `IRebooter` and `requestRestart(PartitionSwitch)`. |
| `ota-integration` | An OTA workflow calling `requestRestart(OtaComplete)` and `requestRestart(OtaRecovery)` without owning partition selection. |
| `boot-loop-guard` | Unexpected-boot counting, the `SwitchPartition` decision and `markHealthy()` with an in-memory state store. |

Shared fake adapters live in `samples/common/fakes.h`. They are sample helpers,
not part of the public library interface.
