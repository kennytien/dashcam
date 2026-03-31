#include "app/dashcam_sm.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "services/dashcam_services.h"

typedef enum {
  DASHCAM_STATE_KIND_ROOT = 0,
  DASHCAM_STATE_KIND_POWER_OFF,
  DASHCAM_STATE_KIND_POWER_ON,
  DASHCAM_STATE_KIND_DVR,
  DASHCAM_STATE_KIND_DVR_IDLE,
  DASHCAM_STATE_KIND_DVR_STANDBY,
  DASHCAM_STATE_KIND_DVR_PLAY,
  DASHCAM_STATE_KIND_DVR_RECORD,
  DASHCAM_STATE_KIND_DVR_CONFIG,
  DASHCAM_STATE_KIND_WAKEUP_RECORD,
  DASHCAM_STATE_KIND_STANDBY_ARMED,
  DASHCAM_STATE_KIND_REBOOT,
  DASHCAM_STATE_KIND_SYSTEM_ERROR,
  DASHCAM_STATE_KIND_PRE_SHUTDOWN,
  DASHCAM_STATE_KIND_ERROR
} dashcam_state_kind_t;

typedef struct {
  dashcam_state_kind_t kind;
  const char *name;
  dashcam_sm_t *owner;
} dashcam_state_data_t;

static void sync_view_from_leaf(dashcam_sm_t *sm, const struct state *leaf);
static void select_dvr_entry(dashcam_sm_t *sm, dashcam_dvr_substate_t substate);
static dashcam_sm_t *owner_from_data(void *stateData);
static dashcam_state_kind_t kind_from_state(const struct state *state);
static bool guard_resume_substate(void *condition, struct event *event);
static bool guard_storage_ready(void *condition, struct event *event);

static void root_pre_shutdown_action(void *currentStateData, struct event *event, void *newStateData);
static void root_shutdown_action(void *currentStateData, struct event *event, void *newStateData);
static void root_reboot_action(void *currentStateData, struct event *event, void *newStateData);
static void boot_complete_action(void *currentStateData, struct event *event, void *newStateData);
static void save_resume_substate_action(void *currentStateData, struct event *event, void *newStateData);
static void wakeup_from_dvr_action(void *currentStateData, struct event *event, void *newStateData);
static void wakeup_from_armed_action(void *currentStateData, struct event *event, void *newStateData);
static void park_arm_action(void *currentStateData, struct event *event, void *newStateData);
static void park_disarm_to_dvr_action(void *currentStateData, struct event *event, void *newStateData);
static void wakeup_done_action(void *currentStateData, struct event *event, void *newStateData);

static void enter_power_off(void *stateData, struct event *event);
static void enter_power_on(void *stateData, struct event *event);
static void enter_dvr_idle(void *stateData, struct event *event);
static void enter_dvr_standby(void *stateData, struct event *event);
static void enter_dvr_play(void *stateData, struct event *event);
static void enter_dvr_record(void *stateData, struct event *event);
static void enter_dvr_config(void *stateData, struct event *event);
static void enter_wakeup_record(void *stateData, struct event *event);
static void enter_standby_armed(void *stateData, struct event *event);
static void enter_reboot(void *stateData, struct event *event);
static void enter_system_error(void *stateData, struct event *event);
static void enter_pre_shutdown(void *stateData, struct event *event);
static void enter_error(void *stateData, struct event *event);

static void exit_dvr_standby(void *stateData, struct event *event);
static void exit_dvr_play(void *stateData, struct event *event);
static void exit_dvr_record(void *stateData, struct event *event);
static void exit_standby_armed(void *stateData, struct event *event);

