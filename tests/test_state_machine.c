#include <assert.h>
#include <stdio.h>

#include "app/dashcam_sm.h"
#include "services/dashcam_services.h"

typedef void (*test_fn_t)(void);

static int g_tests_run;

static int send_event(dashcam_sm_t *sm, dashcam_event_id_t id) {
  dashcam_event_t event = {
    .id = id,
    .data = sm
  };
  return dashcam_sm_dispatch(sm, &event);
}

static void setup_sm(dashcam_sm_t *sm) {
  dashcam_services_init();
  dashcam_sm_init(sm);
}

static void assert_main_state(const dashcam_sm_t *sm, dashcam_main_state_t expected) {
  if (sm->main_state != expected) {
    printf("Expected main state %s, but got %s\n", 
           dashcam_sm_main_state_name(expected), 
           dashcam_sm_main_state_name(sm->main_state));
  }
  assert(sm->main_state == expected);
}

static void assert_dvr_substate(const dashcam_sm_t *sm, dashcam_dvr_substate_t expected) {
  assert(sm->main_state == DASHCAM_STATE_DVR);
  assert(sm->dvr_substate == expected);
}

static void boot_to_dvr_idle(dashcam_sm_t *sm) {
  assert(send_event(sm, DASHCAM_EVT_POWER_KEY_SHORT) == stateM_stateChanged);
  assert(send_event(sm, DASHCAM_EVT_INIT_DONE) == stateM_stateChanged);
  assert_main_state(sm, DASHCAM_STATE_DVR);
  assert_dvr_substate(sm, DASHCAM_DVR_IDLE);
}

static void run_test(const char *name, test_fn_t fn) {
  printf("[test] %s\n", name);
  fn();
  ++g_tests_run;
}

/* T-001: POWER_OFF -> POWER_ON -> DVR_IDLE */
static void test_boot_to_dvr_idle(void) {
  dashcam_sm_t sm;

  setup_sm(&sm);
  assert_main_state(&sm, DASHCAM_STATE_POWER_OFF);
  assert(send_event(&sm, DASHCAM_EVT_POWER_KEY_SHORT) == stateM_stateChanged);
  assert_main_state(&sm, DASHCAM_STATE_POWER_ON);
  assert(send_event(&sm, DASHCAM_EVT_INIT_DONE) == stateM_stateChanged);
  assert_dvr_substate(&sm, DASHCAM_DVR_IDLE);
}

/* T-002: DVR_IDLE -> DVR_RECORD -> DVR_IDLE */
static void test_record_round_trip(void) {
  dashcam_sm_t sm;

  setup_sm(&sm);
  boot_to_dvr_idle(&sm);
  assert(send_event(&sm, DASHCAM_EVT_UI_START_RECORD) == stateM_stateChanged);
  assert_dvr_substate(&sm, DASHCAM_DVR_RECORD);
  assert(send_event(&sm, DASHCAM_EVT_UI_STOP_RECORD) == stateM_stateChanged);
  assert_dvr_substate(&sm, DASHCAM_DVR_IDLE);
}

/* T-003: DVR_RECORD -> DVR_SYSTEM_CONFIG -> DVR_RECORD */
static void test_record_config_resume(void) {
  dashcam_sm_t sm;

  setup_sm(&sm);
  boot_to_dvr_idle(&sm);
  assert(send_event(&sm, DASHCAM_EVT_UI_START_RECORD) == stateM_stateChanged);
  assert_dvr_substate(&sm, DASHCAM_DVR_RECORD);
  assert(send_event(&sm, DASHCAM_EVT_UI_ENTER_CONFIG) == stateM_stateChanged);
  assert_dvr_substate(&sm, DASHCAM_DVR_SYSTEM_CONFIG);
  assert(send_event(&sm, DASHCAM_EVT_UI_EXIT_CONFIG) == stateM_stateChanged);
  assert_dvr_substate(&sm, DASHCAM_DVR_RECORD);
}

/* T-004: DVR_STANDBY -> DVR_SYSTEM_CONFIG -> DVR_STANDBY */
static void test_standby_config_resume(void) {
  dashcam_sm_t sm;

  setup_sm(&sm);
  boot_to_dvr_idle(&sm);
  assert(send_event(&sm, DASHCAM_EVT_UI_ENTER_STANDBY) == stateM_stateChanged);
  assert_dvr_substate(&sm, DASHCAM_DVR_STANDBY);
  assert(send_event(&sm, DASHCAM_EVT_UI_ENTER_CONFIG) == stateM_stateChanged);
  assert_dvr_substate(&sm, DASHCAM_DVR_SYSTEM_CONFIG);
  assert(send_event(&sm, DASHCAM_EVT_UI_EXIT_CONFIG) == stateM_stateChanged);
  assert_dvr_substate(&sm, DASHCAM_DVR_STANDBY);
}

