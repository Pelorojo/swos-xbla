// Usage: -postScript DecompDump.java <out.c> <funcaddr> ...
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import java.io.*;
public class DecompDump extends GhidraScript {
  public void run() throws Exception {
    String[] a = getScriptArgs();
    DecompInterface di = new DecompInterface();
    di.openProgram(currentProgram);
    PrintWriter out = new PrintWriter(new FileWriter(a[0]));
    for (int i = 1; i < a.length; i++) {
      Function f = getFunctionAt(toAddr(Long.parseLong(a[i], 16)));
      if (f == null) { out.println("// no function at " + a[i]); continue; }
      DecompileResults r = di.decompileFunction(f, 120, monitor);
      out.println("// ===== " + f.getName() + " @ " + f.getEntryPoint());
      out.println(r.decompileCompleted() ? r.getDecompiledFunction().getC() : "// failed: " + r.getErrorMessage());
    }
    out.close();
  }
}
