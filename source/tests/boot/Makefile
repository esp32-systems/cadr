# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Lisp itself, in the PC's emulator : "make -j4 test". It needs scripts/getroms.py -disk
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
PARTS = lisp windows files boots bands repeat

test: $(PARTS)

$(PARTS):
	python3 boottest.py $@

.PHONY: test $(PARTS)
