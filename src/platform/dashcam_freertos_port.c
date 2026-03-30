#include "platform/dashcam_osal.h"

#include <stdio.h>

void dashcam_freertos_app_start(dashcam_sm_t *sm) {
  (void)sm;
  printf("[rtos] create dashcam event task, ui task, key task, parking monitor task\n");
  printf("[rtos] wire each task to post dashcam_event_t into a central queue\n");
}

bool dashcam_freertos_post_event(const dashcam_event_t *event) {
  if (event == NULL) {
    return false;
  }

  printf("[rtos] queued event %d\n", event->id);
  return true;
}
