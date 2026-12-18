// Writes the decompiled C of every function to <outdir>/<address>.c and an index functions.tsv
// (address, size in bytes, name, number of callers), so the code can be searched with ordinary tools.
// Run headless:  analyzeHeadless <projects> AS_ghidra_mcp -process AS.ELF -noanalysis -readOnly
//                -scriptPath <this folder> -postScript ExportDecompile.java <outdir>
//@category AlienSyndrome
import java.io.File;
import java.io.PrintWriter;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;

public class ExportDecompile extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        File outdir = new File(args.length > 0 ? args[0] : "decomp");
        outdir.mkdirs();
        DecompInterface dec = new DecompInterface();
        dec.openProgram(currentProgram);
        int ok = 0;
        int failed = 0;
        try (PrintWriter index = new PrintWriter(new File(outdir, "functions.tsv"), "UTF-8")) {
            FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
            while (it.hasNext() && !monitor.isCancelled()) {
                Function f = it.next();
                String addr = f.getEntryPoint().toString();
                long size = f.getBody().getNumAddresses();
                int callers = f.getCallingFunctions(monitor).size();
                index.println(addr + "\t" + size + "\t" + f.getName() + "\t" + callers);
                DecompileResults r = dec.decompileFunction(f, 60, monitor);
                String c = (r != null && r.decompileCompleted()) ? r.getDecompiledFunction().getC() : null;
                try (PrintWriter w = new PrintWriter(new File(outdir, addr + ".c"), "UTF-8")) {
                    w.println("// " + f.getName() + " @ " + addr + "  size " + size + "  callers " + callers);
                    if (c != null) {
                        w.print(c);
                        ok++;
                    }
                    else {
                        w.println("// DECOMPILE FAILED: " + (r != null ? r.getErrorMessage() : "no result"));
                        failed++;
                    }
                }
            }
        }
        dec.dispose();
        println("ExportDecompile: " + ok + " functions written, " + failed + " failed, to " + outdir);
    }
}
