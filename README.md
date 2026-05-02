# SpiPeripheral

SPI peripheral slave in SystemVerilog, supporting all four SPI modes.

## Repository layout

```
rtl/   SpiPeripheral.sv   — synthesizable RTL
sim/   tb_SpiPeripheral.cpp, Makefile — Verilator testbench
```

## Make targets

Run from the project root.

| Target | Description |
|---|---|
| `make` / `make all` | Build and run all simulations, then generate schematics |
| `make sim` | Compile and run the Verilator testbench for all four SPI modes |
| `make schematic` | Generate SVG schematics for all four modes (RTL-level, colored wires) |
| `make synth` | Synthesize all four modes to a generic cell netlist (JSON) |
| `make clean` | Remove all build artifacts (`sim/obj_dir_mode*`, `sim/*.vcd`, `synth/`) |

### Outputs

| Path | Description |
|---|---|
| `sim/tb_SpiPeripheral_mode<N>.vcd` | VCD waveform trace for mode N |
| `synth/SpiPeripheral_mode<N>.svg` | Schematic for mode N |
| `synth/SpiPeripheral_mode<N>.json` | Synthesized netlist for mode N |

### Dependencies

- [Verilator](https://verilator.org) — for simulation
- [Yosys](https://yosyshq.net/yosys/) — for synthesis and schematic generation
- [Graphviz](https://graphviz.org) (`dot`) — for rendering SVG schematics

## SPI modes

| Mode | CPOL | CPHA | Clock idle | Sample edge |
|---|---|---|---|---|
| 0 | 0 | 0 | Low | Rising |
| 1 | 0 | 1 | Low | Falling |
| 2 | 1 | 0 | High | Falling |
| 3 | 1 | 1 | High | Rising |

## Interface

| Port | Direction | Description |
|---|---|---|
| `i_clk` | in | Core clock |
| `i_arst` | in | Asynchronous reset (active high) |
| `i_txValid` | in | Pulse high for one core clock to load transmit data |
| `i_txData[7:0]` | in | Byte to transmit on POCI |
| `o_rxValid` | out | Pulses high for one core clock when a byte has been received |
| `o_rxData[7:0]` | out | Last received byte |
| `i_spiClk` | in | SPI clock from controller |
| `i_spiPico` | in | PICO — peripheral in, controller out |
| `i_spiCs_n` | in | Chip select (active low) |
| `o_spiPoci` | out | POCI — peripheral out, controller in (high-Z when CS deasserted) |
