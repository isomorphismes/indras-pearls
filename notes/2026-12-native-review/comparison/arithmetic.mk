# Additional host-only experiment. Use with -f Makefile -f arithmetic.mk arithmetic.
# The original checkout is read-only. The test source is produced in build/ only.
trials := $(addprefix build/trial-,000 001 100 101 010 011 110 111)
.PHONY: arithmetic $(trials)
arithmetic: replay
	test -x "$(NODE)"
	patch --batch --fuzz=0 -o build/experimental.c $(src)/original_kleinian.c < arithmetic.diff
	$(MAKE) -f Makefile -f arithmetic.mk $(trials)
	"$(NODE)" arithmetic.cjs > build/arithmetic.tsv
	cmp arithmetic.tsv build/arithmetic.tsv
	cat build/arithmetic.tsv

# Each flag changes one operation in the temporary C copy.
$(addprefix build/trial-,100 101 110 111): trial_flags += -DEXP_DIV=1
$(addprefix build/trial-,010 011 110 111): trial_flags += -DEXP_SQRT=1
$(addprefix build/trial-,001 011 101 111): trial_flags += -DEXP_CENTER=1
$(trials):
	$(ick) $(flags) $(trial_flags) build/experimental.c $(src)/original_android_raster.c $(src)/original_trace_controls.c probe.c $(link) -o $@
	$@ > $@.tsv
