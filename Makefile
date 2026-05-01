YOSYS     ?= yosys
RTL_DIR   := rtl
TOP       := SpiPeripheral
SIM_DIR   := sim
SYNTH_DIR := synth

MODES             := 0 1 2 3
SCHEMATIC_TARGETS := $(foreach m,$(MODES),$(SYNTH_DIR)/$(TOP)_mode$(m).svg)
JSON_TARGETS      := $(foreach m,$(MODES),$(SYNTH_DIR)/$(TOP)_mode$(m).json)

.PHONY: all sim synth schematic clean

all: sim schematic

sim:
	$(MAKE) -C $(SIM_DIR) run

# RTL-level schematics for all 4 modes (proc+opt, colored wires)
schematic: $(SCHEMATIC_TARGETS)

$(SYNTH_DIR)/$(TOP)_mode%.svg: $(RTL_DIR)/$(TOP).sv
	mkdir -p $(SYNTH_DIR)
	$(YOSYS) -p "read_verilog -sv $<; \
	             chparam -set SPI_MODE $*; \
	             hierarchy -check -top $(TOP); \
	             proc; opt; \
	             show -colors 2 -format svg -prefix $(SYNTH_DIR)/$(TOP)_mode$*"

# Full synthesis to generic cells for all 4 modes
synth: $(JSON_TARGETS)

$(SYNTH_DIR)/$(TOP)_mode%.json: $(RTL_DIR)/$(TOP).sv
	mkdir -p $(SYNTH_DIR)
	$(YOSYS) -p "read_verilog -sv $<; \
	             chparam -set SPI_MODE $*; \
	             synth -top $(TOP); \
	             write_json $@"

clean:
	$(MAKE) -C $(SIM_DIR) clean
	rm -rf $(SYNTH_DIR)
