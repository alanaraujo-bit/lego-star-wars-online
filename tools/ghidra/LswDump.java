// Cria funções nos endereços candidatos (arquivo de texto, um 0x... por linha), reanalisa e
// exporta o pseudocódigo de TODAS as funções num único arquivo. Não altera o exe.
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import java.io.*;
import java.nio.file.*;
import java.util.*;

public class LswDump extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] a = getScriptArgs();
        List<String> cands = Files.readAllLines(Paths.get(a[0]));
        String out = a[1];
        int created = 0;
        for (String s : cands) {
            s = s.trim(); if (s.isEmpty()) continue;
            Address ad = toAddr(Long.decode(s));
            if (getFunctionContaining(ad) != null) continue;
            if (getInstructionAt(ad) == null) {
                new DisassembleCommand(ad, null, true).applyTo(currentProgram, monitor);
            }
            if (getInstructionAt(ad) == null) continue;
            CreateFunctionCmd cmd = new CreateFunctionCmd(ad);
            if (cmd.applyTo(currentProgram, monitor)) created++;
        }
        println("created functions: " + created);
        analyzeChanges(currentProgram);
        DecompInterface di = new DecompInterface();
        di.openProgram(currentProgram);
        try (PrintWriter pw = new PrintWriter(new BufferedWriter(new OutputStreamWriter(new FileOutputStream(out), "UTF-8")))) {
            FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
            int n = 0, fail = 0;
            while (it.hasNext() && !monitor.isCancelled()) {
                Function f = it.next();
                if (f.isExternal() || f.isThunk()) continue;
                DecompileResults r = di.decompileFunction(f, 60, monitor);
                pw.println();
                pw.println("//### 0x" + f.getEntryPoint().toString().replaceFirst("^0+", "").toLowerCase() + " " + f.getName()
                    + " [" + f.getBody().getMinAddress() + "-" + f.getBody().getMaxAddress() + "]");
                if (r != null && r.decompileCompleted() && r.getDecompiledFunction() != null) {
                    pw.println(r.getDecompiledFunction().getC().trim());
                } else { pw.println("/* decompile failed */"); fail++; }
                n++;
            }
            println("decompiled: " + n + " failed: " + fail);
        }
        di.dispose();
    }
}
