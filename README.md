# Dashcam Architecture Skeleton

This project is a directly reusable embedded C architecture skeleton for a dashcam built on top of FreeRTOS concepts.

The state model is now expressed with the `misje/stateMachine` architecture:

- `struct state`
- `struct transition`
- `struct event`
- `stateM_init()`
- `stateM_handleEvent()`

It models the major system states you described:

- `POWER_OFF`
- `POWER_ON`
- `DVR`
- `WAKEUP_RECORD`
- `STANDBY_ARMED`
- `SYSTEM_REBOOT`

Inside `DVR`, it models the operational substates:

- `IDLE`
- `STANDBY`
- `PLAY`
- `RECORD`
- `SYSTEM_CONFIG`

## Why This Shape

`DVR` is not parallel with `STANDBY`, `PLAY`, `RECORD`, and `SYSTEM_CONFIG`. It is the parent mode where those substates live. That makes the software easier to reason about and avoids duplicated transition logic.

This project therefore uses:

- one main state machine for power and product-level behavior
- one nested DVR substate layer for UI and media behavior
- one central event-dispatch path suitable for a FreeRTOS queue consumer task

The implementation uses `parentState` and `entryState` from the library to model hierarchy:

- `ROOT`
  global shutdown/reboot handling
- `DVR`
  parent state for `IDLE`, `STANDBY`, `PLAY`, `RECORD`, `SYSTEM_CONFIG`

This matches the library's hierarchical-state design guidance.

Formal state diagram and transition table:

- [state-transition.md](/home/kennyt/repo/dashcam/docs/state-transition.md)
- [state-machine-spec.md](/home/kennyt/repo/dashcam/docs/state-machine-spec.md)

State-machine test skeleton:

- [test_state_machine.c](/home/kennyt/repo/dashcam/tests/test_state_machine.c)
- [Makefile](/home/kennyt/repo/dashcam/Makefile)

## Project Layout

```text
dashcam/
  include/
    app/
      dashcam_events.h
      dashcam_sm.h
    platform/
      dashcam_osal.h
    services/
      dashcam_services.h
    third_party/
      stateMachine.h
  src/
    app/
      dashcam_sm.c
    platform/
      dashcam_freertos_port.c
    services/
      dashcam_services.c
    third_party/
      stateMachine.c
    main.c
```

## State Model

### Main State Layer

`POWER_OFF`

- PMIC off or most rails off
- waits for power key or ignition-driven boot event

`POWER_ON`

- boot logo, sensor bring-up, storage mount, codec init, calibration
- only transitions to `DVR` after critical initialization is complete

`DVR`

- normal operating mode
- owns the nested UI/media substates

`WAKEUP_RECORD`

- parking-monitor wake event
- records emergency clip
- usually returns to `STANDBY_ARMED`

`STANDBY_ARMED`

- parked monitoring mode
- camera in low-power surveillance posture
- waits for motion/G-sensor/voltage trigger

`SYSTEM_REBOOT`

- fatal recovery path
- watchdog-assisted recovery or controlled restart path

### DVR Substate Layer

`IDLE`

- preview ready
- waiting for user action

`STANDBY`

- LCD dim/off, preview throttled, low-power but interactive

`PLAY`

- file browser or playback pipeline active

`RECORD`

- active DVR recording

`SYSTEM_CONFIG`

- menu/settings/editing mode

## Recommended FreeRTOS Mapping

Use a single owner task for state mutation. Do not let multiple tasks modify the state machine directly.

Recommended tasks:

- `DashcamAppTask`
  owns `dashcam_sm_t`, receives events from a queue, wraps them into `struct event`, and calls `stateM_handleEvent()`
- `KeyTask`
  converts key presses into app events
- `UiTask`
  converts UI selections into app events
- `RecorderTask`
  handles encoder/file writer pipeline commanded by service APIs
- `PlaybackTask`
  handles playback pipeline
- `ParkingMonitorTask`
  observes G-sensor, motion, IGN, battery, and posts wakeup/arm/disarm events
- `StorageTask`
  manages SD mount, format, health, and posts storage events

## Core Design Rules

- only `DashcamAppTask` changes the state machine
- all interrupts and worker tasks post events instead of directly switching states
- service modules hide drivers and middleware from the state machine
- reboot, shutdown, and low-battery events are handled as global overrides
- `DVR` substate transitions stay local unless a major mode change is required

## Library Mapping

This project applies the library in the following way:

- `ROOT` state contains global transitions such as shutdown and reboot
- `DVR` is a parent state with `entryState`
- `DVR/IDLE`, `DVR/STANDBY`, `DVR/PLAY`, `DVR/RECORD`, `DVR/SYSTEM_CONFIG` are leaf states
- `WAKEUP_RECORD`, `STANDBY_ARMED`, `POWER_ON`, `POWER_OFF`, `SYSTEM_REBOOT` are top-level siblings under `ROOT`
- state entry and exit work is done via `entryAction` and `exitAction`
- transition-specific work such as remembering a resume substate is done in transition `action`

## Example Event Flow

Boot to record:

1. `POWER_KEY_SHORT`
2. `INIT_DONE`
3. main state enters `DVR/IDLE`
4. `UI_START_RECORD`
5. transition to `DVR/RECORD`

Parking monitor wakeup:

1. `PARKING_ARM_REQUEST`
2. main state enters `STANDBY_ARMED`
3. `WAKEUP_TRIGGER`
4. main state enters `WAKEUP_RECORD`
5. `WAKEUP_RECORD_DONE`
6. returns to `STANDBY_ARMED`

## Integration Notes

To apply this on a real board:

- replace `dashcam_services.c` log calls with real driver orchestration
- replace `dashcam_freertos_port.c` stub functions with queue creation and `xQueueSend`
- feed ISR-derived events through deferred processing, not direct state changes
- add persistence hooks for settings and clip metadata
- add timeout events from software timers for boot timeout, auto-stop, LCD sleep, and parking wake record duration
- if you already vendor the upstream `misje/stateMachine` source, you can replace the local compatible implementation with the upstream files directly

## Build

```bash
cd /home/kennyt/repo/dashcam
gcc -std=c11 -Wall -Wextra -Iinclude \
  src/main.c \
  src/app/dashcam_sm.c \
  src/services/dashcam_services.c \
  src/platform/dashcam_freertos_port.c \
  src/third_party/stateMachine.c \
  -o dashcam_demo

./dashcam_demo
```

Test build:

```bash
cd /home/kennyt/repo/dashcam
gcc -std=c11 -Wall -Wextra -Iinclude \
  tests/test_state_machine.c \
  src/app/dashcam_sm.c \
  src/services/dashcam_services.c \
  src/third_party/stateMachine.c \
  -o test_state_machine

stdbuf -o0 ./test_state_machine
```

Makefile usage:

```bash
cd /home/kennyt/repo/dashcam
make
make run
make test
make run-test
make debug
make run-debug
make asan
make run-asan
make clean
```

## Next Extensions

- split services into `camera_service`, `recorder_service`, `storage_service`, `power_service`, `ui_service`
- introduce a strict event priority policy for `battery low`, `thermal`, `storage full`, and `fatal`
- add watchdog integration in `SYSTEM_REBOOT`
- add explicit ignition states if ACC and battery modes differ in your hardware
