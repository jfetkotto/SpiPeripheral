// Verilator testbench for SpiPeripheral.
//
// Builds once per SPI_MODE (passed via -GSPI_MODE on the verilog side and
// -DSPI_MODE on the C++ side). For each mode it runs a sweep of MOSI/MISO
// patterns, drives a bit-banged SPI master against the DUT, and checks that
// the byte the master shifted in matches what the peripheral was asked to
// transmit, and that o_rxData latches what the master shifted out.

#include "VSpiPeripheral.h"
#include "verilated.h"
#include "verilated_vcd_c.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>

#ifndef SPI_MODE
#define SPI_MODE 0
#endif

static constexpr int CORE_HALF = 5;   // i_clk half period (time units)
static constexpr int SPI_HALF  = 50;  // i_spiClk half period (10x slower)

static vluint64_t sim_time = 0;
double sc_time_stamp() { return static_cast<double>(sim_time); }

static VSpiPeripheral* dut = nullptr;
static VerilatedVcdC*  tfp = nullptr;

static int errors = 0;
static int checks = 0;
static vluint64_t last_dump = static_cast<vluint64_t>(-1);

static void do_dump() {
    if (tfp && sim_time != last_dump) {
        tfp->dump(sim_time);
        last_dump = sim_time;
    }
}

static void settle() {
    dut->eval();
    do_dump();
}

// Advance simulation time, toggling i_clk at every CORE_HALF boundary.
// Other inputs (SPI signals) are expected to be set by the caller before
// calling advance(); changes mid-window are not modeled.
static void advance(uint64_t units) {
    uint64_t end = sim_time + units;
    while (sim_time < end) {
        uint64_t next = std::min<uint64_t>(
            end, ((sim_time / CORE_HALF) + 1) * CORE_HALF);
        sim_time = next;
        if (sim_time % CORE_HALF == 0) dut->i_clk ^= 1;
        dut->eval();
        do_dump();
    }
}

static void reset_dut() {
    dut->i_arst    = 1;
    dut->i_clk     = 0;
    dut->i_txValid = 0;
    dut->i_txData  = 0;
    dut->i_spiClk  = (SPI_MODE >> 1) & 1;  // idle = cpol
    dut->i_spiPico = 0;
    // SPI-domain regs are reset on posedge i_spiCs_n. Pulse CS low->high so
    // Verilator sees a real rising edge and brings preloadPoci_rg / txCount_rg
    // / etc. into their reset state before the first transaction.
    dut->i_spiCs_n = 0;
    settle();
    advance(50);
    dut->i_spiCs_n = 1;
    settle();
    advance(50);
    dut->i_arst = 0;
    settle();
    advance(50);
}

// Pulse i_txValid for one core clock cycle to load txByte_rg.
static void load_tx(uint8_t data) {
    dut->i_txData  = data;
    dut->i_txValid = 1;
    settle();
    advance(3 * CORE_HALF);
    dut->i_txValid = 0;
    settle();
    advance(2 * CORE_HALF);
}

// Drive one byte over SPI as a master, return the byte shifted in on POCI.
static uint8_t spi_xfer(uint8_t pico_byte) {
    const int cpol = (SPI_MODE >> 1) & 1;
    const int cpha =  SPI_MODE       & 1;
    uint8_t poci = 0;

    // Idle: clock at cpol, CS deasserted.
    dut->i_spiClk  = cpol;
    dut->i_spiCs_n = 1;
    settle();
    advance(SPI_HALF);

    // Assert CS. For CPHA=0 the first MOSI bit must be valid before the
    // first leading edge.
    dut->i_spiCs_n = 0;
    if (cpha == 0) dut->i_spiPico = (pico_byte >> 7) & 1;
    settle();
    advance(SPI_HALF);

    for (int i = 7; i >= 0; --i) {
        // Leading edge.
        dut->i_spiClk = !cpol;
        if (cpha == 1) dut->i_spiPico = (pico_byte >> i) & 1;
        settle();
        if (cpha == 0) poci |= (dut->o_spiPoci & 1) << i;
        advance(SPI_HALF);

        // Trailing edge.
        dut->i_spiClk = cpol;
        if (cpha == 0 && i > 0) dut->i_spiPico = (pico_byte >> (i - 1)) & 1;
        settle();
        if (cpha == 1) poci |= (dut->o_spiPoci & 1) << i;
        advance(SPI_HALF);
    }

    // Park clock, deassert CS, idle for a few SPI half-periods.
    dut->i_spiClk = cpol;
    settle();
    advance(SPI_HALF);

    dut->i_spiCs_n = 1;
    settle();
    advance(SPI_HALF * 2);

    return poci;
}

#define CHECK(cond, ...) do {                                              \
    ++checks;                                                              \
    if (!(cond)) {                                                         \
        ++errors;                                                          \
        std::printf("  FAIL @%lu: ", static_cast<unsigned long>(sim_time));\
        std::printf(__VA_ARGS__);                                          \
        std::printf("\n");                                                 \
    }                                                                      \
} while (0)

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    Verilated::traceEverOn(true);

    dut = new VSpiPeripheral;
    tfp = new VerilatedVcdC;
    dut->trace(tfp, 99);

    char vcd_path[64];
    std::snprintf(vcd_path, sizeof(vcd_path),
                  "tb_SpiPeripheral_mode%d.vcd", SPI_MODE);
    tfp->open(vcd_path);

    std::printf("=== SpiPeripheral testbench, MODE=%d ===\n", SPI_MODE);

    reset_dut();

    struct { uint8_t pico; uint8_t poci_tx; } cases[] = {
        {0x00, 0xFF},
        {0xFF, 0x00},
        {0xA5, 0x5A},
        {0x3C, 0xC3},
        {0x55, 0xAA},
        {0x01, 0x80},
        {0x80, 0x01},
        {0xDE, 0xAD},
        {0xBE, 0xEF},
    };

    for (auto& tc : cases) {
        load_tx(tc.poci_tx);
        uint8_t poci = spi_xfer(tc.pico);
        advance(20 * CORE_HALF);  // let CDC settle so o_rxData is updated
        CHECK(dut->o_rxData == tc.pico,
              "rx: expected 0x%02X, got 0x%02X (pico=0x%02X tx=0x%02X)",
              tc.pico, dut->o_rxData, tc.pico, tc.poci_tx);
        CHECK(poci == tc.poci_tx,
              "tx: expected 0x%02X on POCI, got 0x%02X (pico=0x%02X tx=0x%02X)",
              tc.poci_tx, poci, tc.pico, tc.poci_tx);
    }

    if (tfp) tfp->close();
    delete dut;
    delete tfp;

    std::printf("=== mode %d: %d/%d checks passed, %d errors ===\n",
                SPI_MODE, checks - errors, checks, errors);

    return errors ? 1 : 0;
}
