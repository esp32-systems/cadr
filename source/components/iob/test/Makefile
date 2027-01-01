# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Test of iob alone, on the PC : "make test"
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
BUILD = ../../../../build/test

test: $(BUILD)/iobtest
	$(BUILD)/iobtest

$(BUILD)/iobtest: iobtest.c ../src/iob.c ../include/iob_module.h
	mkdir -p $(BUILD)
	$(CC) -O2 -Wall -Werror -DRUNTIME -fsanitize=address,undefined -I../include -I../../../shared/systems/common/include -o $@ iobtest.c ../src/iob.c

.PHONY: test
