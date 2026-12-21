# Standalone host diagnostic for the archived ICK x86_64 stage on Debian 13.
# Run make with -C pointing at this directory and absolute APP and STAGE paths.
src := $(APP)/android/app/src/main/cpp
ick := $(STAGE)/bin/x86_64-linux-gnu-gcc
rt := /usr/lib/gcc/x86_64-linux-gnu/14
flags := -std=c17 -O2 -Wall -Wextra -Werror -pedantic -I$(src) -isystem /usr/include/x86_64-linux-gnu -isystem /usr/include
link := -fno-link-libatomic -B$(CURDIR)/build/crt/ -L$(rt) -L/usr/lib/x86_64-linux-gnu -lm
.PHONY: replay
replay:
	test "$(shell git -C "$(APP)" rev-parse HEAD)" = 733e76624887936e916a79fc6047ebe18ffcbd81
	sha256sum --check --strict inputs.sha256
	printf '%s  %s\n' 842566798b5632cb0222756570227655a30138b075e462e6056e3961dea959f3 "$(ick)" 05aa64adc13d636d62f52c68a66ad77c3102b23d4c3f0b3803711d054918f4ff "$(STAGE)/libexec/gcc/x86_64-linux-gnu/17.0.0/cc1" | sha256sum --check --strict
	sha256sum $(src)/original_kleinian.c $(src)/original_kleinian.h $(src)/original_android_raster.c $(src)/original_android_raster.h $(src)/original_trace_controls.c $(src)/original_trace_controls.h | cut -d' ' -f1 | cmp core.sha256 -
	mkdir -p build/crt
	ln -sf $(rt)/crtbegin.o $(rt)/crtend.o build/crt/
	$(ick) $(flags) $(src)/original_kleinian.c $(src)/original_android_raster.c $(src)/original_trace_controls.c probe.c $(link) -o build/probe
	build/probe > build/native.tsv
	cmp evidence/native.tsv build/native.tsv
