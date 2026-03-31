#ifndef DASHCAM_SM_H
#define DASHCAM_SM_H

#include <stdbool.h>

#include "app/dashcam_events.h"
#include "third_party/stateMachine.h"

typedef enum {
  DASHCAM_STATE_POWER_OFF = 0,
  DASHCAM_STATE_POWER_ON,
  DASHCAM_STATE_DVR,
  DASHCAM_STATE_WAKEUP_RECORD,
  DASHCAM_STATE_STANDBY_ARMED,
  DASHCAM_STATE_SYSTEM_REBOOT,
  DASHCAM_STATE_SYSTEM_ERROR,
  DASHCAM_STATE_PRE_SHUTDOWN
} dashcam_main_state_t;

typedef enum {
  DASHCAM_DVR_IDLE = 0,
  DASHCAM_DVR_STANDBY,
  DASHCAM_DVR_PLAY,
  DASHCAM_DVR_RECORD,
  DASHCAM_DVR_SYSTEM_CONFIG
} dashcam_dvr_substate_t;

typedef struct {
  struct stateMachine machine;
  dashcam_main_state_t main_state;
  dashcam_dvr_substate_t dvr_substate;
  dashcam_dvr_substate_t dvr_resume_substate;
  bool boot_completed;
  bool storage_ready;
  bool ignition_present;
  bool battery_low;
} dashcam_sm_t;

void dashcam_sm_init(dashcam_sm_t *sm);
int dashcam_sm_dispatch(dashcam_sm_t *sm, const dashcam_event_t *event);
void dashcam_sm_sync_view(dashcam_sm_t *sm);
const char *dashcam_sm_current_leaf_name(const dashcam_sm_t *sm);
const char *dashcam_sm_main_state_name(dashcam_main_state_t state);
const char *dashcam_sm_dvr_substate_name(dashcam_dvr_substate_t state);

#endif
