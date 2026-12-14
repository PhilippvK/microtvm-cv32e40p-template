# CV32E40P Verilator microTVM target

The host-driven project runs TVM's CRT RPC server on CV32E40P v1.8.3 with the CORE-V extensions enabled. Each worker loads one compiled firmware image into a fresh simulator process and exchanges RPC frames over pipes. Workers share a prebuilt simulator executable and use private firmware build directories. The project implements the microTVM generate, build, flash and transport APIs. Flash loads the firmware on the next transport open.

## Run on the evaluation host

Run from the integration checkout. The environment file selects the existing TVM build, Python interpreter, RTL sources and CORE-V binutils. The CRT additionally needs a complete RV32IM/ILP32 GCC/G++ toolchain with newlib, nano.specs and nosys.specs.

```bash
cd /work/git/tvm_esp_tune/fau-tum-cfu-collab-integration
source benchmarks/cv32e40p/build/operators/env
export BASE_DIR="$PWD"
export CV32_GCC_PREFIX=/work/git/muriscv-nn3/Toolchain/rv32im/bin/riscv32-unknown-elf-
./benchmarks/cv32e40p/build-sim.sh

"$PYTHON" -m corev.corev_script \
  --model gemm_4x32x4_s8s8s32 --enable-corev --check --seed 42 \
  --num-trials-per-iter 2 --max-trials-per-task 2 --max-trials-global 2 \
  --micro-rpc-workers 1 -o outputs/corev-gemm-smoke
```

This command starts a temporary local tracker and worker. The output directory contains the standard MetaSchedule JSON database, tuning logs, model provenance and evaluation metrics. Each `--check` run compares the tuned AOT model with the untuned AOT model on the same input. A separate RTL test compares both tile sizes and unaligned rows against a NumPy INT32 dot product.

```bash
CV32_RTL_TEST=1 "$PYTHON" -m pytest -q tests/corev
```

For another host, set up this fork's Python and host TVM library with microTVM and its matching standalone CRT. Put `tvm/python` and `python/tvm` on PYTHONPATH. Set `CV32E40P_DIR` to the RTL checkout and `COREV_PREFIX` to the executable prefix for the matching CORE-V assembler and linker. Build the simulator once. Set `BASE_DIR` to the root of this checkout. The template finds the checkout's `benchmarks/cv32e40p/build/obj/Vcv32e40p_top` by default. `CV32_SIMULATOR` overrides its location. Direct Project API users can also pass `gcc_prefix`, `corev_prefix` and `simulator` as project options. [RTL setup](../benchmarks/cv32e40p/README.md)

## Tracker-based workers

On the tracker host, start a tracker if needed. On the worker, use the toolchain environment above and start TVM's host RPC server. These loopback examples also work across hosts when the tracker address and bind address are changed appropriately.

```bash
# Tracker terminal
"$PYTHON" -m tvm.exec.rpc_tracker --host 127.0.0.1 --port 9190

# Worker terminal
"$PYTHON" -m tvm.exec.rpc_server --host 127.0.0.1 --tracker 127.0.0.1:9190 --key cv32e40p
```

Add `--rpc-tracker 127.0.0.1:9190 --rpc-key cv32e40p` to the tuning command. Set `BASE_DIR2` on the tuning host to the checkout path as seen by the worker if it differs from `BASE_DIR`. The simulator and compiler paths are resolved on the worker. Multiple workers can register the same key. Set `--micro-rpc-workers` to the desired number of concurrent requests. To replay a saved database, pass `--skip-tuning --ms-db outputs/corev-gemm-smoke --check` with the original model and seed and a fresh output directory.

## Search options

Use `--enable-flex` for the shared FLEX expansion controller. The `corev_dot1` and `corev_dot4` chains start with fixed 16-element reduction tiles and then add explicit unroll choices. `--enable-no-intrin` includes the generic chain. The trial budget controls how many schedules MetaSchedule measures. A short run can sample just one tile size.

## Schedule and measurement scope

- The shared C-target backend supports ordinary schedules. `--enable-corev` (also `--enable-corev-dot-intrin`) adds one- and four-output signed INT8 reduction updates, both with K=16. Add `--enable-no-intrin` to search scalar alternatives explicitly. Compatible contiguous tiles call the existing `pihw1u2` and `staged4` kernels. The adapter adds each partial dot to its destination with INT32 wrapping. The schedule must match the logical tile. A physical transpose such as HWIO to OHWI still needs a layout decision. The hand-scheduled L9 layout experiment remains available separately.
- The RPC memory model uses 4 MiB of zero-initialized RAM, a 2 MiB page allocator arena and a 16 KiB stack reservation. The linker checks the static image against the stack reservation. The original standalone harness uses 256 KiB. Both use the same RTL and one-cycle memory responses. The C target uses the CV32E40P name as a tuning database key. Host LLVM feature queries may print an unrecognized-processor warning. The template compiles C/C++ at `-Os` and uses the CORE-V linker for hardware-loop relocations. The direct operator harness uses different compiler and invocation settings.
- The CRT reads a 64-bit simulated cycle counter and reports seconds at a nominal 100 MHz. Multiply recorded seconds by 100,000,000 to recover cycles. The timer brackets target execution through the CRT evaluator, including its call overhead. Firmware builds, simulator startup and host RPC transfers are outside the measured interval.

## RTL smoke results

The seeded 4×32×4 GEMM completed with both a temporary tracker and a separately registered worker on the evaluation host. The local two-trial MetaSchedule run selected the one-output update and measured 10,765 cycles for the complete tuned AOT model. The two-trial FLEX run measured 4,095 and 2,110 cycles for the one- and four-output **operator candidates**. Replaying its four-output winner in a fresh process measured **9,305 cycles for the complete model**, versus **13,545 cycles untuned**. All 16 outputs matched in each end-to-end comparison. These smoke runs exercise the compilation and execution paths with a small search budget.
