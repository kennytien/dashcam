#include <stdio.h>

#include "app/dashcam_sm.h"
#include "platform/dashcam_osal.h"
#include "services/dashcam_services.h"

static void send(dashcam_sm_t *sm, dashcam_event_id_t id) {
  dashcam_event_t event = {
    .id = id,
    .data = sm
  };
  dashcam_sm_dispatch(sm, &event);
}

int main(void) {
  dashcam_sm_t sm;
  int ret;

  dashcam_services_init();
  dashcam_sm_init(&sm);
  dashcam_freertos_app_start(&sm);

  send(&sm, DASHCAM_EVT_POWER_KEY_SHORT);
  send(&sm, DASHCAM_EVT_INIT_DONE);
  send(&sm, DASHCAM_EVT_UI_START_RECORD);
  send(&sm, DASHCAM_EVT_UI_ENTER_CONFIG);
  send(&sm, DASHCAM_EVT_UI_EXIT_CONFIG);
  send(&sm, DASHCAM_EVT_UI_STOP_RECORD);
  send(&sm, DASHCAM_EVT_PARKING_ARM_REQUEST);
  send(&sm, DASHCAM_EVT_WAKEUP_TRIGGER);
  send(&sm, DASHCAM_EVT_WAKEUP_RECORD_DONE);
  ret = dashcam_sm_dispatch(&sm, &(dashcam_event_t){ .id = DASHCAM_EVT_REBOOT_REQUEST, .data = &sm });

  printf("[demo] final leaf=%s main=%s ret=%d\n",
    dashcam_sm_current_leaf_name(&sm),
    dashcam_sm_main_state_name(sm.main_state),
    ret);
  return 0;
}
