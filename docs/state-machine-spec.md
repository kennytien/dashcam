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
- error handling and recovery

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
| Flushing | Process of ensuring all media buffers are written to storage |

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
├── SYSTEM_REBOOT
├── SYSTEM_ERROR
└── PRE_SHUTDOWN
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
| `SYSTEM_REBOOT` | System is in controlled restart path |
| `SYSTEM_ERROR` | System encountered a recoverable error (e.g., storage full/error) |
| `PRE_SHUTDOWN` | System is flushing data and stopping services before power off |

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
| `STORAGE_FULL` | Storage task | Storage space exhausted |
| `STORAGE_SYNC_DONE` | Storage task | File flushing completed |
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

  %% Error Paths
  DVR --> SYSTEM_ERROR: STORAGE_ERROR / STORAGE_FULL / FATAL_ERROR
  SYSTEM_ERROR --> DVR: STORAGE_MOUNTED / POWER_KEY_SHORT
  SYSTEM_ERROR --> SYSTEM_REBOOT: REBOOT_REQUEST

  %% Shutdown Paths
  POWER_ON --> PRE_SHUTDOWN: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
  DVR --> PRE_SHUTDOWN: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
  STANDBY_ARMED --> PRE_SHUTDOWN: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
  WAKEUP_RECORD --> PRE_SHUTDOWN: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
  SYSTEM_REBOOT --> PRE_SHUTDOWN: POWER_KEY_LONG / SHUTDOWN_REQUEST / BATTERY_LOW
  
  PRE_SHUTDOWN --> POWER_OFF: STORAGE_SYNC_DONE / FATAL_ERROR

  %% Reboot Paths
  POWER_ON --> SYSTEM_REBOOT: REBOOT_REQUEST
  DVR --> SYSTEM_REBOOT: REBOOT_REQUEST
  STANDBY_ARMED --> SYSTEM_REBOOT: REBOOT_REQUEST
  WAKEUP_RECORD --> SYSTEM_REBOOT: REBOOT_REQUEST
```

### 8.2 DVR Substate Diagram

```mermaid
stateDiagram-v2
  [*] --> IDLE

  IDLE --> STANDBY: UI_ENTER_STANDBY
  IDLE --> RECORD: UI_START_RECORD [guard: storage_ready]
  IDLE --> PLAY: UI_START_PLAYBACK [guard: storage_ready]
  IDLE --> SYSTEM_CONFIG: UI_ENTER_CONFIG

  STANDBY --> IDLE: UI_EXIT_STANDBY
  STANDBY --> RECORD: UI_START_RECORD [guard: storage_ready]
  STANDBY --> PLAY: UI_START_PLAYBACK [guard: storage_ready]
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
| M-002 | `POWER_ON` | `INIT_DONE` | none | `DVR/IDLE` | boot_complete_action | Enter normal DVR operation |
| M-003 | `POWER_ON` | `STORAGE_MOUNTED` | none | `DVR/IDLE` | boot_complete_action | Allow DVR operation when storage is ready |
| M-004 | `POWER_ON` | `INIT_FAILED` | none | `SYSTEM_REBOOT` | root_reboot_action | Recover from failed initialization |
| M-005 | `DVR/*` | `PARKING_ARM_REQUEST` | none | `STANDBY_ARMED` | park_arm_action | Arm parking monitor |
| M-006 | `DVR/*` | `WAKEUP_TRIGGER` | none | `WAKEUP_RECORD` | wakeup_from_dvr_action | Start emergency recording |
| M-007 | `STANDBY_ARMED` | `WAKEUP_TRIGGER` | none | `WAKEUP_RECORD` | wakeup_from_armed_action | Start emergency recording from parked state |
| M-008 | `STANDBY_ARMED` | `PARKING_DISARM_REQUEST` | none | `DVR/IDLE` | park_disarm_to_dvr_action | Return to normal DVR mode |
| M-009 | `STANDBY_ARMED` | `POWER_KEY_SHORT` | none | `DVR/IDLE` | park_disarm_to_dvr_action | User wakes product from parked monitor |
| M-010 | `WAKEUP_RECORD` | `WAKEUP_RECORD_DONE` | none | `STANDBY_ARMED` | wakeup_done_action | Resume armed surveillance mode |
| M-011 | `*` | `REBOOT_REQUEST` | none | `SYSTEM_REBOOT` | root_reboot_action | Start reboot handling |
| M-012 | `*` | `STORAGE_ERROR` | none | `SYSTEM_ERROR` | none | Handle storage failure |
| M-013 | `*` | `STORAGE_FULL` | none | `SYSTEM_ERROR` | none | Handle storage full condition |
| M-014 | `SYSTEM_ERROR` | `STORAGE_MOUNTED` | none | `DVR/IDLE` | none | Recover from error after fix |
| M-015 | `SYSTEM_ERROR` | `POWER_KEY_SHORT` | none | `DVR/IDLE` | none | Manual recovery attempt |
| M-016 | `SYSTEM_REBOOT` | `INIT_DONE` | none | `POWER_ON` | none | Resume boot sequence after restart |
| M-017 | `*` | `POWER_KEY_LONG` | none | `PRE_SHUTDOWN` | root_pre_shutdown_action | Start safe shutdown |
| M-018 | `*` | `SHUTDOWN_REQUEST` | none | `PRE_SHUTDOWN` | root_pre_shutdown_action | Start safe shutdown |
| M-019 | `*` | `BATTERY_LOW` | none | `PRE_SHUTDOWN` | root_pre_shutdown_action | Immediate protective shutdown start |
| M-020 | `PRE_SHUTDOWN` | `STORAGE_SYNC_DONE` | none | `POWER_OFF` | root_shutdown_action | Power off after flushing |

