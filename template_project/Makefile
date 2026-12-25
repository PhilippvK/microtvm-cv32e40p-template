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
COMMON_FLAGS := -MMD -MP -g -mno-relax -msmall-data-limit=0 -ffunction-sections -fdata-sections -fwrapv
GCC_PREFIX ?= riscv32-unknown-elf-
COREV_PREFIX ?= riscv32-corev-elf-
FLAGS := $(COMMON_FLAGS) $(ARCH) -Os
CC := $(GCC_PREFIX)gcc
CXX := $(GCC_PREFIX)g++
MODEL_OPT ?= s
MODEL_ISA ?= rv32im
MODEL_FLAGS := $(COMMON_FLAGS) -O$(MODEL_OPT) -mabi=ilp32
ifeq ($(strip $(MODEL_CLANG)),)
MODEL_FLAGS += -march=rv32im
else
MODEL_MARCH := rv32im
COREV_SCALAR := _xcorevalu_xcorevmac_xcorevbitmanip_xcorevmem_xcorevbi
ifeq ($(MODEL_ISA),xcorev)
MODEL_MARCH := rv32im_xcorevsimd$(COREV_SCALAR)
else ifeq ($(MODEL_ISA),xcorev_nosimd)
MODEL_MARCH := rv32im$(COREV_SCALAR)
endif
MODEL_SYSROOT := $(shell $(GCC_PREFIX)gcc -print-sysroot)
MODEL_FLAGS += --target=riscv32-unknown-elf --sysroot=$(MODEL_SYSROOT) -isystem $(MODEL_SYSROOT)/include \
               -march=$(MODEL_MARCH) -mno-scalar-strict-align
ifeq ($(MODEL_SPEED_TUNING),true)
MODEL_FLAGS += -mllvm -riscv-cv32e40p-speed-tuning
endif
ifeq ($(MODEL_CUSTOM_UNROLL),true)
MODEL_FLAGS += -Xclang -target-feature -Xclang +no-default-unroll
endif
ifeq ($(MODEL_SELECTOR),gisel)
# LLVM 22 RegBankSelect can assign an RV32 GPR to an s64 DBG_VALUE.
# Keep source locations without emitting variable debug records for model code.
MODEL_FLAGS := $(filter-out -g,$(MODEL_FLAGS)) -gline-tables-only
MODEL_FLAGS += -mllvm -global-isel=1 -mllvm -global-isel-abort=2
else
MODEL_FLAGS += -mllvm -global-isel=0
endif
$(MODEL:=.o): CC := $(MODEL_CLANG)
$(MODEL:=.o): CXX := $(MODEL_CLANG) --driver-mode=g++
endif
$(MODEL:=.o): FLAGS := $(MODEL_FLAGS)

firmware.bin: firmware.elf
	$(GCC_PREFIX)objcopy -O binary $< $@
toolbin/ld:
	mkdir -p toolbin
	ln -sf "$$(command -v $(COREV_PREFIX)ld)" $@
firmware.elf: $(OBJECTS) kernels.o firmware.ld toolbin/ld
	$(GCC_PREFIX)g++ -B$(CURDIR)/toolbin/ $(ARCH) -nostartfiles -specs=nano.specs -specs=nosys.specs -Wl,--no-relax,--gc-sections,-T,firmware.ld,--defsym=__stack_top=0x400000 $(OBJECTS) kernels.o -lm -o $@
%.c.o: %.c
	$(CC) $(CPPFLAGS) $(FLAGS) -std=gnu11 -Wno-error=incompatible-pointer-types -c $< -o $@
%.cc.o: %.cc
	$(CXX) $(CPPFLAGS) $(FLAGS) -std=gnu++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics -c $< -o $@
%.S.o: %.S
	$(GCC_PREFIX)gcc $(FLAGS) -c $< -o $@
kernels.o: kernels.S
	$(GCC_PREFIX)gcc -E -P -x assembler-with-cpp $< -o kernels.s
	$(COREV_PREFIX)as -march=rv32im_xcvhwlp_xcvmem_xcvsimd -mabi=ilp32 kernels.s -o $@

-include $(OBJECTS:.o=.d)
