// Sets the small-data base registers r13 and r2 (PowerPC EABI) over every initialized executable block, before
// auto-analysis, so that the decompiler resolves d(r13) and d(r2) to addresses instead of unaff_r13 / in_r2.
// The REL modules of a DOL + REL program share the DOL's bases: they are set on their blocks too.
//
// Headless usage: -preScript SetSmallDataBases.java <r13> <r2>   (hexadecimal, with or without 0x)
// The values come from tools/ghidra/analyze.py (boot code scan of tools/dol2elf.py, or [rea] sda of game.toml),
// the same ones tools/dol2elf.py gives Ghidra through its R_PPC_EMB_SDA21 relocations on the REA route.
//@category GameCube

import java.math.BigInteger;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.ProgramContext;
import ghidra.program.model.mem.MemoryBlock;

public class SetSmallDataBases extends GhidraScript {

	@Override
	public void run() throws Exception {
		String[] args = getScriptArgs();
		if (args.length != 2) {
			throw new IllegalArgumentException("SetSmallDataBases: <r13> <r2>");
		}
		BigInteger r13 = parse(args[0]);
		BigInteger r2 = parse(args[1]);
		ProgramContext ctx = currentProgram.getProgramContext();
		Register reg13 = currentProgram.getRegister("r13");
		Register reg2 = currentProgram.getRegister("r2");
		int blocks = 0;
		for (MemoryBlock b : currentProgram.getMemory().getBlocks()) {
			if (b.isInitialized() && b.isExecute()) {
				ctx.setValue(reg13, b.getStart(), b.getEnd(), r13);
				ctx.setValue(reg2, b.getStart(), b.getEnd(), r2);
				blocks++;
			}
		}
		if (blocks == 0) {
			throw new IllegalStateException("SetSmallDataBases: no initialized executable block");
		}
		println(String.format("REPORT SetSmallDataBases: r13=0x%08X r2=0x%08X on %d executable blocks",
			r13.longValue(), r2.longValue(), blocks));
	}

	private static BigInteger parse(String s) {
		String v = s.toLowerCase().startsWith("0x") ? s.substring(2) : s;
		BigInteger n = new BigInteger(v, 16);
		if (n.signum() < 0 || n.bitLength() > 32) {
			throw new IllegalArgumentException("SetSmallDataBases: not a 32-bit value: " + s);
		}
		return n;
	}
}