### 9.2 DVR Substate Transition Table

| ID | Current Substate | Event | Condition | Next Substate | Transition Action | Required Behavior |
|---|---|---|---|---|---|---|
| D-001 | `IDLE` | `UI_ENTER_STANDBY` | none | `STANDBY` | none | Reduce display/power usage |
| D-002 | `IDLE` | `UI_START_RECORD` | `storage_ready` | `RECORD` | none | Start normal recording |
| D-003 | `IDLE` | `UI_START_PLAYBACK` | `storage_ready` | `PLAY` | none | Start playback pipeline |
| D-004 | `IDLE` | `UI_ENTER_CONFIG` | none | `SYSTEM_CONFIG` | save_resume_substate_action | Resume to `IDLE` on exit |
| D-005 | `STANDBY` | `UI_EXIT_STANDBY` | none | `IDLE` | none | Return to normal preview |
| D-006 | `STANDBY` | `UI_START_RECORD` | `storage_ready` | `RECORD` | none | Leave standby and start recording |
| D-007 | `STANDBY` | `UI_START_PLAYBACK` | `storage_ready` | `PLAY` | none | Leave standby and start playback |
| D-013 | `SYSTEM_CONFIG` | `UI_EXIT_CONFIG` | `resume == IDLE` | `IDLE` | none | Return to prior mode |
| D-016 | `SYSTEM_CONFIG` | `UI_EXIT_CONFIG` | `resume == RECORD` | `RECORD` | none | Return to prior mode |

## 10. Entry and Exit Action Specification

| State | Entry Action Requirement | Exit Action Requirement |
|---|---|---|
| `POWER_OFF` | shall stop active media and execute power-down pipeline | none |
| `POWER_ON` | shall execute power-up pipeline | none |
| `DVR_IDLE` | shall start preview | none |
| `DVR_STANDBY` | shall enter low-power preview mode | shall exit low-power preview mode |
| `DVR_PLAY` | shall start playback pipeline | shall stop playback pipeline |
| `DVR_RECORD` | shall start recording pipeline | shall stop recording pipeline |
| `WAKEUP_RECORD` | shall start emergency recording pipeline | none |
| `STANDBY_ARMED` | shall arm parking monitor and enter low-power | shall disarm parking monitor |
| `SYSTEM_REBOOT` | shall invoke reboot pipeline | none |
| `SYSTEM_ERROR` | shall stop recording/playback and log error | none |
| `PRE_SHUTDOWN` | shall stop recording/playback and flush data | none |

## 11. Event Priority Requirements

Priority handling:

1. `FATAL_ERROR`, `BATTERY_LOW`
2. `STORAGE_ERROR`, `STORAGE_FULL`
3. `SHUTDOWN_REQUEST`, `REBOOT_REQUEST`
4. `WAKEUP_TRIGGER`
5. normal UI events

## 12. Implementation Constraints

1. Only `DashcamAppTask` may call `stateM_handleEvent()`.
2. ISRs shall not directly mutate state.
3. Recording/Playback MUST be guarded by `storage_ready`.
4. Shutdown MUST go through `PRE_SHUTDOWN` to ensure data integrity.

## 13. Verification Requirements

| Test ID | Scenario |
|---|---|
| T-001 | `POWER_OFF -> POWER_ON -> DVR_IDLE` |
| T-002 | `DVR_IDLE -> DVR_RECORD -> DVR_IDLE` |
| T-003 | `DVR_RECORD -> DVR_SYSTEM_CONFIG -> DVR_RECORD` |
| T-004 | `DVR_STANDBY -> DVR_SYSTEM_CONFIG -> DVR_STANDBY` |
| T-005 | `DVR_* -> STANDBY_ARMED -> WAKEUP_RECORD -> STANDBY_ARMED` |
| T-006 | `Any active state -> PRE_SHUTDOWN -> POWER_OFF` on `BATTERY_LOW` |
| T-007 | `Any active state -> SYSTEM_ERROR` on `STORAGE_ERROR` |
| T-008 | `SYSTEM_REBOOT -> POWER_ON` on `INIT_DONE` |
| T-009 | `Guard check`: Cannot start recording if `storage_ready` is false |

## 14. Traceability

- [dashcam_sm.h](/home/kennyt/repo/dashcam/include/app/dashcam_sm.h)
- [dashcam_sm.c](/home/kennyt/repo/dashcam/src/app/dashcam_sm.c)
- [dashcam_events.h](/home/kennyt/repo/dashcam/include/app/dashcam_events.h)
- [test_state_machine.c](/home/kennyt/repo/dashcam/tests/test_state_machine.c)

## 15. Related Documents

- [state-transition.md](/home/kennyt/repo/dashcam/docs/state-transition.md)
- [README.md](/home/kennyt/repo/dashcam/README.md)
