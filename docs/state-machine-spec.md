# Dashcam State Machine Specification

## 1. Document Control

| Item | Value |
|---|---|
| Document Title | Dashcam State Machine Specification |
| Project | Dashcam Embedded System |
| Target Platform | Embedded C with FreeRTOS |
| State Machine Model | `misje/stateMachine` compatible hierarchical state machine |
| Reference Implementation | [dashcam_sm.c](/home/kennyt/repo/dashcam/src/app/dashcam_sm.c) |

## 2. Purpose

This document defines the formal behavioral specification for the dashcam application state machine.

Its purpose is to:

- define the allowed system states
- define the allowed events and transition rules
- define state entry and exit behavior
- define implementation constraints for firmware integration
- provide a reviewable baseline for coding, testing, and future change control

## 3. Scope

This specification covers application-level behavior for:

- power sequencing
- normal DVR operating behavior
- playback and recording mode switching
- parking-monitor arming flow
- wakeup recording flow
- shutdown and reboot control

This specification does not define:

- codec internals
- file format details
- storage driver implementation
- sensor driver implementation
- UI layout details

## 4. Terms and Definitions

| Term | Definition |
|---|---|
| Main State | Top-level product operating mode |
| DVR Substate | Leaf state under the `DVR` parent state |
| Event | External or internal trigger delivered to the state machine |
| Entry Action | Action executed when a state is entered |
| Exit Action | Action executed when a state is exited |
| Transition Action | Action executed during a state transition |
| Parking Monitor | Low-power surveillance mode for parked vehicle detection |
| Wakeup Record | Emergency recording triggered from parking monitor |

## 5. Architectural Overview

The state machine shall be implemented as a hierarchical state machine.

The hierarchy shall be:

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

The `ROOT` state shall contain global transitions such as shutdown and reboot requests.

The `DVR` state shall act as a parent state for all normal user-facing media operation modes.

## 6. State Inventory

### 6.1 Main States

| State | Description |
|---|---|
| `POWER_OFF` | System is powered down or in near-off condition |
| `POWER_ON` | System is performing initialization and bring-up |
| `DVR` | System is in normal operating mode |
| `WAKEUP_RECORD` | System is recording due to parking-monitor wake event |
| `STANDBY_ARMED` | System is in parked surveillance mode |
| `SYSTEM_REBOOT` | System is in controlled restart or fault-recovery path |

### 6.2 DVR Substates

| State | Description |
|---|---|
| `DVR_IDLE` | Preview is available and system is ready for user operation |
| `DVR_STANDBY` | UI/display path is reduced for lower power while remaining interactive |
| `DVR_PLAY` | Playback pipeline is active |
| `DVR_RECORD` | Recording pipeline is active |
| `DVR_SYSTEM_CONFIG` | Settings or configuration workflow is active |

## 7. Event Inventory

| Event | Source | Description |
|---|---|---|
| `POWER_KEY_SHORT` | Key task | Short press power key |
| `POWER_KEY_LONG` | Key task | Long press power key |
| `INIT_DONE` | Boot/init task | System initialization completed |
| `INIT_FAILED` | Boot/init task | System initialization failed |
| `SHUTDOWN_REQUEST` | System service | Controlled shutdown request |
| `REBOOT_REQUEST` | System service | Controlled reboot request |
| `UI_ENTER_STANDBY` | UI task | Enter low-power standby mode |
| `UI_EXIT_STANDBY` | UI task | Return from standby to normal DVR idle |
| `UI_START_RECORD` | UI task | Start normal recording |
| `UI_STOP_RECORD` | UI task | Stop normal recording |
| `UI_START_PLAYBACK` | UI task | Start playback |
| `UI_STOP_PLAYBACK` | UI task | Stop playback |
| `UI_ENTER_CONFIG` | UI task | Enter settings/configuration |
| `UI_EXIT_CONFIG` | UI task | Exit settings/configuration |
| `WAKEUP_TRIGGER` | Parking monitor task | Motion, G-sensor, or other wake event |
| `WAKEUP_RECORD_DONE` | Recorder task | Emergency wakeup recording completed |
| `PARKING_ARM_REQUEST` | UI or policy task | Enter parking-monitor mode |
| `PARKING_DISARM_REQUEST` | UI or policy task | Exit parking-monitor mode |
| `STORAGE_MOUNTED` | Storage task | Storage is ready |
| `STORAGE_ERROR` | Storage task | Storage failure detected |
| `BATTERY_LOW` | Power task | Battery or supply voltage below threshold |
| `FATAL_ERROR` | Any module | Non-recoverable application fault |