static dashcam_state_data_t g_root_data = { DASHCAM_STATE_KIND_ROOT, "ROOT", NULL };
static dashcam_state_data_t g_power_off_data = { DASHCAM_STATE_KIND_POWER_OFF, "POWER_OFF", NULL };
static dashcam_state_data_t g_power_on_data = { DASHCAM_STATE_KIND_POWER_ON, "POWER_ON", NULL };
static dashcam_state_data_t g_dvr_data = { DASHCAM_STATE_KIND_DVR, "DVR", NULL };
static dashcam_state_data_t g_dvr_idle_data = { DASHCAM_STATE_KIND_DVR_IDLE, "DVR_IDLE", NULL };
static dashcam_state_data_t g_dvr_standby_data = { DASHCAM_STATE_KIND_DVR_STANDBY, "DVR_STANDBY", NULL };
static dashcam_state_data_t g_dvr_play_data = { DASHCAM_STATE_KIND_DVR_PLAY, "DVR_PLAY", NULL };
static dashcam_state_data_t g_dvr_record_data = { DASHCAM_STATE_KIND_DVR_RECORD, "DVR_RECORD", NULL };
static dashcam_state_data_t g_dvr_config_data = { DASHCAM_STATE_KIND_DVR_CONFIG, "DVR_SYSTEM_CONFIG", NULL };
static dashcam_state_data_t g_wakeup_record_data = { DASHCAM_STATE_KIND_WAKEUP_RECORD, "WAKEUP_RECORD", NULL };
static dashcam_state_data_t g_standby_armed_data = { DASHCAM_STATE_KIND_STANDBY_ARMED, "STANDBY_ARMED", NULL };
static dashcam_state_data_t g_reboot_data = { DASHCAM_STATE_KIND_REBOOT, "SYSTEM_REBOOT", NULL };
static dashcam_state_data_t g_system_error_data = { DASHCAM_STATE_KIND_SYSTEM_ERROR, "SYSTEM_ERROR", NULL };
static dashcam_state_data_t g_pre_shutdown_data = { DASHCAM_STATE_KIND_PRE_SHUTDOWN, "PRE_SHUTDOWN", NULL };
static dashcam_state_data_t g_error_data = { DASHCAM_STATE_KIND_ERROR, "ERROR", NULL };

static struct state g_root_state;
static struct state g_power_off_state;
static struct state g_power_on_state;
static struct state g_dvr_state;
static struct state g_dvr_idle_state;
static struct state g_dvr_standby_state;
static struct state g_dvr_play_state;
static struct state g_dvr_record_state;
static struct state g_dvr_config_state;
static struct state g_wakeup_record_state;
static struct state g_standby_armed_state;
static struct state g_reboot_state;
static struct state g_system_error_state;
static struct state g_pre_shutdown_state;
static struct state g_error_state;

static struct transition g_root_transitions[] = {
  { DASHCAM_EVT_POWER_KEY_LONG, NULL, NULL, root_pre_shutdown_action, &g_pre_shutdown_state },
  { DASHCAM_EVT_SHUTDOWN_REQUEST, NULL, NULL, root_pre_shutdown_action, &g_pre_shutdown_state },
  { DASHCAM_EVT_BATTERY_LOW, NULL, NULL, root_pre_shutdown_action, &g_pre_shutdown_state },
  { DASHCAM_EVT_REBOOT_REQUEST, NULL, NULL, root_reboot_action, &g_reboot_state },
  { DASHCAM_EVT_STORAGE_ERROR, NULL, NULL, NULL, &g_system_error_state },
  { DASHCAM_EVT_STORAGE_FULL, NULL, NULL, NULL, &g_system_error_state },
  { DASHCAM_EVT_FATAL_ERROR, NULL, NULL, NULL, &g_system_error_state }
};

static struct transition g_pre_shutdown_transitions[] = {
  { DASHCAM_EVT_STORAGE_SYNC_DONE, NULL, NULL, root_shutdown_action, &g_power_off_state },
  { DASHCAM_EVT_FATAL_ERROR, NULL, NULL, root_shutdown_action, &g_power_off_state }
};

static struct transition g_system_error_transitions[] = {
  { DASHCAM_EVT_STORAGE_MOUNTED, NULL, NULL, NULL, &g_dvr_state },
  { DASHCAM_EVT_POWER_KEY_SHORT, NULL, NULL, NULL, &g_dvr_state },
  { DASHCAM_EVT_REBOOT_REQUEST, NULL, NULL, root_reboot_action, &g_reboot_state }
};

