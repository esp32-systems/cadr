# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Test of trident alone, on the PC : "make test"
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
BUILD = ../../../../build/test

test: $(BUILD)/tridenttest
	$(BUILD)/tridenttest

$(BUILD)/tridenttest: tridenttest.c ../src/trident.c ../include/trident_module.h
	mkdir -p $(BUILD)
	$(CC) -O2 -Wall -Werror -DRUNTIME -fsanitize=address,undefined -I../include -I../../../shared/systems/common/include -o $@ tridenttest.c ../src/trident.c

.PHONY: test
