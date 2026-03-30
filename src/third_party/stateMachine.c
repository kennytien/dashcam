#include "third_party/stateMachine.h"

static struct state *resolve_entry_state(struct state *state) {
  while (state != NULL && state->entryState != NULL) {
    state = state->entryState;
  }
  return state;
}

static size_t collect_ancestry(struct state *state, struct state **buffer, size_t max_depth) {
  size_t count = 0;

  while (state != NULL && count < max_depth) {
    buffer[count++] = state;
    state = state->parentState;
  }

  return count;
}

static struct transition *find_transition(struct state *state, struct event *event) {
  while (state != NULL) {
    for (size_t i = 0; i < state->numTransitions; ++i) {
      struct transition *transition = &state->transitions[i];
      bool allowed = (transition->guard == NULL) ||
        transition->guard(transition->condition, event);

      if (transition->eventType == event->type && allowed) {
        return transition;
      }
    }
    state = state->parentState;
  }

  return NULL;
}

void stateM_init(struct stateMachine *stateMachine,
  struct state *initialState,
  struct state *errorState) {
  if (stateMachine == NULL) {
    return;
  }

  stateMachine->currentState = initialState;
  stateMachine->previousState = NULL;
  stateMachine->errorState = errorState;
}

int stateM_handleEvent(struct stateMachine *stateMachine, struct event *event) {
  struct state *from;
  struct state *to;
  struct state *from_path[16];
  struct state *to_path[16];
  struct transition *transition;
  size_t from_count;
  size_t to_count;
  size_t i;
  size_t from_index;
  size_t to_index;

  if (stateMachine == NULL || event == NULL || stateMachine->currentState == NULL) {
    return stateM_errArg;
  }

  transition = find_transition(stateMachine->currentState, event);
  if (transition == NULL) {
    return stateM_noStateChange;
  }

  from = stateMachine->currentState;
  to = transition->nextState != NULL ? transition->nextState : stateMachine->errorState;

  if (to == NULL) {
    stateMachine->previousState = from;
    stateMachine->currentState = stateMachine->errorState;
    return stateM_errorStateReached;
  }

  if (transition->action != NULL) {
    transition->action(from->data, event, to->data);
  }

  to = resolve_entry_state(to);

  if (to == NULL) {
    stateMachine->previousState = from;
    stateMachine->currentState = stateMachine->errorState;
    return stateM_errorStateReached;
  }

  if (from == to) {
    return stateM_stateLoopSelf;
  }

  from_count = collect_ancestry(from, from_path, 16);
  to_count = collect_ancestry(to, to_path, 16);
  from_index = from_count;
  to_index = to_count;

  while (from_index > 0 && to_index > 0 &&
         from_path[from_index - 1] == to_path[to_index - 1]) {
    --from_index;
    --to_index;
  }

  for (i = 0; i < from_index; ++i) {
    if (from_path[i]->exitAction != NULL) {
      from_path[i]->exitAction(from_path[i]->data, event);
    }
  }

  for (i = to_index; i > 0; --i) {
    struct state *entry_state = to_path[i - 1];
    if (entry_state->entryAction != NULL) {
      entry_state->entryAction(entry_state->data, event);
    }
  }

  stateMachine->previousState = from;
  stateMachine->currentState = to;

  if (stateMachine->currentState == stateMachine->errorState) {
    return stateM_errorStateReached;
  }

  if (stateMachine->currentState->numTransitions == 0 &&
      stateMachine->currentState->entryState == NULL) {
    return stateM_finalStateReached;
  }

  return stateM_stateChanged;
}

struct state *stateM_currentState(struct stateMachine *stateMachine) {
  return stateMachine != NULL ? stateMachine->currentState : NULL;
}

struct state *stateM_previousState(struct stateMachine *stateMachine) {
  return stateMachine != NULL ? stateMachine->previousState : NULL;
}

bool stateM_stopped(struct stateMachine *stateMachine) {
  if (stateMachine == NULL || stateMachine->currentState == NULL) {
    return true;
  }

  return stateMachine->currentState->numTransitions == 0 &&
    stateMachine->currentState->entryState == NULL;
}