static struct transition g_power_off_transitions[] = {
  { DASHCAM_EVT_POWER_KEY_SHORT, NULL, NULL, NULL, &g_power_on_state }
};

static struct transition g_power_on_transitions[] = {
  { DASHCAM_EVT_INIT_DONE, NULL, NULL, boot_complete_action, &g_dvr_state },
  { DASHCAM_EVT_STORAGE_MOUNTED, NULL, NULL, boot_complete_action, &g_dvr_state },
  { DASHCAM_EVT_INIT_FAILED, NULL, NULL, root_reboot_action, &g_reboot_state }
};

static struct transition g_dvr_transitions[] = {
  { DASHCAM_EVT_WAKEUP_TRIGGER, NULL, NULL, wakeup_from_dvr_action, &g_wakeup_record_state },
  { DASHCAM_EVT_PARKING_ARM_REQUEST, NULL, NULL, park_arm_action, &g_standby_armed_state }
};

static struct transition g_dvr_idle_transitions[] = {
  { DASHCAM_EVT_UI_ENTER_STANDBY, NULL, NULL, NULL, &g_dvr_standby_state },
  { DASHCAM_EVT_UI_START_RECORD, NULL, guard_storage_ready, NULL, &g_dvr_record_state },
  { DASHCAM_EVT_UI_START_PLAYBACK, NULL, guard_storage_ready, NULL, &g_dvr_play_state },
  { DASHCAM_EVT_UI_ENTER_CONFIG, NULL, NULL, save_resume_substate_action, &g_dvr_config_state }
};

static struct transition g_dvr_standby_transitions[] = {
  { DASHCAM_EVT_UI_EXIT_STANDBY, NULL, NULL, NULL, &g_dvr_idle_state },
  { DASHCAM_EVT_UI_START_RECORD, NULL, guard_storage_ready, NULL, &g_dvr_record_state },
  { DASHCAM_EVT_UI_START_PLAYBACK, NULL, guard_storage_ready, NULL, &g_dvr_play_state },
  { DASHCAM_EVT_UI_ENTER_CONFIG, NULL, NULL, save_resume_substate_action, &g_dvr_config_state }
};

static struct transition g_dvr_play_transitions[] = {
  { DASHCAM_EVT_UI_STOP_PLAYBACK, NULL, NULL, NULL, &g_dvr_idle_state },
  { DASHCAM_EVT_UI_ENTER_CONFIG, NULL, NULL, save_resume_substate_action, &g_dvr_config_state }
};

static struct transition g_dvr_record_transitions[] = {
  { DASHCAM_EVT_UI_STOP_RECORD, NULL, NULL, NULL, &g_dvr_idle_state },
  { DASHCAM_EVT_UI_ENTER_CONFIG, NULL, NULL, save_resume_substate_action, &g_dvr_config_state }
};

static struct transition g_dvr_config_transitions[] = {
  { DASHCAM_EVT_UI_EXIT_CONFIG, (void *)(intptr_t)DASHCAM_DVR_RECORD, guard_resume_substate, NULL, &g_dvr_record_state },
  { DASHCAM_EVT_UI_EXIT_CONFIG, (void *)(intptr_t)DASHCAM_DVR_PLAY, guard_resume_substate, NULL, &g_dvr_play_state },
  { DASHCAM_EVT_UI_EXIT_CONFIG, (void *)(intptr_t)DASHCAM_DVR_STANDBY, guard_resume_substate, NULL, &g_dvr_standby_state },
  { DASHCAM_EVT_UI_EXIT_CONFIG, (void *)(intptr_t)DASHCAM_DVR_IDLE, guard_resume_substate, NULL, &g_dvr_idle_state }
};

static struct transition g_wakeup_record_transitions[] = {
  { DASHCAM_EVT_WAKEUP_RECORD_DONE, NULL, NULL, wakeup_done_action, &g_standby_armed_state }
};

static struct transition g_standby_armed_transitions[] = {
  { DASHCAM_EVT_WAKEUP_TRIGGER, NULL, NULL, wakeup_from_armed_action, &g_wakeup_record_state },
  { DASHCAM_EVT_PARKING_DISARM_REQUEST, NULL, NULL, park_disarm_to_dvr_action, &g_dvr_state },
  { DASHCAM_EVT_POWER_KEY_SHORT, NULL, NULL, park_disarm_to_dvr_action, &g_dvr_state }
};

