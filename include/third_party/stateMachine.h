#ifndef STATEMACHINE_H
#define STATEMACHINE_H

#include <stdbool.h>
#include <stddef.h>

struct event {
  int type;
  void *data;
};

struct state;

struct transition {
  int eventType;
  void *condition;
  bool (*guard)(void *condition, struct event *event);
  void (*action)(void *currentStateData, struct event *event, void *newStateData);
  struct state *nextState;
};

struct state {
  struct state *parentState;
  struct state *entryState;
  struct transition *transitions;
  size_t numTransitions;
  void *data;
  void (*entryAction)(void *stateData, struct event *event);
  void (*exitAction)(void *stateData, struct event *event);
};

struct stateMachine {
  struct state *currentState;
  struct state *previousState;
  struct state *errorState;
};

enum stateM_handleEventRetVals {
  stateM_errArg = -2,
  stateM_errorStateReached = -1,
  stateM_stateChanged = 0,
  stateM_stateLoopSelf = 1,
  stateM_noStateChange = 2,
  stateM_finalStateReached = 3
};

void stateM_init(struct stateMachine *stateMachine,
  struct state *initialState,
  struct state *errorState);

int stateM_handleEvent(struct stateMachine *stateMachine, struct event *event);
struct state *stateM_currentState(struct stateMachine *stateMachine);
struct state *stateM_previousState(struct stateMachine *stateMachine);
bool stateM_stopped(struct stateMachine *stateMachine);

#endif
