# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Test of chaos alone, on the PC : "make test"
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
BUILD = ../../../../build/test
SOURCES = $(wildcard ../src/*.c)

test: $(BUILD)/chaostest
	$(BUILD)/chaostest

$(BUILD)/chaostest: chaostest.c $(SOURCES) ../include/chaos_module.h ../include/chaos_module_local.h
	mkdir -p $(BUILD)
	$(CC) -O2 -Wall -Werror -DRUNTIME -DROOT='"$(abspath $(BUILD))/chaos-files"' -fsanitize=address,undefined -I../include -I../../../shared/systems/common/include -I../../../shared/systems/storage/include -o $@ chaostest.c $(SOURCES)

.PHONY: test
