// Usage: -postScript XrefDump.java <out.txt> <start-end|addr> ...
// Prints every reference into each range with the referencing function.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.symbol.*;
import ghidra.program.model.listing.*;
import ghidra.app.cmd.function.CreateFunctionCmd;
import java.io.*;
public class XrefDump extends GhidraScript {
  public void run() throws Exception {
    String[] a = getScriptArgs();
    AddressSpace sp = currentProgram.getAddressFactory().getDefaultAddressSpace();
    // make sure pdata functions exist
    int made = 0;
    for (long p = 0x82071800L; p < 0x82071800L + 0x128b8L; p += 8) {
      long b = getInt(sp.getAddress(p)) & 0xffffffffL;
      if (b == 0) continue;
      Address f = sp.getAddress(b);
      if (getFunctionAt(f) == null) { disassemble(f); new CreateFunctionCmd(f).applyTo(currentProgram); made++; }
    }
    PrintWriter out = new PrintWriter(new FileWriter(a[0]));
    out.println("pdata functions created: " + made);
    ReferenceManager rm = currentProgram.getReferenceManager();
    for (int i = 1; i < a.length; i++) {
      String[] r = a[i].split("-");
      long s = Long.parseLong(r[0], 16), e = r.length > 1 ? Long.parseLong(r[1], 16) : s;
      out.println("== " + a[i]);
      for (long x = s; x <= e; x++) {
        for (Reference ref : rm.getReferencesTo(sp.getAddress(x))) {
          Address from = ref.getFromAddress();
          Function fn = getFunctionContaining(from);
          Instruction ins = getInstructionAt(from);
          out.println(String.format("  %08X <- %s %s [%s] %s", x, from, fn == null ? "?" : fn.getName() + "@" + fn.getEntryPoint(),
              ref.getReferenceType(), ins == null ? "" : ins.toString()));
        }
      }
    }
    out.close();
  }
}
