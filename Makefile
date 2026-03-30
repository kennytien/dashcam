CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Iinclude
DEBUG_CFLAGS := $(CFLAGS) -g -O0
ASAN_CFLAGS := $(CFLAGS) -fsanitize=address -g -O0

APP_SRCS := \
	src/main.c \
	src/app/dashcam_sm.c \
	src/services/dashcam_services.c \
	src/platform/dashcam_freertos_port.c \
	src/third_party/stateMachine.c

TEST_SRCS := \
	tests/test_state_machine.c \
	src/app/dashcam_sm.c \
	src/services/dashcam_services.c \
	src/third_party/stateMachine.c

APP_TARGET := dashcam_demo
TEST_TARGET := test_state_machine
DEBUG_TARGET := dashcam_demo_debug
ASAN_TARGET := test_state_machine_asan

.PHONY: all test debug asan run run-test run-debug run-asan clean

all: $(APP_TARGET)

$(APP_TARGET): $(APP_SRCS)
	$(CC) $(CFLAGS) $(APP_SRCS) -o $(APP_TARGET)

test: $(TEST_TARGET)

$(TEST_TARGET): $(TEST_SRCS)
	$(CC) $(CFLAGS) $(TEST_SRCS) -o $(TEST_TARGET)

debug: $(DEBUG_TARGET)

$(DEBUG_TARGET): $(APP_SRCS)
	$(CC) $(DEBUG_CFLAGS) $(APP_SRCS) -o $(DEBUG_TARGET)

asan: $(ASAN_TARGET)

$(ASAN_TARGET): $(TEST_SRCS)
	$(CC) $(ASAN_CFLAGS) $(TEST_SRCS) -o $(ASAN_TARGET)

run: $(APP_TARGET)
	./$(APP_TARGET)

run-test: $(TEST_TARGET)
	stdbuf -o0 ./$(TEST_TARGET)

run-debug: $(DEBUG_TARGET)
	./$(DEBUG_TARGET)

run-asan: $(ASAN_TARGET)
	ASAN_OPTIONS=detect_leaks=0 stdbuf -o0 ./$(ASAN_TARGET)

clean:
	rm -f $(APP_TARGET) $(TEST_TARGET) $(DEBUG_TARGET) $(ASAN_TARGET)