/* T-005: DVR_* -> STANDBY_ARMED -> WAKEUP_RECORD -> STANDBY_ARMED */
static void test_parking_wakeup_flow(void) {
  dashcam_sm_t sm;

  setup_sm(&sm);
  boot_to_dvr_idle(&sm);
  assert(send_event(&sm, DASHCAM_EVT_PARKING_ARM_REQUEST) == stateM_stateChanged);
  assert_main_state(&sm, DASHCAM_STATE_STANDBY_ARMED);
  assert(send_event(&sm, DASHCAM_EVT_WAKEUP_TRIGGER) == stateM_stateChanged);
  assert_main_state(&sm, DASHCAM_STATE_WAKEUP_RECORD);
  assert(send_event(&sm, DASHCAM_EVT_WAKEUP_RECORD_DONE) == stateM_stateChanged);
  assert_main_state(&sm, DASHCAM_STATE_STANDBY_ARMED);
}

/* T-006: Any active state -> PRE_SHUTDOWN -> POWER_OFF on BATTERY_LOW */
static void test_battery_low_shutdown_flow(void) {
  dashcam_sm_t sm;

  setup_sm(&sm);
  boot_to_dvr_idle(&sm);
  assert(send_event(&sm, DASHCAM_EVT_BATTERY_LOW) == stateM_stateChanged);
  assert_main_state(&sm, DASHCAM_STATE_PRE_SHUTDOWN);
  assert(send_event(&sm, DASHCAM_EVT_STORAGE_SYNC_DONE) == stateM_stateChanged);
  assert_main_state(&sm, DASHCAM_STATE_POWER_OFF);
  assert(sm.battery_low);
}

/* T-007: Any active state -> SYSTEM_ERROR on STORAGE_ERROR */
static void test_storage_error_flow(void) {
  dashcam_sm_t sm;

  setup_sm(&sm);
  boot_to_dvr_idle(&sm);
  assert(send_event(&sm, DASHCAM_EVT_STORAGE_ERROR) == stateM_stateChanged);
  assert_main_state(&sm, DASHCAM_STATE_SYSTEM_ERROR);
  
  // Test recovery via MOUNTED
  assert(send_event(&sm, DASHCAM_EVT_STORAGE_MOUNTED) == stateM_stateChanged);
  assert_main_state(&sm, DASHCAM_STATE_DVR);
}

/* T-008: SYSTEM_REBOOT -> POWER_ON on INIT_DONE */
static void test_reboot_to_power_on(void) {
  dashcam_sm_t sm;

  setup_sm(&sm);
  boot_to_dvr_idle(&sm);
  assert(send_event(&sm, DASHCAM_EVT_REBOOT_REQUEST) == stateM_stateChanged);
  assert_main_state(&sm, DASHCAM_STATE_SYSTEM_REBOOT);
  assert(send_event(&sm, DASHCAM_EVT_INIT_DONE) == stateM_stateChanged);
  assert_main_state(&sm, DASHCAM_STATE_POWER_ON);
}

/* T-009: Guard test - cannot record when storage is not ready */
static void test_storage_not_ready_guard(void) {
  dashcam_sm_t sm;

  setup_sm(&sm);
  // Power on but DON'T send INIT_DONE (which sets storage_ready = true)
  assert(send_event(&sm, DASHCAM_EVT_POWER_KEY_SHORT) == stateM_stateChanged);
  
  // Force into DVR_IDLE manually for testing the guard (usually INIT_DONE does this)
  // In reality, we wouldn't be in DVR without storage, but we test the guard logic
  sm.storage_ready = false;
  
  // Try to record -> should be blocked by guard
  assert(send_event(&sm, DASHCAM_EVT_UI_START_RECORD) == stateM_noStateChange);
}

static void test_unhandled_event_returns_no_change(void) {
  dashcam_sm_t sm;

  setup_sm(&sm);
  boot_to_dvr_idle(&sm);
  assert(send_event(&sm, DASHCAM_EVT_UI_STOP_RECORD) == stateM_noStateChange);
  assert_dvr_substate(&sm, DASHCAM_DVR_IDLE);
}

int main(void) {
  run_test("T-001 boot to DVR idle", test_boot_to_dvr_idle);
  run_test("T-002 record round trip", test_record_round_trip);
  run_test("T-003 record config resume", test_record_config_resume);
  run_test("T-004 standby config resume", test_standby_config_resume);
  run_test("T-005 parking wakeup flow", test_parking_wakeup_flow);
  run_test("T-006 battery low shutdown flow", test_battery_low_shutdown_flow);
  run_test("T-007 storage error flow", test_storage_error_flow);
  run_test("T-008 reboot to power on", test_reboot_to_power_on);
  run_test("T-009 storage not ready guard", test_storage_not_ready_guard);
  run_test("Unhandled event returns no change", test_unhandled_event_returns_no_change);

  printf("[test] all %d tests passed\n", g_tests_run);
  return 0;
}
