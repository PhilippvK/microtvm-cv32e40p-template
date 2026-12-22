.DEFAULT_GOAL := firmware.bin
CRT := crt/src/runtime/crt
RUNTIME := $(foreach lib,common memory aot_executor aot_executor_module microtvm_rpc_common microtvm_rpc_server,$(wildcard $(CRT)/$(lib)/*.c $(CRT)/$(lib)/*.cc))
MODEL := $(wildcard model/codegen/host/src/*.c model/codegen/host/src/*.cc)
MODEL_OBJS := $(wildcard model/codegen/host/lib/*.o)
ifeq ($(strip $(MODEL) $(MODEL_OBJS)),)
$(error Expected C sources or LLVM objects in model/codegen/host)
endif
ifneq ($(wildcard model/executor-config/graph/*.graph),)
RUNTIME += $(wildcard $(CRT)/graph_executor/*.c $(CRT)/graph_executor_module/*.c)
CPPFLAGS += -DCV32_GRAPH_EXECUTOR
endif
SOURCES := $(RUNTIME) $(MODEL) platform.c corev_update.c start.S
OBJECTS := $(addsuffix .o,$(SOURCES)) $(MODEL_OBJS)
ARCH := -march=rv32im -mabi=ilp32
CPPFLAGS += -I. -Icrt/include -Imodel/codegen/host/include
$(filter model/%,$(OBJECTS)): CPPFLAGS += -include corev.h
FLAGS := -I. -Icrt/include -Imodel/codegen/host/include
$(filter model/%,$(OBJECTS)): CPPFLAGS += -include corev.h
FLAGS := -MMD -MP $(ARCH) -Os -g -mno-relax -msmall-data-limit=0 -ffunction-sections -fdata-sections -fwrapv
GCC_PREFIX ?= riscv32-unknown-elf-
COREV_PREFIX ?= riscv32-corev-elf-
firmware.bin: firmware.elf
	$(GCC_PREFIX)objcopy -O binary $< $@
toolbin/ld:
	mkdir -p toolbin
	ln -sf "$$(command -v $(COREV_PREFIX)ld)" $@
firmware.elf: $(OBJECTS) kernels.o firmware.ld toolbin/ld
	$(GCC_PREFIX)g++ -B$(CURDIR)/toolbin/ $(ARCH) -nostartfiles -specs=nano.specs -specs=nosys.specs -Wl,--no-relax,--gc-sections,-T,firmware.ld,--defsym=__stack_top=0x400000 $(OBJECTS) kernels.o -lm -o $@
%.c.o: %.c
	$(GCC_PREFIX)gcc $(CPPFLAGS) $(FLAGS) -std=gnu11 -Wno-error=incompatible-pointer-types -c $< -o $@
%.cc.o: %.cc
	$(GCC_PREFIX)g++ $(CPPFLAGS) $(FLAGS) -std=gnu++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics -c $< -o $@
%.S.o: %.S
	$(GCC_PREFIX)gcc $(FLAGS) -c $< -o $@
kernels.o: kernels.S
	$(GCC_PREFIX)gcc -E -P -x assembler-with-cpp $< -o kernels.s
	$(COREV_PREFIX)as -march=rv32im_xcvhwlp_xcvmem_xcvsimd -mabi=ilp32 kernels.s -o $@

-include $(OBJECTS:.o=.d)
