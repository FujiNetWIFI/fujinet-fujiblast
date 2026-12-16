EXEC_SUFFIX = .tap
LIBRARY = $(R2R_PD)/$(PRODUCT_BASE).$(PLATFORM).lib

MWD := $(realpath $(dir $(lastword $(MAKEFILE_LIST)))..)
include $(MWD)/common.mk
include $(MWD)/toolchains/z88dk.mk

# A program is a tape. (5 Card Stud's has appmake write it, -create-app: a
# BASIC loader and the code at 32768. FujiBlast's has FAR sections at 1000h,
# which appmake takes for overlaps: the top Makefile's zxspectrum/r2r-post
# writes the tape, tools/zx/mktap.py.)
ZXSPECTRUM_FLAGS = +zx
CFLAGS += $(ZXSPECTRUM_FLAGS)
LDFLAGS += $(ZXSPECTRUM_FLAGS)

# The binary may not be the .tap: the tape is made from it.
define link-bin
  $(LD) $(LDFLAGS) $2 $(LIBS) -o $(1:.tap=.bin)
endef

r2r:: $(BUILD_EXEC) $(BUILD_LIB) $(R2R_EXTRA_DEPS)
	make -f $(PLATFORM_MK) $(PLATFORM)/r2r-post