## 8. State Diagrams

### 8.1 Top-Level State Diagram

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
  SYSTEM_REBOOT --> POWER_ON: INIT_DONE

  POWER_ON --> POWER_OFF: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
  DVR --> POWER_OFF: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
  STANDBY_ARMED --> POWER_OFF: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
  WAKEUP_RECORD --> POWER_OFF: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
  SYSTEM_REBOOT --> POWER_OFF: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW

  POWER_ON --> SYSTEM_REBOOT: REBOOT_REQUEST / FATAL_ERROR
  DVR --> SYSTEM_REBOOT: REBOOT_REQUEST / FATAL_ERROR
  STANDBY_ARMED --> SYSTEM_REBOOT: REBOOT_REQUEST / FATAL_ERROR
  WAKEUP_RECORD --> SYSTEM_REBOOT: REBOOT_REQUEST / FATAL_ERROR
```

### 8.2 DVR Substate Diagram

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

## 9. Transition Specification

### 9.1 Main State Transition Table

| ID | Current State | Event | Condition | Next State | Transition Action | Required Behavior |
|---|---|---|---|---|---|---|
| M-001 | `POWER_OFF` | `POWER_KEY_SHORT` | none | `POWER_ON` | none | Start boot sequence |
| M-002 | `POWER_ON` | `INIT_DONE` | none | `DVR/IDLE` | mark boot complete | Enter normal DVR operation |
| M-003 | `POWER_ON` | `STORAGE_MOUNTED` | none | `DVR/IDLE` | mark boot complete | Allow DVR operation when storage is ready |
| M-004 | `POWER_ON` | `INIT_FAILED` | none | `SYSTEM_REBOOT` | request reboot path | Recover from failed initialization |
| M-005 | `DVR/*` | `PARKING_ARM_REQUEST` | none | `STANDBY_ARMED` | save active DVR substate | Arm parking monitor |
| M-006 | `DVR/*` | `WAKEUP_TRIGGER` | none | `WAKEUP_RECORD` | save active DVR substate | Start emergency recording |
| M-007 | `STANDBY_ARMED` | `WAKEUP_TRIGGER` | none | `WAKEUP_RECORD` | none | Start emergency recording from parked state |
| M-008 | `STANDBY_ARMED` | `PARKING_DISARM_REQUEST` | none | `DVR/IDLE` | force idle return | Return to normal DVR mode |
| M-009 | `STANDBY_ARMED` | `POWER_KEY_SHORT` | none | `DVR/IDLE` | force idle return | User wakes product from parked monitor |
| M-010 | `WAKEUP_RECORD` | `WAKEUP_RECORD_DONE` | none | `STANDBY_ARMED` | none | Resume armed surveillance mode |
| M-011 | `POWER_ON` | `REBOOT_REQUEST` | none | `SYSTEM_REBOOT` | clear boot context | Start reboot handling |
| M-012 | `DVR/*` | `REBOOT_REQUEST` | none | `SYSTEM_REBOOT` | clear boot context | Start reboot handling |
| M-013 | `STANDBY_ARMED` | `REBOOT_REQUEST` | none | `SYSTEM_REBOOT` | clear boot context | Start reboot handling |
| M-014 | `WAKEUP_RECORD` | `REBOOT_REQUEST` | none | `SYSTEM_REBOOT` | clear boot context | Start reboot handling |
| M-015 | `POWER_ON` | `FATAL_ERROR` | none | `SYSTEM_REBOOT` | clear boot context | Enter recovery path |
| M-016 | `DVR/*` | `FATAL_ERROR` | none | `SYSTEM_REBOOT` | clear boot context | Enter recovery path |
| M-017 | `STANDBY_ARMED` | `FATAL_ERROR` | none | `SYSTEM_REBOOT` | clear boot context | Enter recovery path |
| M-018 | `WAKEUP_RECORD` | `FATAL_ERROR` | none | `SYSTEM_REBOOT` | clear boot context | Enter recovery path |
| M-019 | `SYSTEM_REBOOT` | `INIT_DONE` | none | `POWER_ON` | none | Resume boot sequence after restart |
| M-020 | `POWER_ON` | `POWER_KEY_LONG` | none | `POWER_OFF` | set shutdown context | Controlled power-down |
| M-021 | `DVR/*` | `POWER_KEY_LONG` | none | `POWER_OFF` | set shutdown context | Controlled power-down |
| M-022 | `STANDBY_ARMED` | `POWER_KEY_LONG` | none | `POWER_OFF` | set shutdown context | Controlled power-down |
| M-023 | `WAKEUP_RECORD` | `POWER_KEY_LONG` | none | `POWER_OFF` | set shutdown context | Controlled power-down |
| M-024 | `SYSTEM_REBOOT` | `POWER_KEY_LONG` | none | `POWER_OFF` | set shutdown context | Controlled power-down |
| M-025 | `POWER_ON` | `SHUTDOWN_REQUEST` | none | `POWER_OFF` | set shutdown context | Controlled power-down |
| M-026 | `DVR/*` | `SHUTDOWN_REQUEST` | none | `POWER_OFF` | set shutdown context | Controlled power-down |
| M-027 | `STANDBY_ARMED` | `SHUTDOWN_REQUEST` | none | `POWER_OFF` | set shutdown context | Controlled power-down |
| M-028 | `WAKEUP_RECORD` | `SHUTDOWN_REQUEST` | none | `POWER_OFF` | set shutdown context | Controlled power-down |
| M-029 | `SYSTEM_REBOOT` | `SHUTDOWN_REQUEST` | none | `POWER_OFF` | set shutdown context | Controlled power-down |
| M-030 | `POWER_ON` | `BATTERY_LOW` | none | `POWER_OFF` | set low-battery context | Immediate protective shutdown |
| M-031 | `DVR/*` | `BATTERY_LOW` | none | `POWER_OFF` | set low-battery context | Immediate protective shutdown |
| M-032 | `STANDBY_ARMED` | `BATTERY_LOW` | none | `POWER_OFF` | set low-battery context | Immediate protective shutdown |
| M-033 | `WAKEUP_RECORD` | `BATTERY_LOW` | none | `POWER_OFF` | set low-battery context | Immediate protective shutdown |
| M-034 | `SYSTEM_REBOOT` | `BATTERY_LOW` | none | `POWER_OFF` | set low-battery context | Immediate protective shutdown |

### 9.2 DVR Substate Transition Table

| ID | Current Substate | Event | Condition | Next Substate | Transition Action | Required Behavior |
|---|---|---|---|---|---|---|
| D-001 | `IDLE` | `UI_ENTER_STANDBY` | none | `STANDBY` | none | Reduce display/power usage |
| D-002 | `IDLE` | `UI_START_RECORD` | none | `RECORD` | none | Start normal recording |
| D-003 | `IDLE` | `UI_START_PLAYBACK` | none | `PLAY` | none | Start playback pipeline |
| D-004 | `IDLE` | `UI_ENTER_CONFIG` | none | `SYSTEM_CONFIG` | save resume state | Resume to `IDLE` on exit |
| D-005 | `STANDBY` | `UI_EXIT_STANDBY` | none | `IDLE` | none | Return to normal preview |
| D-006 | `STANDBY` | `UI_START_RECORD` | none | `RECORD` | none | Leave standby and start recording |
| D-007 | `STANDBY` | `UI_START_PLAYBACK` | none | `PLAY` | none | Leave standby and start playback |
| D-008 | `STANDBY` | `UI_ENTER_CONFIG` | none | `SYSTEM_CONFIG` | save resume state | Resume to `STANDBY` on exit |
| D-009 | `PLAY` | `UI_STOP_PLAYBACK` | none | `IDLE` | none | Stop playback |
| D-010 | `PLAY` | `UI_ENTER_CONFIG` | none | `SYSTEM_CONFIG` | save resume state | Resume to `PLAY` on exit |
| D-011 | `RECORD` | `UI_STOP_RECORD` | none | `IDLE` | none | Stop recording |
| D-012 | `RECORD` | `UI_ENTER_CONFIG` | none | `SYSTEM_CONFIG` | save resume state | Resume to `RECORD` on exit |
| D-013 | `SYSTEM_CONFIG` | `UI_EXIT_CONFIG` | `resume == IDLE` | `IDLE` | none | Return to prior mode |
| D-014 | `SYSTEM_CONFIG` | `UI_EXIT_CONFIG` | `resume == STANDBY` | `STANDBY` | none | Return to prior mode |
| D-015 | `SYSTEM_CONFIG` | `UI_EXIT_CONFIG` | `resume == PLAY` | `PLAY` | none | Return to prior mode |
| D-016 | `SYSTEM_CONFIG` | `UI_EXIT_CONFIG` | `resume == RECORD` | `RECORD` | none | Return to prior mode |

## 10. Entry and Exit Action Specification

| State | Entry Action Requirement | Exit Action Requirement |
|---|---|---|
| `POWER_OFF` | shall stop active media and execute power-down pipeline | none |
| `POWER_ON` | shall execute power-up pipeline | none |
| `DVR_IDLE` | shall start or restore preview | none |
| `DVR_STANDBY` | shall enter low-power preview mode | shall exit low-power preview mode |
| `DVR_PLAY` | shall start playback pipeline | shall stop playback pipeline |
| `DVR_RECORD` | shall start normal recording pipeline | shall stop normal recording pipeline |
| `DVR_SYSTEM_CONFIG` | shall enable system configuration workflow | none |
| `WAKEUP_RECORD` | shall start emergency recording pipeline | none |
| `STANDBY_ARMED` | shall arm parking monitor and reduce power usage | shall disarm parking monitor |
| `SYSTEM_REBOOT` | shall invoke reboot pipeline or recovery logic | none |
| `ERROR` | shall log diagnostic error state entry | none |

## 11. Event Priority Requirements

When multiple events are pending, the firmware design should treat the following as higher priority than normal UI mode-switch events:

1. `FATAL_ERROR`
2. `BATTERY_LOW`
3. `SHUTDOWN_REQUEST`
4. `REBOOT_REQUEST`
5. `WAKEUP_TRIGGER`
6. normal UI events

If the queue implementation does not support priority natively, the application task shall enforce equivalent handling rules.

## 12. Implementation Constraints

The firmware shall follow these rules:

1. Only `DashcamAppTask` may call `stateM_handleEvent()`.
2. Interrupt service routines shall not directly mutate application state.
3. ISR-originated signals shall be converted into deferred events.
4. Driver modules shall not directly change the state machine.
5. Global shutdown and reboot behavior shall remain implemented at the `ROOT` level.
6. `DVR` substate transitions shall remain local to the `DVR` hierarchy unless a main-state transition is required.
7. State entry and exit actions shall remain bounded in execution time and must not block indefinitely.

## 13. Verification Requirements

At minimum, firmware verification shall cover the following scenarios:

| Test ID | Scenario |
|---|---|
| T-001 | `POWER_OFF -> POWER_ON -> DVR_IDLE` |
| T-002 | `DVR_IDLE -> DVR_RECORD -> DVR_IDLE` |
| T-003 | `DVR_RECORD -> DVR_SYSTEM_CONFIG -> DVR_RECORD` |
| T-004 | `DVR_STANDBY -> DVR_SYSTEM_CONFIG -> DVR_STANDBY` |
| T-005 | `DVR_* -> STANDBY_ARMED -> WAKEUP_RECORD -> STANDBY_ARMED` |
| T-006 | `Any active state -> POWER_OFF` on `BATTERY_LOW` |
| T-007 | `Any active state -> SYSTEM_REBOOT` on `FATAL_ERROR` |
| T-008 | `SYSTEM_REBOOT -> POWER_ON` on `INIT_DONE` |

## 14. Traceability

The following implementation files realize this specification:

- [dashcam_sm.h](/home/kennyt/repo/dashcam/include/app/dashcam_sm.h)
- [dashcam_sm.c](/home/kennyt/repo/dashcam/src/app/dashcam_sm.c)
- [dashcam_events.h](/home/kennyt/repo/dashcam/include/app/dashcam_events.h)
- [dashcam_services.h](/home/kennyt/repo/dashcam/include/services/dashcam_services.h)
- [dashcam_services.c](/home/kennyt/repo/dashcam/src/services/dashcam_services.c)

## 15. Related Documents

- [state-transition.md](/home/kennyt/repo/dashcam/docs/state-transition.md)
- [README.md](/home/kennyt/repo/dashcam/README.md)
