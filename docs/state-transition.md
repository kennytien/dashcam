# Dashcam State Transition Design

This document formalizes the dashcam state machine used in this project.

It is split into:

- a top-level system state diagram
- a nested `DVR` substate diagram
- transition tables for implementation and test review

The implementation reference is [dashcam_sm.c](/home/kennyt/repo/dashcam/src/app/dashcam_sm.c).

## 1. Top-Level State Diagram

```mermaid
stateDiagram-v2
  [*] --> POWER_OFF

  POWER_OFF --> POWER_ON: POWER_KEY_SHORT
  POWER_ON --> DVR: INIT_DONE / STORAGE_MOUNTED
  POWER_ON --> SYSTEM_REBOOT: INIT_FAILED

  DVR --> STANDBY_ARMED: PARKING_ARM_REQUEST
  DVR --> WAKEUP_RECORD: WAKEUP_TRIGGER

  STANDBY_ARMED --> WAKEUP_RECORD: WAKEUP_TRIGGER
  STANDBY_ARMED --> DVR: PARKING_DISARM_REQUEST / POWER_KEY_SHORT

  WAKEUP_RECORD --> STANDBY_ARMED: WAKEUP_RECORD_DONE

  POWER_OFF --> SYSTEM_REBOOT: REBOOT_REQUEST / FATAL_ERROR / BATTERY_LOW
  POWER_ON --> SYSTEM_REBOOT: REBOOT_REQUEST / FATAL_ERROR
  DVR --> SYSTEM_REBOOT: REBOOT_REQUEST / FATAL_ERROR
  STANDBY_ARMED --> SYSTEM_REBOOT: REBOOT_REQUEST / FATAL_ERROR
  WAKEUP_RECORD --> SYSTEM_REBOOT: REBOOT_REQUEST / FATAL_ERROR
  SYSTEM_REBOOT --> POWER_ON: INIT_DONE

  POWER_ON --> POWER_OFF: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
  DVR --> POWER_OFF: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
  STANDBY_ARMED --> POWER_OFF: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
  WAKEUP_RECORD --> POWER_OFF: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
  SYSTEM_REBOOT --> POWER_OFF: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
```

## 2. DVR Nested State Diagram

`DVR` is a parent state. The active user/media mode is represented by a leaf substate.

```mermaid
stateDiagram-v2
  [*] --> IDLE

  IDLE --> STANDBY: UI_ENTER_STANDBY
  IDLE --> RECORD: UI_START_RECORD
  IDLE --> PLAY: UI_START_PLAYBACK
  IDLE --> SYSTEM_CONFIG: UI_ENTER_CONFIG

  STANDBY --> IDLE: UI_EXIT_STANDBY
  STANDBY --> RECORD: UI_START_RECORD
  STANDBY --> PLAY: UI_START_PLAYBACK
  STANDBY --> SYSTEM_CONFIG: UI_ENTER_CONFIG

  PLAY --> IDLE: UI_STOP_PLAYBACK
  PLAY --> SYSTEM_CONFIG: UI_ENTER_CONFIG

  RECORD --> IDLE: UI_STOP_RECORD
  RECORD --> SYSTEM_CONFIG: UI_ENTER_CONFIG

  SYSTEM_CONFIG --> IDLE: UI_EXIT_CONFIG when resume=IDLE
  SYSTEM_CONFIG --> STANDBY: UI_EXIT_CONFIG when resume=STANDBY
  SYSTEM_CONFIG --> PLAY: UI_EXIT_CONFIG when resume=PLAY
  SYSTEM_CONFIG --> RECORD: UI_EXIT_CONFIG when resume=RECORD
```

## 3. Hierarchy View

This is the actual hierarchy used with the `misje/stateMachine`-style model.

```text
ROOT
├── POWER_OFF
├── POWER_ON
├── DVR
│   ├── DVR_IDLE
│   ├── DVR_STANDBY
│   ├── DVR_PLAY
│   ├── DVR_RECORD
│   └── DVR_SYSTEM_CONFIG
├── WAKEUP_RECORD
├── STANDBY_ARMED
└── SYSTEM_REBOOT
```

## 4. Main Transition Table

