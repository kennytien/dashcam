#include "services/dashcam_services.h"

#include <stdio.h>

static dashcam_service_status_t g_status;

static void log_call(const char *message) {
  printf("[svc] %s\n", message);
}

void dashcam_services_init(void) {
  g_status = (dashcam_service_status_t){
    .lcd_on = true
  };
  log_call("services initialized");
}

void dashcam_services_power_up_pipeline(void) {
  g_status.sensors_ready = true;
  g_status.lcd_on = true;
  log_call("power up pipeline");
}

void dashcam_services_power_down_pipeline(void) {
  g_status.recording_active = false;
  g_status.playback_active = false;
  g_status.lcd_on = false;
  log_call("power down pipeline");
}

void dashcam_services_reboot_pipeline(void) {
  log_call("reboot pipeline");
}

void dashcam_services_start_preview(void) {
  g_status.lcd_on = true;
  log_call("start preview");
}

void dashcam_services_stop_preview(void) {
  log_call("stop preview");
}

void dashcam_services_start_recording(const char *reason) {
  g_status.recording_active = true;
  g_status.playback_active = false;
  printf("[svc] start recording (%s)\n", reason);
}

void dashcam_services_stop_recording(void) {
  g_status.recording_active = false;
  log_call("stop recording");
}

void dashcam_services_start_playback(void) {
  g_status.playback_active = true;
  g_status.recording_active = false;
  log_call("start playback");
}

void dashcam_services_stop_playback(void) {
  g_status.playback_active = false;
  log_call("stop playback");
}

void dashcam_services_enter_low_power_preview(void) {
  g_status.lcd_on = false;
  log_call("enter low power preview");
}

void dashcam_services_exit_low_power_preview(void) {
  g_status.lcd_on = true;
  log_call("exit low power preview");
}

void dashcam_services_apply_system_config(void) {
  log_call("apply system configuration");
}

void dashcam_services_arm_parking_monitor(void) {
  g_status.parking_armed = true;
  log_call("arm parking monitor");
}

void dashcam_services_disarm_parking_monitor(void) {
  g_status.parking_armed = false;
  log_call("disarm parking monitor");
}

const dashcam_service_status_t *dashcam_services_status(void) {
  return &g_status;
}
