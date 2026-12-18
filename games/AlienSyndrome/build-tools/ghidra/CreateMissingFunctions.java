// Creates functions Ghidra's auto-analysis missed in AS.ELF (Alien Syndrome, PS2).
// Most of the game's task procedures are only reached through pointer tables, so they are never
// found by following calls. This scans the code area for the usual MIPS prologue
// (addiu sp,sp,-N) outside any known function and makes a function there, then also makes
// functions at code pointers stored in the data area.
// Run headless:  analyzeHeadless <projects> AS_ghidra_mcp -process AS.ELF -noanalysis
//                -scriptPath <this folder> -postScript CreateMissingFunctions.java
//@category AlienSyndrome
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.listing.Listing;
import ghidra.program.model.mem.Memory;

public class CreateMissingFunctions extends GhidraScript {
    private static final long CODE_START = 0x100000L;
    private static final long CODE_END = 0x2d3000L;   // game data tables and strings start here
    private static final long DATA_END = 0x3cef00L;

    private boolean isPrologue(int w) {
        return (w & 0xFFFF8000) == 0x27BD8000;        // addiu sp,sp,-N
    }

    private boolean make(Address addr) throws Exception {
        Listing listing = currentProgram.getListing();
        FunctionManager fm = currentProgram.getFunctionManager();
        if (fm.getFunctionContaining(addr) != null) {
            return false;
        }
        if (listing.getDefinedDataContaining(addr) != null) {
            return false;
        }
        if (listing.getInstructionAt(addr) == null) {
            disassemble(addr);
        }
        if (listing.getInstructionAt(addr) == null) {
            return false;
        }
        Function f = createFunction(addr, null);
        return f != null;
    }

    @Override
    public void run() throws Exception {
        Memory mem = currentProgram.getMemory();
        int before = currentProgram.getFunctionManager().getFunctionCount();
        int byPrologue = 0;
        int byPointer = 0;
        for (long a = CODE_START; a < CODE_END; a += 4) {
            if (monitor.isCancelled()) {
                break;
            }
            Address addr = toAddr(a);
            int w;
            try {
                w = mem.getInt(addr);
            }
            catch (Exception e) {
                continue;
            }
            if (isPrologue(w) && make(addr)) {
                byPrologue++;
            }
        }
        // code pointers in the data area that point at a prologue
        for (long a = CODE_END; a < DATA_END; a += 4) {
            if (monitor.isCancelled()) {
                break;
            }
            int w;
            try {
                w = mem.getInt(toAddr(a));
            }
            catch (Exception e) {
                continue;
            }
            long t = w & 0xFFFFFFFFL;
            if (t < CODE_START || t >= CODE_END || (t & 3) != 0) {
                continue;
            }
            Address target = toAddr(t);
            int tw;
            try {
                tw = mem.getInt(target);
            }
            catch (Exception e) {
                continue;
            }
            if (isPrologue(tw) && make(target)) {
                byPointer++;
            }
        }
        analyzeChanges(currentProgram);
        int after = currentProgram.getFunctionManager().getFunctionCount();
        println("CreateMissingFunctions: by prologue " + byPrologue + ", by pointer " + byPointer +
            ", functions " + before + " -> " + after);
    }
}
