#ifndef DASHCAM_OSAL_H
#define DASHCAM_OSAL_H

#include <stdbool.h>

#include "app/dashcam_events.h"
#include "app/dashcam_sm.h"

void dashcam_freertos_app_start(dashcam_sm_t *sm);
bool dashcam_freertos_post_event(const dashcam_event_t *event);

#endif
