include ../../environment/system.make
APPNAME = cadr
#
#       The disk image is not kept in git (270 MB) : it is copied into the PC's storage from
#       the reference directory (documents/references.md). System 100 (AGPL v3) by default.
#
SOURCES = /aux/claude/cadr-sources/extract
STORAGE = $(ROOTDIR)runtime/storage
RUNDEPS = $(STORAGE)/disk-sys-100-0.img
RUNARGS = -disk disk-sys-100-0.img

$(STORAGE)/disk-sys-100-0.img: $(SOURCES)/disk-sys100/disk-sys-100-0.img
	mkdir -p $(STORAGE)
	cp $< $@

$(STORAGE)/disk-sys78.img: $(SOURCES)/disk-sys78/disk.img
	mkdir -p $(STORAGE)
	cp $< $@

include $(BUILDENVDIR)board.make
