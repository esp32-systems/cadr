# The processor core's tests, on the PC (from source/library/ucpu/test).
SYS = /aux/claude/cadr-sources/extract/sys-100/sys/ubin
CC = gcc
CFLAGS = -O2 -Wall -DRUNTIME -I../include -I../../common/include

test: ucputest
	./ucputest $(SYS)/ucadr.mcr $(SYS)/promh.mcr

ucputest: ucputest.c ../src/*.c ../include/*.h
	$(CC) $(CFLAGS) -o $@ ucputest.c ../src/*.c

clean:
	rm -f ucputest
