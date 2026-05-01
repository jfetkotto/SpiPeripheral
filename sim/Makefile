VERILATOR ?= verilator
RTL_DIR   := ../rtl
TOP       := SpiPeripheral
TB        := tb_SpiPeripheral.cpp

VFLAGS := --cc --exe --build --trace \
          -Wall -Wno-fatal -Wno-UNUSED -Wno-DECLFILENAME \
          --top-module $(TOP)

MODES        := 0 1 2 3
RUN_TARGETS  := $(addprefix run-mode,$(MODES))
BIN_TARGETS  := $(foreach m,$(MODES),obj_dir_mode$(m)/V$(TOP))

.PHONY: all run clean $(RUN_TARGETS)

all: run

run: $(RUN_TARGETS)

$(RUN_TARGETS): run-mode%: obj_dir_mode%/V$(TOP)
	@echo "--- Running mode $* ---"
	-./$<

$(BIN_TARGETS): obj_dir_mode%/V$(TOP): $(RTL_DIR)/$(TOP).sv $(TB)
	$(VERILATOR) $(VFLAGS) \
	    --Mdir obj_dir_mode$* \
	    -GSPI_MODE=$* \
	    -CFLAGS "-DSPI_MODE=$*" \
	    $(RTL_DIR)/$(TOP).sv $(TB)

clean:
	rm -rf obj_dir_mode* *.vcd