static struct transition g_reboot_transitions[] = {
  { DASHCAM_EVT_INIT_DONE, NULL, NULL, NULL, &g_power_on_state }
};

static void init_states(void) {
  g_root_state = (struct state){
    .parentState = NULL,
    .entryState = NULL,
    .transitions = g_root_transitions,
    .numTransitions = sizeof(g_root_transitions) / sizeof(g_root_transitions[0]),
    .data = &g_root_data
  };

  g_power_off_state = (struct state){
    .parentState = &g_root_state,
    .transitions = g_power_off_transitions,
    .numTransitions = sizeof(g_power_off_transitions) / sizeof(g_power_off_transitions[0]),
    .data = &g_power_off_data,
    .entryAction = enter_power_off
  };

  g_power_on_state = (struct state){
    .parentState = &g_root_state,
    .transitions = g_power_on_transitions,
    .numTransitions = sizeof(g_power_on_transitions) / sizeof(g_power_on_transitions[0]),
    .data = &g_power_on_data,
    .entryAction = enter_power_on
  };

  g_dvr_state = (struct state){
    .parentState = &g_root_state,
    .entryState = &g_dvr_idle_state,
    .transitions = g_dvr_transitions,
    .numTransitions = sizeof(g_dvr_transitions) / sizeof(g_dvr_transitions[0]),
    .data = &g_dvr_data
  };

  g_dvr_idle_state = (struct state){
    .parentState = &g_dvr_state,
    .transitions = g_dvr_idle_transitions,
    .numTransitions = sizeof(g_dvr_idle_transitions) / sizeof(g_dvr_idle_transitions[0]),
    .data = &g_dvr_idle_data,
    .entryAction = enter_dvr_idle
  };

  g_dvr_standby_state = (struct state){
    .parentState = &g_dvr_state,
    .transitions = g_dvr_standby_transitions,
    .numTransitions = sizeof(g_dvr_standby_transitions) / sizeof(g_dvr_standby_transitions[0]),
    .data = &g_dvr_standby_data,
    .entryAction = enter_dvr_standby,
    .exitAction = exit_dvr_standby
  };

  g_dvr_play_state = (struct state){
    .parentState = &g_dvr_state,
    .transitions = g_dvr_play_transitions,
    .numTransitions = sizeof(g_dvr_play_transitions) / sizeof(g_dvr_play_transitions[0]),
    .data = &g_dvr_play_data,
    .entryAction = enter_dvr_play,
    .exitAction = exit_dvr_play
  };

  g_dvr_record_state = (struct state){
    .parentState = &g_dvr_state,
    .transitions = g_dvr_record_transitions,
    .numTransitions = sizeof(g_dvr_record_transitions) / sizeof(g_dvr_record_transitions[0]),
    .data = &g_dvr_record_data,
    .entryAction = enter_dvr_record,
    .exitAction = exit_dvr_record
  };

  g_dvr_config_state = (struct state){
    .parentState = &g_dvr_state,
    .transitions = g_dvr_config_transitions,
    .numTransitions = sizeof(g_dvr_config_transitions) / sizeof(g_dvr_config_transitions[0]),
    .data = &g_dvr_config_data,
    .entryAction = enter_dvr_config
  };

  g_wakeup_record_state = (struct state){
    .parentState = &g_root_state,
    .transitions = g_wakeup_record_transitions,
    .numTransitions = sizeof(g_wakeup_record_transitions) / sizeof(g_wakeup_record_transitions[0]),
    .data = &g_wakeup_record_data,
    .entryAction = enter_wakeup_record
  };

  g_standby_armed_state = (struct state){
    .parentState = &g_root_state,
    .transitions = g_standby_armed_transitions,
    .numTransitions = sizeof(g_standby_armed_transitions) / sizeof(g_standby_armed_transitions[0]),
    .data = &g_standby_armed_data,
    .entryAction = enter_standby_armed,
    .exitAction = exit_standby_armed
  };

  g_reboot_state = (struct state){
    .parentState = &g_root_state,
    .transitions = g_reboot_transitions,
    .numTransitions = sizeof(g_reboot_transitions) / sizeof(g_reboot_transitions[0]),
    .data = &g_reboot_data,
    .entryAction = enter_reboot
  };

  g_system_error_state = (struct state){
    .parentState = &g_root_state,
    .transitions = g_system_error_transitions,
    .numTransitions = sizeof(g_system_error_transitions) / sizeof(g_system_error_transitions[0]),
    .data = &g_system_error_data,
    .entryAction = enter_system_error
  };

  g_pre_shutdown_state = (struct state){
    .parentState = &g_root_state,
    .transitions = g_pre_shutdown_transitions,
    .numTransitions = sizeof(g_pre_shutdown_transitions) / sizeof(g_pre_shutdown_transitions[0]),
    .data = &g_pre_shutdown_data,
    .entryAction = enter_pre_shutdown
  };

  g_error_state = (struct state){
    .parentState = NULL,
    .transitions = NULL,
    .numTransitions = 0,
    .data = &g_error_data,
    .entryAction = enter_error
  };
}

