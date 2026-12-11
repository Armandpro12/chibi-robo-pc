/* Ghidra analyzer: GameCube hardware registers as volatile memory in ELF programs. Generic: platform addresses only.
 *
 * Why: Ghidra's decompiler keeps every store to an address only when that address is volatile, which it learns from
 * the language (pspec) or from a volatile memory block (ghidra.program.model.pcode.MappedEntry.getMutabilityOfAddress,
 * Ghidra 12.1.4). Ghidra's ELF loader never marks a block volatile and an ELF has no way to ask for it (Base-src.zip
 * of Ghidra 12.1.4: no setVolatile in ghidra/app/util/opinion/Elf* nor ghidra/app/util/bin/format/elf). So, in a DOL
 * converted to an ELF (tools/dol2elf.py, the REA route), back-to-back writes to the write-gather pipe were dropped as
 * dead stores and hardware polling loops lost their reads. The GameCube loader extension creates these blocks volatile
 * (its SystemMemorySections); this analyzer gives ELF programs the same blocks: same names, addresses and sizes.
 *
 * Attribution: the block table below (names, addresses, sizes, descriptions) is taken from SystemMemorySections.java of
 * Ghidra GameCube Loader by Cuyler36 (https://github.com/Cuyler36/Ghidra-GameCube-Loader, release 1.3.1), licensed
 * under the Apache License, Version 2.0. Only that table is reused; the rest of this file is original.
 *
 * Runs at import (byte analyzer, format priority) on programs whose executable format is ELF and whose language is
 * PowerPC:BE:32:Gekko_Broadway. A range that already intersects a memory block is left alone (logged).
 */
package gchw;

import ghidra.app.services.AbstractAnalyzer;
import ghidra.app.services.AnalysisPriority;
import ghidra.app.services.AnalyzerType;
import ghidra.app.util.MemoryBlockUtils;
import ghidra.app.util.importer.MessageLog;
import ghidra.app.util.opinion.ElfLoader;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSetView;
import ghidra.program.model.listing.Program;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.util.Msg;
import ghidra.util.task.TaskMonitor;

public class GameCubeHardwareVolatileAnalyzer extends AbstractAnalyzer {

	static final String NAME = "GameCube Hardware Registers (volatile)";
	static final String LANGUAGE = "PowerPC:BE:32:Gekko_Broadway";

	/** Name, start, size, description: the hardware register blocks of the GameCube loader extension. */
	private static final Object[][] BLOCKS = {
		{ "CP", 0xCC000000L, 0x80L, "Command Processor Register" },
		{ "PE", 0xCC001000L, 0x100L, "Pixel Engine Register" },
		{ "VI", 0xCC002000L, 0x100L, "Video Interface Register" },
		{ "PI", 0xCC003000L, 0x100L, "Processor Interface Register" },
		{ "MI", 0xCC004000L, 0x80L, "Memory Interface Register" },
		{ "DSP", 0xCC005000L, 0x200L, "Digital Signal Processor Register" },
		{ "DI", 0xCC006000L, 0x40L, "DVD Interface Register" },
		{ "SI", 0xCC006400L, 0x100L, "Serial Interface Register" },
		{ "EXI", 0xCC006800L, 0x40L, "External Interface Register" },
		{ "AI", 0xCC006C00L, 0x40L, "Audio Interface Register" },
		{ "GXFIFO", 0xCC008000L, 0x8L, "Graphics FIFO Register" },
	};

	public GameCubeHardwareVolatileAnalyzer() {
		super(NAME, "Creates the GameCube hardware register blocks, volatile, in ELF programs of the " +
			"Gekko/Broadway language, so that the decompiler keeps every hardware read and write.",
			AnalyzerType.BYTE_ANALYZER);
		setPriority(AnalysisPriority.FORMAT_ANALYSIS);
		setDefaultEnablement(true);
	}

	@Override
	public boolean canAnalyze(Program program) {
		return LANGUAGE.equals(program.getLanguageID().getIdAsString()) &&
			ElfLoader.ELF_NAME.equals(program.getExecutableFormat());
	}

	@Override
	public boolean getDefaultEnablement(Program program) {
		return canAnalyze(program);
	}

	@Override
	public boolean added(Program program, AddressSetView set, TaskMonitor monitor, MessageLog log) {
		Memory memory = program.getMemory();
		int created = 0;
		for (Object[] b : BLOCKS) {
			String name = (String) b[0];
			long start = (Long) b[1], size = (Long) b[2];
			Address first = program.getAddressFactory().getDefaultAddressSpace().getAddress(start);
			if (memory.intersects(first, first.add(size - 1))) {
				log.appendMsg(NAME + ": " + name + " already mapped, left as is");
				continue;
			}
			MemoryBlock block = MemoryBlockUtils.createUninitializedBlock(program, false, name, first, size,
				(String) b[3], null, true, true, false, log);
			if (block == null) {
				log.appendMsg(NAME + ": cannot create " + name);
				continue;
			}
			block.setVolatile(true);
			created++;
		}
		Msg.info(this, NAME + ": " + created + " volatile blocks created");
		return created > 0;
	}
}
