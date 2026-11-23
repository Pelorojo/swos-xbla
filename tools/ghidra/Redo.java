// Usage: Redo.java <funcaddr>...  clears the pdata range of each function,
// disassembles it fresh and recreates the function.
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
public class Redo extends GhidraScript {
  public void run() throws Exception {
    AddressSpace sp = currentProgram.getAddressFactory().getDefaultAddressSpace();
    for (String s : getScriptArgs()) {
      long want = Long.parseLong(s, 16);
      for (long p = 0x82071800L; p < 0x82071800L + 0x128b8L; p += 8) {
        long b = getInt(sp.getAddress(p)) & 0xffffffffL;
        if (b != want) continue;
        long len = ((getInt(sp.getAddress(p + 4)) & 0xffffffffL) >> 8 & 0x3fffff) * 4;
        Address st = sp.getAddress(b), en = sp.getAddress(b + len - 1);
        Function f = getFunctionAt(st);
        if (f != null) removeFunction(f);
        clearListing(st, en);
        for (long a = b; a < b + len; a += 4) if (getInstructionAt(sp.getAddress(a)) == null) disassemble(sp.getAddress(a));
        CreateFunctionCmd c = new CreateFunctionCmd(null, st, new AddressSet(st, en), ghidra.program.model.symbol.SourceType.ANALYSIS);
        c.applyTo(currentProgram);
        println("redone " + s + " len " + Long.toHexString(len));
      }
    }
  }
}
