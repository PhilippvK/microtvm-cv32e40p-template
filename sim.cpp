#include "Vcv32e40p_top.h"
#include <cstdint>
#include <fstream>
#include <string>
#include <iostream>
#include <vector>

// Both OBI ports grant immediately and return one response on the following cycle.
int main(int argc, char **argv) {
    const bool rpc = argc == 3 && std::string(argv[2]) == "--rpc";
    if (argc != 2 && !rpc) return 2;
    std::vector<uint32_t> ram(rpc ? 1024 * 1024 : 65536);
    std::ifstream image(argv[1], std::ios::binary | std::ios::ate);
    if (!image || image.tellg() <= 0 || size_t(image.tellg()) > ram.size()*4-0x1000) return 2;
    const auto size = image.tellg();
    image.seekg(0);
    if (!image.read(reinterpret_cast<char*>(ram.data()) + 0x1000, size)) return 2;
    VerilatedContext context;
    context.threads(1);
    Vcv32e40p_top core(&context);
    core.boot_addr_i = 0x1000;
    core.mtvec_addr_i = core.dm_exception_addr_i = core.dm_halt_addr_i = 0;
    core.irq_i = core.debug_req_i = core.hart_id_i = core.scan_cg_en_i = 0;
    core.fetch_enable_i = core.pulp_clock_en_i = 1;
    core.instr_gnt_i = core.data_gnt_i = 1;
    core.instr_rvalid_i = core.data_rvalid_i = 0;
    for (uint64_t cycle = 0; rpc || cycle < 200000000; ++cycle) {
        core.rst_ni = cycle >= 5;
        core.clk_i = 0;
        core.eval();
        bool ireq = core.instr_req_o && core.rst_ni;
        bool dreq = core.data_req_o && core.rst_ni;
        unsigned ia = core.instr_addr_o, da = core.data_addr_o;
        uint32_t ir = 0, dr = 0;
        if (ireq) {
            if (ia < 0x1000 || ia/4 >= ram.size()) {
                std::cerr << "Trap or invalid fetch at " << std::hex << ia << '\n';
                return 1;
            }
            ir = ram[ia/4];
        }
        if (dreq) {
            if (!core.data_we_o && da == 0x10000008) {
                dr = cycle;
            } else if (rpc && !core.data_we_o && da == 0x10000010) {
                dr = cycle >> 32;
            } else if (rpc && !core.data_we_o && da == 0x1000000c) {
                int byte = std::cin.get();
                if (byte == EOF) return 0;
                dr = static_cast<unsigned>(byte);
            } else if (core.data_we_o && da == 0x10000000) {
                std::cout.put(char(core.data_wdata_o));
                if (rpc) std::cout.flush();
            } else if (core.data_we_o && da == 0x10000004) {
                return core.data_wdata_o != 0;
            } else if (da/4 < ram.size()) {
                dr = ram[da/4];
                if (core.data_we_o) {
                    for (int b = 0; b < 4; ++b) {
                        uint32_t mask = 255u << (8*b);
                        if (core.data_be_o & (1u << b))
                            ram[da/4] = (ram[da/4] & ~mask) | (core.data_wdata_o & mask);
                    }
                }
            } else {
                std::cerr << "Invalid data access " << std::hex << da << '\n';
                return 1;
            }
        }
        core.clk_i = 1;
        core.eval();
        core.instr_rvalid_i = ireq;
        core.instr_rdata_i = ir;
        core.data_rvalid_i = dreq;
        core.data_rdata_i = dr;
    }
    std::cerr << "Simulation timed out\n";
    return 1;
}
