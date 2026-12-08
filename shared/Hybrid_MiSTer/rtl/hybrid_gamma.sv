//============================================================================
//
//  The OSD's Gamma line (hybrid/README.md "Gamma"): a curve for each colour
//  channel of the core's picture, on its way from hybrid_host to video_mixer.
//
//  `curve` is the line's entry (status bits 112:110, the same in every core):
//  0 Off, 1..5 gamma 1.2, 1.4, 1.6, 1.8, 2.0 (brighter), 6 gamma 0.8
//  (darker), 7 the same as Off. out = 255 * (in / 255) ^ (1 / gamma), from
//  the table hybrid_gamma.hex that tools/make_gamma.py makes: black stays
//  black, white stays white, everything between brighter with a gamma above 1.
//  MiSTer's own gamma (video_mixer's gamma_bus, the MiSTer menu) is untouched
//  and applies on top of this.
//
//  Everything the core shows goes through it: the game's frames, the FPS
//  counter the library draws into them, the purple screen, its messages and
//  the overlay. Main_MiSTer's OSD menu is drawn later, by the framework's
//  sys/ (osd.sv), and is never changed by it.
//
//  Two clocks of latency at every curve (Off as well, so switching moves
//  nothing): the M10K's address register, then its output register. The
//  syncs and blanks go through two registers as well, so the picture and its
//  timing stay together; ce_pix is not delayed: every signal is late by the
//  same two clk_vid cycles, which video_mixer cannot tell from a picture that
//  started two cycles later. Costs 4 M10K blocks (two copies of the 2048 x 8
//  table, each read at two addresses: R and G from one, B from the other)
//  and some 40 registers.
//
//  `curve` comes from the OSD's status (clk_sys) and is taken into clk_vid
//  through two registers; it holds still for seconds at a time, and a curve
//  that changes in the middle of a pixel only spoils that pixel.
//
//  This program is free software; you can redistribute it and/or modify it
//  under the terms of the GNU General Public License as published by the Free
//  Software Foundation; either version 2 of the License, or (at your option)
//  any later version.
//
//  This project was developed with the assistance of AI.
//
//============================================================================

module hybrid_gamma #(
	// relative to the Quartus project (core/), as hybrid_host's tables
	parameter LUT = "../hybrid/rtl/hybrid_gamma.hex"
)(
	input            clk,
	input      [2:0] curve,

	input      [7:0] r_in,
	input      [7:0] g_in,
	input      [7:0] b_in,
	input            hs_in,
	input            vs_in,
	input            hb_in,
	input            vb_in,

	output reg [7:0] r_out,
	output reg [7:0] g_out,
	output reg [7:0] b_out,
	output reg       hs_out,
	output reg       vs_out,
	output reg       hb_out,
	output reg       vb_out
);

reg  [2:0] curve_s1, curve_s2;
always @(posedge clk) {curve_s2, curve_s1} <= {curve_s1, curve};

// two copies of the same table: a dual-port ROM each (R and G, then B)
(* ramstyle = "M10K, no_rw_check" *) reg [7:0] lut_rg [0:2047];
(* ramstyle = "M10K, no_rw_check" *) reg [7:0] lut_b  [0:2047];
initial begin
	$readmemh(LUT, lut_rg);
	$readmemh(LUT, lut_b);
end

// stage 1: the M10K address registers
reg [10:0] a_r, a_g, a_b;
reg  [3:0] sync1, sync2;
always @(posedge clk) begin
	a_r   <= {curve_s2, r_in};
	a_g   <= {curve_s2, g_in};
	a_b   <= {curve_s2, b_in};
	sync1 <= {hs_in, vs_in, hb_in, vb_in};
end

// stage 2: the M10K output registers
always @(posedge clk) begin
	r_out <= lut_rg[a_r];
	g_out <= lut_rg[a_g];
	b_out <= lut_b[a_b];
	sync2 <= sync1;
end

always @(*) {hs_out, vs_out, hb_out, vb_out} = sync2;

endmodule
