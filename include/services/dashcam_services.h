#ifndef DASHCAM_SERVICES_H
#define DASHCAM_SERVICES_H

#include <stdbool.h>

typedef struct {
  bool sensors_ready;
  bool storage_ready;
  bool recording_active;
  bool playback_active;
  bool parking_armed;
  bool lcd_on;
} dashcam_service_status_t;

void dashcam_services_init(void);
void dashcam_services_power_up_pipeline(void);
void dashcam_services_power_down_pipeline(void);
void dashcam_services_reboot_pipeline(void);

void dashcam_services_start_preview(void);
void dashcam_services_stop_preview(void);
void dashcam_services_start_recording(const char *reason);
void dashcam_services_stop_recording(void);
void dashcam_services_start_playback(void);
void dashcam_services_stop_playback(void);
void dashcam_services_enter_low_power_preview(void);
void dashcam_services_exit_low_power_preview(void);
void dashcam_services_apply_system_config(void);
void dashcam_services_arm_parking_monitor(void);
void dashcam_services_disarm_parking_monitor(void);

const dashcam_service_status_t *dashcam_services_status(void);

#endif
