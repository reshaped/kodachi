out := build/$(RELEASE)
obj := $(out)/obj

programs := shc shcprm shctil shcfrt shcmdl shcgen shcpep shcasm
ifneq ($(RELEASE),r10)
programs += shcprep
endif
ifneq ($(filter r10 r26 r31 r32 r03 saturn sf3,$(RELEASE)),)
programs += asmsh lnk cnvs
endif

# R31, R32, R03 and Saturn ship R10's assembler and linker. R26 and SF3 ship R26's.
ifeq ($(RELEASE),saturn)
release := -DSHC_R26 -DSHC_SATURN
else ifeq ($(RELEASE),sf3)
release := -DSHC_R26 -DSHC_SF3
else
release := -DSHC_R$(patsubst r%,%,$(RELEASE))
endif
ifeq ($(filter r26 sf3,$(RELEASE)),)
flags_asmsh := -DSHC_R10
flags_lnk := -DSHC_R10
endif
flags_cnvs := -DSHC_R26

# The rNN, v4, saturn and sf3 directories hold release- or target-specific sources.
dirs := $(addprefix src/,$(programs))
specific := $(wildcard $(addsuffix /r[0-9][0-9]/*.c,$(dirs)) \
                       $(addsuffix /v4/*.c,$(dirs)) \
                       $(addsuffix /saturn/*.c,$(dirs)) \
                       $(addsuffix /sf3/*.c,$(dirs)))
sources := $(filter-out $(specific),$(wildcard $(addsuffix /*/*.c,$(dirs))))
ifneq ($(filter saturn sf3,$(RELEASE)),)
sources += $(wildcard $(addsuffix /v4/*.c,$(dirs)))
sources += $(wildcard $(addsuffix /$(RELEASE)/*.c,$(dirs)))
endif
ifneq ($(filter r10 r31 r32 r03 saturn,$(RELEASE)),)
sources += $(wildcard src/lnk/r10/*.c)
endif
# R10's SHCTIL and SHCASM omit the C++ demangler.
ifeq ($(RELEASE),r10)
sources := $(filter-out src/shctil/demangle/% src/shcasm/platform/demangle_%.c,$(sources))
sources += src/shcgen/r10/fmov_parts.c $(wildcard src/shcasm/r10/*.c)
endif
# R31 already has the stages and record formats in r32/.
ifneq ($(filter-out r10 r26 r28 saturn sf3,$(RELEASE)),)
sources += $(wildcard $(addsuffix /r32/*.c,$(dirs)))
endif
ifneq ($(filter-out r26 r28 saturn sf3,$(RELEASE)),)
sources += src/shcfrt/r10/bigint_sub.c src/shcpep/r10/fold_conditional_skip.c
endif
# R01 shares SHCPREP and SHCMDL sources with R03 but keeps R32's
# instruction format.
ifneq ($(filter r01 r03 r04 r08 r11 r13,$(RELEASE)),)
sources += $(wildcard src/shcprep/r03/*.c src/shcmdl/r03/*.c)
ifneq ($(RELEASE),r01)
sources += $(wildcard src/shcgen/r03/*.c src/shcasm/r03/*.c)
endif
endif

# Recheck the originals on every build. An unchanged import keeps its timestamp.
.PHONY: force
$(out)/.import: force
	$(PYTHON) tools/extract.py $(RELEASE) $(if $(SHC),"$(SHC)") $(out)

native_flags := -std=c17 -O2 $(warnings) -Wstrict-prototypes -Wold-style-definition
# Follow x86 MSVC for plain char, signed overflow and aliased record reads.
native_flags += -fsigned-char -fwrapv -fno-strict-aliasing
native_flags += -fno-common -ffunction-sections -fdata-sections -Isrc/common -I$(out)/include
ifeq ($(shell $(CC) --version | grep -ci clang),0)
# GCC can't infer some caller contracts, such as an empty list on entry.
native_flags += -Wno-maybe-uninitialized
native_flags += -Wno-array-parameter -Wno-overflow -Wno-type-limits -Wno-implicit-fallthrough
flags_asmsh := $(or $(flags_asmsh),$(release)) -Wno-format
# ASMSH fits the path into a 255-byte warning line and adds the terminator.
# CNVS uses a global cursor to read two digits from a parameter before returning.
$(obj)/asmsh/driver/finish.o: native_flags += -Wno-stringop-truncation
$(obj)/cnvs/srecord/srecord.o: native_flags += -Wno-dangling-pointer
endif
gc := -Xlinker $(if $(filter Darwin,$(shell uname -s)),-dead_strip,--gc-sections)
program = $(word 2,$(subst /, ,$<))
compile = $(CC) $(native_flags) $(or $(flags_$(program)),$(release)) -Isrc/$(program)/include \
          $(CPPFLAGS) $(CFLAGS) -MMD -MP -MT $@

objects := $(patsubst src/%.c,$(obj)/%.o,$(sources))
$(obj)/%.o: src/%.c $(out)/.import Makefile tools/native.mk
	@mkdir -p $(@D)
	@$(compile) -c $< -o $@
-include $(objects:.o=.d)

# Removing a source drops its object from the prerequisites. Compare with
# the last successful link so the program and its tests pick up removals.
-include $(wildcard $(obj)/*/link.mk)
define program_inputs
inputs_$(1) := $(filter $(obj)/$(1)/%,$(objects))
ifneq ($$(inputs_$(1)),$$(linked_$(1)))
inputs_$(1) += force
endif
$(out)/$(1): $$(inputs_$(1))
endef
$(foreach p,$(programs),$(eval $(call program_inputs,$(p))))

targets := $(addprefix $(out)/,$(programs))
all: $(targets)
$(targets):
	@echo "  LINK  $@"
	@$(CC) $(gc) $(LDFLAGS) $(filter %.o,$^) -o $@
	@echo 'linked_$(@F) := $(filter %.o,$^)' > $(obj)/$(@F)/link.mk

include tests/native.mk