static void bind_owner(dashcam_sm_t *sm) {
  dashcam_state_data_t *all_data[] = {
    &g_root_data,
    &g_power_off_data,
    &g_power_on_data,
    &g_dvr_data,
    &g_dvr_idle_data,
    &g_dvr_standby_data,
    &g_dvr_play_data,
    &g_dvr_record_data,
    &g_dvr_config_data,
    &g_wakeup_record_data,
    &g_standby_armed_data,
    &g_reboot_data,
    &g_system_error_data,
    &g_pre_shutdown_data,
    &g_error_data
  };

  for (size_t i = 0; i < sizeof(all_data) / sizeof(all_data[0]); ++i) {
    all_data[i]->owner = sm;
  }
}

void dashcam_sm_init(dashcam_sm_t *sm) {
  if (sm == NULL) {
    return;
  }

  memset(sm, 0, sizeof(*sm));
  init_states();
  bind_owner(sm);
  g_dvr_state.entryState = &g_dvr_idle_state;

  sm->main_state = DASHCAM_STATE_POWER_OFF;
  sm->dvr_substate = DASHCAM_DVR_IDLE;
  sm->dvr_resume_substate = DASHCAM_DVR_IDLE;

  stateM_init(&sm->machine, &g_power_off_state, &g_error_state);
  enter_power_off(&g_power_off_data, NULL);
  dashcam_sm_sync_view(sm);
}

int dashcam_sm_dispatch(dashcam_sm_t *sm, const dashcam_event_t *event) {
  dashcam_event_t local_event;
  struct event sm_event;
  int ret;

  if (sm == NULL || event == NULL) {
    return stateM_errArg;
  }

  printf("[evt] %d in %s\n", event->id, dashcam_sm_current_leaf_name(sm));

  local_event = *event;
  if (local_event.data == NULL) {
    local_event.data = sm;
  }

  sm_event.type = local_event.id;
  sm_event.data = &local_event;
  ret = stateM_handleEvent(&sm->machine, &sm_event);
  dashcam_sm_sync_view(sm);

  printf("[sm] current=%s main=%s",
    dashcam_sm_current_leaf_name(sm),
    dashcam_sm_main_state_name(sm->main_state));
  if (sm->main_state == DASHCAM_STATE_DVR) {
    printf(" dvr=%s", dashcam_sm_dvr_substate_name(sm->dvr_substate));
  }
  printf(" ret=%d\n", ret);

  return ret;
}

void dashcam_sm_sync_view(dashcam_sm_t *sm) {
  if (sm == NULL) {
    return;
  }

  sync_view_from_leaf(sm, stateM_currentState(&sm->machine));
}

const char *dashcam_sm_current_leaf_name(const dashcam_sm_t *sm) {
  const struct state *current;
  const dashcam_state_data_t *data;

  if (sm == NULL) {
    return "NULL";
  }

  current = stateM_currentState((struct stateMachine *)&sm->machine);
  if (current == NULL || current->data == NULL) {
    return "UNKNOWN";
  }

  data = (const dashcam_state_data_t *)current->data;
  return data->name;
}

