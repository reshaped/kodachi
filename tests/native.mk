t := $(out)/tests
stages := shcfrt shcmdl shcgen shcpep
units := $(foreach p,$(stages),$(p)/$(p)_test)
ifneq ($(filter r31 r32 r01 r03,$(RELEASE)),)
units += shc/r32_driver shc/r32_prm
endif
ifneq ($(filter r31 r32,$(RELEASE)),)
units += shc/r32_stages
endif
ifneq ($(filter r26 r31 r32 r03 r08 saturn sf3,$(RELEASE)),)
units += shctil/response_argv
endif
ifneq ($(filter r26 r28 r31 r32 r03 r08 saturn sf3,$(RELEASE)),)
units += shctil/demangle
endif
ifneq ($(filter r31 r32 r03,$(RELEASE)),)
units += shctil/r32_exit shctil/r32_platform shctil/r32_roundtrip
endif
ifeq ($(RELEASE),r26)
units += shcprm/shcprm_text_test shcprep/shcprep_test
compile_only := $(wildcard src/common/*.c)
endif
ifneq ($(filter cnvs,$(programs)),)
units += cnvs/cnvs_test lnk/mangle_test
endif
ifeq ($(RELEASE),r10)
# Compile the alternate Windows implementations too.
compile_only := $(filter-out $(sources),$(wildcard src/*/r10/*.c))
endif

units := $(addprefix $(t)/,$(units))
checks := $(patsubst src/%.c,$(obj)/%.o,$(compile_only))
test: all $(units) $(checks) build/kodachi
	@echo "  TEST  $(out)"
	@$(PYTHON) tests/native.py $(out) $(units)
	@$(PYTHON) tests/driver.py $(out)/shc build/kodachi

$(units): $(t)/%: tests/%.c Makefile tools/native.mk tests/native.mk $(out)/.import
	@mkdir -p $(@D)
	@$(compile) -UNDEBUG -MF $@.d $< $(filter %.o,$^) $(gc) $(LDFLAGS) -o $@

# Reuse the stage objects. Only the CRT bridge needs a second build without main.
$(t)/%.o: src/%.c Makefile tools/native.mk tests/native.mk $(out)/.import
	@mkdir -p $(@D)
	@$(compile) -DSHCFRT_TEST -DSHCMDL_TEST -DSHCGEN_TEST -DSHCPEP_TEST -c $< -o $@
stage_objects = $(patsubst $(obj)/%_crt_bridge.o,$(t)/%_crt_bridge.o,$(inputs_$(1)))
$(foreach p,$(stages),$(eval $(t)/$(p)/$(p)_test: $(call stage_objects,$(p))))

$(t)/shc/r32_driver: $(addprefix $(obj)/shc/,io/temp_io.o r32/msg_report.o r32/temp_cleanup.o)
$(t)/shc/r32_prm: $(obj)/shc/request/cmn_reader.o
$(t)/shc/r32_stages: $(addprefix $(obj)/shc/,stage/stage_dispatch.o driver/driver_main.o standalone/shc_data.o)
$(t)/shctil/response_argv: $(obj)/shctil/platform/files.o
$(t)/shctil/demangle: $(filter force $(obj)/shctil/demangle/% $(obj)/shctil/r32/decimal.o,$(inputs_shctil)) \
                       $(obj)/shctil/standalone/shctil_data.o
$(t)/shctil/r32_exit: $(addprefix $(obj)/shctil/,diag/stats_trailer.o driver/trailer_main.o standalone/shctil_data.o)
$(t)/shctil/r32_platform: $(addprefix $(obj)/shctil/,platform/title.o platform/temp_files.o standalone/shctil_data.o)
$(t)/shctil/r32_roundtrip: $(addprefix $(obj)/shctil/,platform/cmn_reader.o platform/cmn_writer.o r32/decimal.o r32/finalize.o)
$(t)/shcprm/shcprm_text_test: $(obj)/shcprm/standalone/shcprm_crt_bridge.o
$(t)/shcprep/shcprep_test: $(addprefix $(obj)/shcprep/,lexer/characters.o platform/memory.o expr/bigint.o expr/float_convert.o)
$(t)/cnvs/cnvs_test: $(filter-out %/native/main.o,$(inputs_cnvs))
$(t)/lnk/mangle_test: $(filter-out %/native/main.o,$(inputs_lnk))

-include $(units:=.d) $(checks:.o=.d) $(wildcard $(t)/*/standalone/*.d)
