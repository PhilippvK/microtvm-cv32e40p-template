# CV32E40P Verilator microTVM template

Run TVM's standalone CRT RPC server on OpenHW CV32E40P v1.8.3 RTL with CORE-V instructions enabled. Each microTVM session loads its own firmware into a fresh simulator process and communicates over pipes.

## Build the simulator

Install Verilator, GNU Make and a C++ compiler on the worker. From the root of this template checkout, point the build at the RTL sources and run the simulator build once.

```bash
git clone --branch cv32e40p_v1.8.3 --depth 1 https://github.com/openhwgroup/cv32e40p.git build/rtl
export CV32E40P_DIR="$PWD/build/rtl"
./build-sim.sh
```

## Generate and run firmware

Use a microTVM-enabled TVM installation and its matching standalone CRT. Set the cross-tool prefixes on the worker. Firmware builds require RV32IM/ILP32 GCC and G++ with newlib, nano.specs and nosys.specs, plus the CORE-V GNU assembler and linker with hardware-loop relocation support.

```bash
export CV32_GCC_PREFIX=/path/to/bin/riscv32-unknown-elf-
export COREV_PREFIX=/path/to/bin/riscv32-corev-elf-
```

Pass the `template_project` directory to the microTVM Project API. Given a compiled CRT system library named `module`, the following Python code opens a session from the checkout root.

```python
from pathlib import Path
from tvm import micro

project = micro.generate_project(Path("template_project").resolve(), module, Path("build/device"), {})
project.build()
project.flash()
with micro.Session(project.transport()) as session:
    system_lib = session.get_system_lib()
```

The simulator defaults to `build/obj/Vcv32e40p_top` in this checkout. Use `CV32_SIMULATOR` for another executable. The Project API also accepts `gcc_prefix`, `corev_prefix` and `simulator` options. Worker processes can share the simulator executable and use separate generated project directories. The RPC firmware uses 4 MiB of simulated RAM and reports target cycles at a nominal 100 MHz.

### Generated model compiler

Project generation accepts `model_opt` (`0`, `1`, `2`, `3`, `s`, or `z`, subject to compiler support).
The default is GCC with `-Os`. To compile generated C sources using Clang,
set `model_clang` to its executable path. Select `model_isa=rv32im`,
`model_isa=xcorev_nosimd` or `model_isa=xcorev` and `model_selector=dag` or
`model_selector=gisel`. Both Seal5 configurations enable xcorevalu, xcorevmac,
xcorevbitmanip, xcorevmem and xcorevbi. Only `xcorev` adds xcorevsimd.
For a Seal5 Clang build, `model_custom_unroll=true` passes the target feature
`+no-default-unroll` to the generated model sources. The default leaves
Clang's unroll policy unchanged. For precompiled LLVM objects, set target
features in TVM and omit the model compiler options.
Clang uses the GCC sysroot and enables unaligned scalar accesses. GlobalISel
permits fallback with a warning. The CRT and harness still use RV32IM GCC
with `-Os`. The GCC and CORE-V binutils prefixes are required in all cases.
Use identical options for candidate projects and the final firmware build.
The generated project stores options in `settings.json` and captures the
default non-verbose make output in `build.log`.

### LLVM objects and graph execution

MLF archives can contain RV32IM/ILP32 objects in `codegen/host/lib`.
For these projects, configure the compiler and target features in TVM
and omit the C model compiler options. The template links the supplied
objects with the same bare-metal runtime used for C projects. Graph
packages include the CRT Graph executor for remote execution, with a
32 KiB RPC packet limit. Use linked parameters to avoid transferring
large weight tensors over the simulator transport.

Set `CV32_RPC_TIMEOUT_SEC` to extend the established RPC session timeout for
long simulator benchmarks. The default is 120 seconds.