const char *dashcam_sm_main_state_name(dashcam_main_state_t state) {
  switch (state) {
    case DASHCAM_STATE_POWER_OFF: return "POWER_OFF";
    case DASHCAM_STATE_POWER_ON: return "POWER_ON";
    case DASHCAM_STATE_DVR: return "DVR";
    case DASHCAM_STATE_WAKEUP_RECORD: return "WAKEUP_RECORD";
    case DASHCAM_STATE_STANDBY_ARMED: return "STANDBY_ARMED";
    case DASHCAM_STATE_SYSTEM_REBOOT: return "SYSTEM_REBOOT";
    case DASHCAM_STATE_SYSTEM_ERROR: return "SYSTEM_ERROR";
    case DASHCAM_STATE_PRE_SHUTDOWN: return "PRE_SHUTDOWN";
    default: return "UNKNOWN";
  }
}

const char *dashcam_sm_dvr_substate_name(dashcam_dvr_substate_t state) {
  switch (state) {
    case DASHCAM_DVR_IDLE: return "IDLE";
    case DASHCAM_DVR_STANDBY: return "STANDBY";
    case DASHCAM_DVR_PLAY: return "PLAY";
    case DASHCAM_DVR_RECORD: return "RECORD";
    case DASHCAM_DVR_SYSTEM_CONFIG: return "SYSTEM_CONFIG";
    default: return "UNKNOWN";
  }
}

static dashcam_sm_t *owner_from_data(void *stateData) {
  dashcam_state_data_t *data = (dashcam_state_data_t *)stateData;
  return data != NULL ? data->owner : NULL;
}

static dashcam_state_kind_t kind_from_state(const struct state *state) {
  const dashcam_state_data_t *data;

  if (state == NULL || state->data == NULL) {
    return DASHCAM_STATE_KIND_ERROR;
  }

  data = (const dashcam_state_data_t *)state->data;
  return data->kind;
}

static bool guard_resume_substate(void *condition, struct event *event) {
  const dashcam_event_t *dashcam_event;
  dashcam_sm_t *sm;
  dashcam_dvr_substate_t target;

  dashcam_event = event != NULL ? (const dashcam_event_t *)event->data : NULL;
  if (dashcam_event == NULL || dashcam_event->data == NULL) {
    return false;
  }

  sm = (dashcam_sm_t *)dashcam_event->data;
  target = (dashcam_dvr_substate_t)(intptr_t)condition;
  return sm->dvr_resume_substate == target;
}

static bool guard_storage_ready(void *condition, struct event *event) {
  const dashcam_event_t *dashcam_event;
  dashcam_sm_t *sm;
  (void)condition;

  dashcam_event = event != NULL ? (const dashcam_event_t *)event->data : NULL;
  if (dashcam_event == NULL || dashcam_event->data == NULL) {
    return false;
  }

  sm = (dashcam_sm_t *)dashcam_event->data;
  return sm->storage_ready;
}