| Current State | Event | Guard/Condition | Next State | Transition Action | Entry/Exit Notes |
|---|---|---|---|---|---|
| `POWER_OFF` | `POWER_KEY_SHORT` | none | `POWER_ON` | none | `POWER_ON.entryAction` starts power-up pipeline |
| `POWER_ON` | `INIT_DONE` | none | `DVR/IDLE` | mark boot complete | `DVR.entryState = IDLE` |
| `POWER_ON` | `STORAGE_MOUNTED` | none | `DVR/IDLE` | mark boot complete | same as above |
| `POWER_ON` | `INIT_FAILED` | none | `SYSTEM_REBOOT` | request reboot path | `SYSTEM_REBOOT.entryAction` |
| `DVR/*` | `PARKING_ARM_REQUEST` | none | `STANDBY_ARMED` | save current DVR substate | arm parking monitor on entry |
| `DVR/*` | `WAKEUP_TRIGGER` | none | `WAKEUP_RECORD` | save current DVR substate | wakeup recording starts on entry |
| `STANDBY_ARMED` | `WAKEUP_TRIGGER` | none | `WAKEUP_RECORD` | mark wakeup path | disarm parking monitor on exit |
| `STANDBY_ARMED` | `PARKING_DISARM_REQUEST` | none | `DVR/IDLE` | force DVR idle resume | preview starts on entry |
| `STANDBY_ARMED` | `POWER_KEY_SHORT` | none | `DVR/IDLE` | force DVR idle resume | preview starts on entry |
| `WAKEUP_RECORD` | `WAKEUP_RECORD_DONE` | none | `STANDBY_ARMED` | none | parking monitor re-armed on entry |
| `POWER_ON` | `REBOOT_REQUEST` | none | `SYSTEM_REBOOT` | clear boot-complete context | reboot entry pipeline |
| `DVR/*` | `REBOOT_REQUEST` | none | `SYSTEM_REBOOT` | clear boot-complete context | reboot entry pipeline |
| `STANDBY_ARMED` | `REBOOT_REQUEST` | none | `SYSTEM_REBOOT` | clear boot-complete context | reboot entry pipeline |
| `WAKEUP_RECORD` | `REBOOT_REQUEST` | none | `SYSTEM_REBOOT` | clear boot-complete context | reboot entry pipeline |
| `POWER_ON` | `FATAL_ERROR` | none | `SYSTEM_REBOOT` | clear boot-complete context | reboot entry pipeline |
| `DVR/*` | `FATAL_ERROR` | none | `SYSTEM_REBOOT` | clear boot-complete context | reboot entry pipeline |
| `STANDBY_ARMED` | `FATAL_ERROR` | none | `SYSTEM_REBOOT` | clear boot-complete context | reboot entry pipeline |
| `WAKEUP_RECORD` | `FATAL_ERROR` | none | `SYSTEM_REBOOT` | clear boot-complete context | reboot entry pipeline |
| `SYSTEM_REBOOT` | `INIT_DONE` | none | `POWER_ON` | none | boots again via power-on path |
| `POWER_ON` | `POWER_KEY_LONG` | none | `POWER_OFF` | set shutdown context | power-down entry pipeline |
| `DVR/*` | `POWER_KEY_LONG` | none | `POWER_OFF` | set shutdown context | power-down entry pipeline |
| `STANDBY_ARMED` | `POWER_KEY_LONG` | none | `POWER_OFF` | set shutdown context | power-down entry pipeline |
| `WAKEUP_RECORD` | `POWER_KEY_LONG` | none | `POWER_OFF` | set shutdown context | power-down entry pipeline |
| `SYSTEM_REBOOT` | `POWER_KEY_LONG` | none | `POWER_OFF` | set shutdown context | power-down entry pipeline |
| `POWER_ON` | `SHUTDOWN_REQUEST` | none | `POWER_OFF` | set shutdown context | power-down entry pipeline |
| `DVR/*` | `SHUTDOWN_REQUEST` | none | `POWER_OFF` | set shutdown context | power-down entry pipeline |
| `STANDBY_ARMED` | `SHUTDOWN_REQUEST` | none | `POWER_OFF` | set shutdown context | power-down entry pipeline |
| `WAKEUP_RECORD` | `SHUTDOWN_REQUEST` | none | `POWER_OFF` | set shutdown context | power-down entry pipeline |
| `SYSTEM_REBOOT` | `SHUTDOWN_REQUEST` | none | `POWER_OFF` | set shutdown context | power-down entry pipeline |
| `POWER_ON` | `BATTERY_LOW` | none | `POWER_OFF` | set low-battery context | power-down entry pipeline |
| `DVR/*` | `BATTERY_LOW` | none | `POWER_OFF` | set low-battery context | power-down entry pipeline |
| `STANDBY_ARMED` | `BATTERY_LOW` | none | `POWER_OFF` | set low-battery context | power-down entry pipeline |
| `WAKEUP_RECORD` | `BATTERY_LOW` | none | `POWER_OFF` | set low-battery context | power-down entry pipeline |
| `SYSTEM_REBOOT` | `BATTERY_LOW` | none | `POWER_OFF` | set low-battery context | power-down entry pipeline |

