#
#       The processor's tests, on the PC. "make -j" runs them all at once.
#
#       MCR is where ucadr.mcr and promh.mcr are : scripts/getroms.py puts them there.
#
MCR = ../../../../build/roms/cadr
BUILD = ../../../../build/test
CFLAGS = -O2 -Wall -Werror -DRUNTIME -I../include -I../../cadr/include -I../../../shared/systems/common/include -I../../../shared/systems/sound/include -I../../trident/include -I../../tv/include -I../../iob/include -I../../chaos/include
SOURCES = $(wildcard ../src/*.c)
MACHINE = ../../cadr/src/cadr_machine.c ../../trident/src/trident.c ../../tv/src/tv.c ../../iob/src/iob.c
HEADERS = $(wildcard ../include/*.h *.h ../../cadr/include/*.h ../../t*/include/*.h ../../iob/include/*.h ../../chaos/include/*.h)
SEEDS = 1 2 3 4
MILLIONS = 25

test: ucputest $(addprefix compare,$(SEEDS)) sanitised

ucputest: $(BUILD)/ucputest
	$(BUILD)/ucputest $(MCR)/ucadr.mcr $(MCR)/promh.mcr

$(addprefix compare,$(SEEDS)): compare%: $(BUILD)/comparetest
	$(BUILD)/comparetest $(MILLIONS) $* $(MCR)/ucadr.mcr

sanitised: $(BUILD)/comparesan
	$(BUILD)/comparesan 5 99 $(MCR)/ucadr.mcr

$(BUILD)/ucputest: ucputest.c $(SOURCES) $(MACHINE) $(HEADERS)
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ ucputest.c $(SOURCES) $(MACHINE)

$(BUILD)/comparetest: comparetest.c reference.c $(SOURCES) $(HEADERS)
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ comparetest.c reference.c $(SOURCES)

$(BUILD)/comparesan: comparetest.c reference.c $(SOURCES) $(HEADERS)
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -DUC_BY_NUMBER -g -fsanitize=address,undefined -fno-sanitize-recover -o $@ comparetest.c reference.c $(SOURCES)

.PHONY: test ucputest sanitised $(addprefix compare,$(SEEDS))
