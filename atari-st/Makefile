CC = m68k-atari-mintelf-gcc
TEST_CC ?= gcc
CFLAGS = -O2 -g -Wall -Wextra -std=c99
LDFLAGS =
LDLIBS = -lgem
TARGET = ../out/artifacts/ballered.prg
TEST_TARGET = ../out/test-artifacts/castle_data_test
VALIDATOR_TEST_TARGET = ../out/test-artifacts/castle_validator_test
CFLAGS += -Isrc -Isrc/io -Isrc/ui -Isrc/util
SOURCES = src/main.c src/io/file_open.c src/io/castle_data.c src/ui/menu.c src/ui/about_dialog.c src/ui/app_resources.c src/ui/document_window.c src/ui/castle_validator.c src/ui/app_alerts.c src/ui/toolbar.c src/ui/property_palette.c src/ui/util/ui_utils.c src/util/app_logger.c
HEADERS = src/BALLERED.h src/io/file_open.h src/io/castle_data.h src/ui/menu.h src/ui/about_dialog.h src/ui/app_resources.h src/ui/document_window.h src/ui/castle_validator.h src/ui/app_alerts.h src/ui/toolbar.h src/ui/property_palette.h src/ui/util/ui_utils.h src/util/app_logger.h
RESOURCE = src/BALLERED.RSC
RESOURCE_TARGET = $(dir $(TARGET))BALLERED.RSC

.PHONY: all clean test

all: $(TARGET) $(RESOURCE_TARGET)

test: $(TEST_TARGET) $(VALIDATOR_TEST_TARGET)
	$(VALIDATOR_TEST_TARGET)
	$(TEST_TARGET) ../../Ballerburg/src/BALLER_ORG.DAT

$(TEST_TARGET): tests/castle_data_test.c src/io/castle_data.c src/io/castle_data.h
	mkdir -p $(dir $@)
	$(TEST_CC) -O2 -g -Wall -Wextra -Werror -std=c99 -Isrc/io -o $@ tests/castle_data_test.c src/io/castle_data.c

$(VALIDATOR_TEST_TARGET): tests/castle_validator_test.c src/ui/castle_validator.c src/ui/castle_validator.h src/io/castle_data.c src/io/castle_data.h src/BALLERED.h
	mkdir -p $(dir $@)
	$(TEST_CC) -O2 -g -Wall -Wextra -Werror -std=c99 -Isrc -Isrc/io -Isrc/ui -o $@ tests/castle_validator_test.c src/ui/castle_validator.c src/io/castle_data.c

$(TARGET): $(SOURCES) $(HEADERS)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SOURCES) $(LDLIBS)

$(RESOURCE_TARGET): $(RESOURCE)
	mkdir -p $(dir $@)
	cp $(RESOURCE) $(RESOURCE_TARGET)

clean:
	rm -f $(TARGET) $(RESOURCE_TARGET) $(TEST_TARGET) $(VALIDATOR_TEST_TARGET)