static void sync_view_from_leaf(dashcam_sm_t *sm, const struct state *leaf) {
  dashcam_state_kind_t kind = kind_from_state(leaf);

  switch (kind) {
    case DASHCAM_STATE_KIND_POWER_OFF:
      sm->main_state = DASHCAM_STATE_POWER_OFF;
      sm->dvr_substate = DASHCAM_DVR_IDLE;
      break;
    case DASHCAM_STATE_KIND_POWER_ON:
      sm->main_state = DASHCAM_STATE_POWER_ON;
      sm->dvr_substate = DASHCAM_DVR_IDLE;
      break;
    case DASHCAM_STATE_KIND_DVR_IDLE:
      sm->main_state = DASHCAM_STATE_DVR;
      sm->dvr_substate = DASHCAM_DVR_IDLE;
      break;
    case DASHCAM_STATE_KIND_DVR_STANDBY:
      sm->main_state = DASHCAM_STATE_DVR;
      sm->dvr_substate = DASHCAM_DVR_STANDBY;
      break;
    case DASHCAM_STATE_KIND_DVR_PLAY:
      sm->main_state = DASHCAM_STATE_DVR;
      sm->dvr_substate = DASHCAM_DVR_PLAY;
      break;
    case DASHCAM_STATE_KIND_DVR_RECORD:
      sm->main_state = DASHCAM_STATE_DVR;
      sm->dvr_substate = DASHCAM_DVR_RECORD;
      break;
    case DASHCAM_STATE_KIND_DVR_CONFIG:
      sm->main_state = DASHCAM_STATE_DVR;
      sm->dvr_substate = DASHCAM_DVR_SYSTEM_CONFIG;
      break;
    case DASHCAM_STATE_KIND_WAKEUP_RECORD:
      sm->main_state = DASHCAM_STATE_WAKEUP_RECORD;
      break;
    case DASHCAM_STATE_KIND_STANDBY_ARMED:
      sm->main_state = DASHCAM_STATE_STANDBY_ARMED;
      break;
    case DASHCAM_STATE_KIND_REBOOT:
      sm->main_state = DASHCAM_STATE_SYSTEM_REBOOT;
      break;
    case DASHCAM_STATE_KIND_SYSTEM_ERROR:
      sm->main_state = DASHCAM_STATE_SYSTEM_ERROR;
      break;
    case DASHCAM_STATE_KIND_PRE_SHUTDOWN:
      sm->main_state = DASHCAM_STATE_PRE_SHUTDOWN;
      break;
    case DASHCAM_STATE_KIND_DVR:
      sm->main_state = DASHCAM_STATE_DVR;
      break;
    case DASHCAM_STATE_KIND_ROOT:
    case DASHCAM_STATE_KIND_ERROR:
    default:
      break;
  }
}

static void select_dvr_entry(dashcam_sm_t *sm, dashcam_dvr_substate_t substate) {
  if (sm == NULL) {
    return;
  }

  sm->dvr_resume_substate = substate;

  switch (substate) {
    case DASHCAM_DVR_STANDBY:
      g_dvr_state.entryState = &g_dvr_standby_state;
      break;
    case DASHCAM_DVR_PLAY:
      g_dvr_state.entryState = &g_dvr_play_state;
      break;
    case DASHCAM_DVR_RECORD:
      g_dvr_state.entryState = &g_dvr_record_state;
      break;
    case DASHCAM_DVR_SYSTEM_CONFIG:
    case DASHCAM_DVR_IDLE:
    default:
      g_dvr_state.entryState = &g_dvr_idle_state;
      break;
  }
}

static void root_pre_shutdown_action(void *currentStateData, struct event *event, void *newStateData) {
  dashcam_sm_t *sm = owner_from_data(currentStateData);
  const dashcam_event_t *dashcam_event = event != NULL ? (const dashcam_event_t *)event->data : NULL;
  (void)newStateData;

  if (sm == NULL) {
    return;
  }

  sm->battery_low = (dashcam_event != NULL && dashcam_event->id == DASHCAM_EVT_BATTERY_LOW);
  select_dvr_entry(sm, DASHCAM_DVR_IDLE);
}

static void root_shutdown_action(void *currentStateData, struct event *event, void *newStateData) {
  dashcam_sm_t *sm = owner_from_data(currentStateData);
  (void)event;
  (void)newStateData;

  if (sm == NULL) {
    return;
  }

  // sm->battery_low is already set by root_pre_shutdown_action
  select_dvr_entry(sm, DASHCAM_DVR_IDLE);
}

static void root_reboot_action(void *currentStateData, struct event *event, void *newStateData) {
  dashcam_sm_t *sm = owner_from_data(currentStateData);
  (void)event;
  (void)newStateData;

  if (sm == NULL) {
    return;
  }

  sm->boot_completed = false;
}

static void boot_complete_action(void *currentStateData, struct event *event, void *newStateData) {
  dashcam_sm_t *sm = owner_from_data(currentStateData);
  (void)event;
  (void)newStateData;

  if (sm == NULL) {
    return;
  }

  sm->boot_completed = true;
  sm->storage_ready = true;
  select_dvr_entry(sm, DASHCAM_DVR_IDLE);
}

