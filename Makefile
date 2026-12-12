CC = cc
QCC = qcc
QNX_VARIANT = gcc_ntox86_64
BUILD = build/host
CPPFLAGS = -D_POSIX_C_SOURCE=200809L -D_DARWIN_C_SOURCE -D_QNX_SOURCE -Isrc
CFLAGS = -O2 -std=c11 -Wall -Wextra -Wpedantic -Werror
LDLIBS = -pthread
COMMON = src/timing.c src/platform.c
PROBE = src/main.c src/measurement.c src/output.c
HEADERS = src/timing.h src/platform.h
PROBE_HEADERS = src/measurement.h src/output.h

.PHONY: all test test-tools qnx qnx-test-build clean
all: $(BUILD)/qnx-wakecheck $(BUILD)/wakecheck-load

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/qnx-wakecheck: $(PROBE) $(COMMON) $(HEADERS) $(PROBE_HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(PROBE) $(COMMON) $(LDLIBS) -o $@

$(BUILD)/wakecheck-load: src/load.c $(COMMON) $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) src/load.c $(COMMON) $(LDLIBS) -o $@

$(BUILD)/test-timing: tests/test_timing.c src/timing.c src/timing.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_timing.c src/timing.c $(LDLIBS) -o $@

$(BUILD)/test-sleep: tests/test_sleep.c $(COMMON) $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_sleep.c src/timing.c $(LDLIBS) -o $@

$(BUILD)/test-sleep-absolute: tests/test_sleep.c $(COMMON) $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) -DWC_TEST_ABSOLUTE $(CFLAGS) tests/test_sleep.c src/timing.c $(LDLIBS) -o $@

$(BUILD)/fixture-wakecheck: $(PROBE) src/timing.c tests/fixture_platform.c $(HEADERS) $(PROBE_HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(PROBE) src/timing.c tests/fixture_platform.c $(LDLIBS) -o $@

test: all $(BUILD)/test-timing $(BUILD)/test-sleep $(BUILD)/test-sleep-absolute $(BUILD)/fixture-wakecheck
	$(BUILD)/test-timing
	$(BUILD)/test-sleep
	$(BUILD)/test-sleep-absolute
	sh tests/cli.sh $(BUILD)
	sh tests/release_gate.sh examples/release-gate/qualify.sh $(BUILD)/fixture-wakecheck

test-tools: $(BUILD)/fixture-wakecheck
	python3 tests/test_tools.py $(BUILD)

qnx:
	$(MAKE) all build/qnx/qnx-smoke CC="$(QCC) -V$(QNX_VARIANT)" BUILD=build/qnx LDLIBS=

build/qnx/qnx-smoke: examples/qnx-smoke.c | build/qnx
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDLIBS) -o $@

qnx-test-build:
	$(MAKE) build/qnx/test-timing build/qnx/test-sleep build/qnx/fixture-wakecheck CC="$(QCC) -V$(QNX_VARIANT)" BUILD=build/qnx LDLIBS=

clean:
	rm -rf build
