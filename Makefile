PYTHON ?= python3

.DEFAULT_GOAL := all
.DELETE_ON_ERROR:
.PHONY: all test clean
releases := r10 r26 r28 r31 r32 r01 r03 r04 r08 r11 r13
profiles := saturn sf3
warnings := -Wall -Wextra -Werror -pedantic

# Preserve command-line order for "make -j clean all".
ifneq ($(filter clean,$(MAKECMDGOALS)),)
.NOTPARALLEL:
endif

build/kodachi: $(addprefix src/carve/,main.c carve.c sh4.c report.c carve.h sh4.h) Makefile
	@mkdir -p $(@D)
	$(CC) -std=c17 -O2 $(warnings) $(CPPFLAGS) $(CFLAGS) $(filter %.c,$^) $(LDFLAGS) -o $@

ifeq ($(RELEASE),)
all: build/kodachi

test: build/kodachi
	$(PYTHON) tests/carve/test_carve.py $<
	$(PYTHON) tests/test_extract.py
	$(PYTHON) tests/test_match.py
else ifeq ($(RELEASE),all)
# Each release's test already builds all. Run one loop even for "make all test".
goal := $(if $(filter test,$(MAKECMDGOALS)),test,all)
.PHONY: releases
all test: releases
releases:
ifeq ($(goal),test)
	$(MAKE) test RELEASE=
endif
	@set -e; for release in $(releases); do $(MAKE) $(goal) RELEASE=$$release; done
else ifeq ($(filter $(releases) $(profiles),$(firstword $(RELEASE))),$(RELEASE))
include tools/native.mk
else
$(error Unknown RELEASE '$(RELEASE)'. Choose $(releases) $(profiles) or all)
endif

clean:
	$(RM) -r build