## 5. DVR Substate Transition Table

| Current DVR Substate | Event | Guard/Condition | Next DVR Substate | Transition Action | Notes |
|---|---|---|---|---|---|
| `IDLE` | `UI_ENTER_STANDBY` | none | `STANDBY` | none | low-power preview |
| `IDLE` | `UI_START_RECORD` | none | `RECORD` | none | start normal recording |
| `IDLE` | `UI_START_PLAYBACK` | none | `PLAY` | none | enter playback |
| `IDLE` | `UI_ENTER_CONFIG` | none | `SYSTEM_CONFIG` | save resume substate | resume target becomes `IDLE` |
| `STANDBY` | `UI_EXIT_STANDBY` | none | `IDLE` | none | restore preview |
| `STANDBY` | `UI_START_RECORD` | none | `RECORD` | none | wake preview and start record |
| `STANDBY` | `UI_START_PLAYBACK` | none | `PLAY` | none | exit low-power preview |
| `STANDBY` | `UI_ENTER_CONFIG` | none | `SYSTEM_CONFIG` | save resume substate | resume target becomes `STANDBY` |
| `PLAY` | `UI_STOP_PLAYBACK` | none | `IDLE` | none | stop playback pipeline |
| `PLAY` | `UI_ENTER_CONFIG` | none | `SYSTEM_CONFIG` | save resume substate | resume target becomes `PLAY` |
| `RECORD` | `UI_STOP_RECORD` | none | `IDLE` | none | stop recording pipeline |
| `RECORD` | `UI_ENTER_CONFIG` | none | `SYSTEM_CONFIG` | save resume substate | resume target becomes `RECORD` |
| `SYSTEM_CONFIG` | `UI_EXIT_CONFIG` | `resume == IDLE` | `IDLE` | none | guarded transition |
| `SYSTEM_CONFIG` | `UI_EXIT_CONFIG` | `resume == STANDBY` | `STANDBY` | none | guarded transition |
| `SYSTEM_CONFIG` | `UI_EXIT_CONFIG` | `resume == PLAY` | `PLAY` | none | guarded transition |
| `SYSTEM_CONFIG` | `UI_EXIT_CONFIG` | `resume == RECORD` | `RECORD` | none | guarded transition |

## 6. Entry and Exit Actions

| State | Entry Action | Exit Action |
|---|---|---|
| `POWER_OFF` | stop playback, stop recording, power-down pipeline | none |
| `POWER_ON` | start power-up pipeline | none |
| `DVR/IDLE` | start preview | none |
| `DVR/STANDBY` | enter low-power preview | exit low-power preview |
| `DVR/PLAY` | start playback | stop playback |
| `DVR/RECORD` | start recording | stop recording |
| `DVR/SYSTEM_CONFIG` | apply system configuration mode | none |
| `WAKEUP_RECORD` | start recording with parking-wakeup reason | none |
| `STANDBY_ARMED` | arm parking monitor, enter low-power preview | disarm parking monitor |
| `SYSTEM_REBOOT` | execute reboot pipeline | none |
| `ERROR` | log error entry | none |

## 7. Firmware Review Notes

Recommended implementation rules for embedded production code:

- `DashcamAppTask` must be the only owner of `stateM_handleEvent()`
- ISR code must never call the state machine directly
- all sensor and UI sources should post normalized events to one queue
- every transition in this table should have at least one unit test or scenario test
- low-battery, fatal, and reboot paths should be treated as high-priority events in the queue

## 8. Suggested Test Matrix

Minimum transition scenarios to validate:

1. `POWER_OFF -> POWER_ON -> DVR/IDLE`
2. `DVR/IDLE -> DVR/RECORD -> DVR/IDLE`
3. `DVR/RECORD -> DVR/SYSTEM_CONFIG -> DVR/RECORD`
4. `DVR/STANDBY -> DVR/SYSTEM_CONFIG -> DVR/STANDBY`
5. `DVR/* -> STANDBY_ARMED -> WAKEUP_RECORD -> STANDBY_ARMED`
6. `Any active state -> POWER_OFF` on `BATTERY_LOW`
7. `Any active state -> SYSTEM_REBOOT` on `FATAL_ERROR`