static void save_resume_substate_action(void *currentStateData, struct event *event, void *newStateData) {
  dashcam_sm_t *sm = owner_from_data(currentStateData);
  (void)event;
  (void)newStateData;

  if (sm == NULL) {
    return;
  }

  sm->dvr_resume_substate = sm->dvr_substate;
}

static void wakeup_from_dvr_action(void *currentStateData, struct event *event, void *newStateData) {
  dashcam_sm_t *sm = owner_from_data(currentStateData);
  (void)event;
  (void)newStateData;

  if (sm == NULL) {
    return;
  }

  sm->dvr_resume_substate = sm->dvr_substate;
}

static void wakeup_from_armed_action(void *currentStateData, struct event *event, void *newStateData) {
  dashcam_sm_t *sm = owner_from_data(currentStateData);
  (void)event;
  (void)newStateData;

  if (sm == NULL) {
    return;
  }

  sm->dvr_resume_substate = DASHCAM_DVR_IDLE;
}

static void park_arm_action(void *currentStateData, struct event *event, void *newStateData) {
  dashcam_sm_t *sm = owner_from_data(currentStateData);
  (void)event;
  (void)newStateData;

  if (sm == NULL) {
    return;
  }

  sm->dvr_resume_substate = sm->dvr_substate;
}

static void park_disarm_to_dvr_action(void *currentStateData, struct event *event, void *newStateData) {
  dashcam_sm_t *sm = owner_from_data(currentStateData);
  (void)event;
  (void)newStateData;

  if (sm == NULL) {
    return;
  }

  select_dvr_entry(sm, DASHCAM_DVR_IDLE);
}

static void wakeup_done_action(void *currentStateData, struct event *event, void *newStateData) {
  (void)currentStateData;
  (void)event;
  (void)newStateData;
}

static void enter_power_off(void *stateData, struct event *event) {
  dashcam_sm_t *sm = owner_from_data(stateData);
  (void)event;

  dashcam_services_stop_playback();
  dashcam_services_stop_recording();
  dashcam_services_power_down_pipeline();

  if (sm != NULL) {
    sm->boot_completed = false;
    sm->storage_ready = false;
  }
}

static void enter_power_on(void *stateData, struct event *event) {
  dashcam_sm_t *sm = owner_from_data(stateData);
  (void)event;

  dashcam_services_power_up_pipeline();
  if (sm != NULL) {
    sm->boot_completed = false;
  }
}

static void enter_dvr_idle(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  dashcam_services_start_preview();
}

static void enter_dvr_standby(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  dashcam_services_enter_low_power_preview();
}

static void enter_dvr_play(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  dashcam_services_start_playback();
}

static void enter_dvr_record(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  dashcam_services_exit_low_power_preview();
  dashcam_services_start_recording("user request");
}

static void enter_dvr_config(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  dashcam_services_apply_system_config();
}

static void enter_wakeup_record(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  dashcam_services_start_recording("parking wakeup");
}

static void enter_standby_armed(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  dashcam_services_arm_parking_monitor();
  dashcam_services_enter_low_power_preview();
}

static void enter_reboot(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  dashcam_services_reboot_pipeline();
}

static void enter_system_error(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  printf("[sm] entered system error state\n");
  dashcam_services_stop_recording();
  dashcam_services_stop_playback();
}

static void enter_pre_shutdown(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  printf("[sm] entering pre-shutdown (flushing data...)\n");
  dashcam_services_stop_recording();
  dashcam_services_stop_playback();
  // 模擬同步完成：在實際系統中，這會由驅動層回報事件
  // 在此 Skeleton 中，我們可以假設同步很快完成
}

static void enter_error(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  printf("[sm] entered error state\n");
}

static void exit_dvr_standby(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  dashcam_services_exit_low_power_preview();
}

static void exit_dvr_play(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  dashcam_services_stop_playback();
}

static void exit_dvr_record(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  dashcam_services_stop_recording();
}

static void exit_standby_armed(void *stateData, struct event *event) {
  (void)stateData;
  (void)event;
  dashcam_services_disarm_parking_monitor();
}
