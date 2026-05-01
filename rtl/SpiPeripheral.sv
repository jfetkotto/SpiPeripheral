/*
*  SpiPeripheral
*
*  PICO == MOSI
*  POCI == MISO
*
*  Modes:
*    Mode | Clock Polarity | Clock Phase
*    0    |              0 |           0
*    1    |              0 |           1
*    2    |              1 |           0
*    3    |              1 |           1
*/

module SpiPeripheral
    #(parameter int unsigned SPI_MODE = 0
    )(input  logic i_arst
    , input  logic i_clk
    /* Peripheral interface */
    , input  logic i_txValid
    , input  logic [7:0] i_txData
    , output logic o_rxValid
    , output logic [7:0] o_rxData
    /* SPI interface */
    , input  logic i_spiClk
    , input  logic i_spiPico
    , input  logic i_spiCs_n
    , output logic o_spiPoci
    );

    logic cpol;
    logic cpha;
    logic spiClk;
    logic spiPociMux;
    logic rxDonePe;

    logic [2:0] rxCount_rg;
    logic [2:0] txCount_rg;
    logic [7:0] rxTempByte_rg;
    logic [7:0] rxByte_rg;
    logic [7:0] txByte_rg;
    logic rxDone_rg;
    logic rxDoneMeta_rg, rxDoneSync_rg;
    logic spiPoci_rg;
    logic preloadPoci_rg;

    // {{{ Mode adjust
    // cpol=0: clock idles at 0, leading edge rising
    // cpol=1: clock idles at 1, leading edge falling
    // cpha=0: rx captured on leading edge, tx changes on trailing edge
    // cpha=1: rx captured on trailing edge, tx changes on leading edge
    always_comb
        cpol = (SPI_MODE == 2) | (SPI_MODE == 3);

    always_comb
        cpha = (SPI_MODE == 1) | (SPI_MODE == 3);

    always_comb
        spiClk = i_spiClk ^ cpol ^ cpha;
    // }}} Mode adjust

    // {{{ Receive Rx byte in SPI clock domain
    // Rx bit counter
    always_ff @(posedge spiClk, posedge i_spiCs_n)
        if (i_spiCs_n) rxCount_rg <= '0;
        else rxCount_rg <= rxCount_rg + 3'b001;

    // Rx done
    always_ff @(posedge spiClk, posedge i_spiCs_n)
        if (i_spiCs_n) rxDone_rg <= 1'b0;
        else if (&rxCount_rg) rxDone_rg <= 1'b1;
        else if (rxCount_rg == 3'b010) rxDone_rg <= 1'b0;
        else rxDone_rg <= rxDone_rg;

    // Shift bits
    always_ff @(posedge spiClk)
        rxTempByte_rg <= {rxTempByte_rg[6:0], i_spiPico};

    always_ff @(posedge spiClk)
        if (&rxCount_rg) rxByte_rg <= {rxTempByte_rg[6:0], i_spiPico};
        else rxByte_rg <= rxByte_rg;
    // }}} Receive Rx byte in SPI clock domain

    // {{{ CDC from SPI to Core
    always_ff @(posedge i_clk, posedge i_arst)
        if (i_arst) rxDoneMeta_rg <= 1'b0;
        else rxDoneMeta_rg <= rxDone_rg;

    always_ff @(posedge i_clk, posedge i_arst)
        if (i_arst) rxDoneSync_rg <= 1'b0;
        else rxDoneSync_rg <= rxDoneMeta_rg;

    // Flag rx complete
    always_comb
        rxDonePe = rxDoneMeta_rg && !rxDoneSync_rg;

    always_ff @(posedge i_clk, posedge i_arst)
        if (i_arst) o_rxValid <= 1'b0;
        else o_rxValid <= rxDonePe;

    // Load Rx byte
    always_ff @(posedge i_clk, posedge i_arst)
        if (i_arst) o_rxData <= '0;
        else o_rxData <= rxDonePe ? rxByte_rg : o_rxData;
    // }}} CDC from SPI to Core

    // {{{ Transmit Tx byte
    always_ff @(negedge spiClk, posedge i_spiCs_n)
        if (i_spiCs_n) txCount_rg <= cpha ? 3'b111 : 3'b110;
        else txCount_rg <= txCount_rg - 3'b001;

    always_ff @(negedge spiClk, posedge i_spiCs_n)
        if (i_spiCs_n) spiPoci_rg <= txByte_rg[3'b111];
        else spiPoci_rg <= txByte_rg[txCount_rg];

    always_ff @(posedge i_clk, posedge i_arst)
        if (i_arst) txByte_rg <= '0;
        else txByte_rg <= i_txValid ? i_txData : txByte_rg;

    always_ff @(negedge spiClk, posedge i_spiCs_n)
        if (i_spiCs_n) preloadPoci_rg <= 1'b1;
        else preloadPoci_rg <= 1'b0;

    always_comb
        spiPociMux = preloadPoci_rg ? txByte_rg[7] : spiPoci_rg;

    always_comb
        o_spiPoci = i_spiCs_n ? 1'bZ : spiPociMux;
    // }}} Transmit Tx byte

endmodule
