// Uses .pdata (begin, length) to repair functions whose body Ghidra cut short
// (e.g. after "bl __savegprlr_NN" that was treated as no-return).
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
public class FixBodies extends GhidraScript {
  public void run() throws Exception {
    AddressSpace sp = currentProgram.getAddressFactory().getDefaultAddressSpace();
    int fixed = 0, recreated = 0;
    for (long p = 0x82071800L; p < 0x82071800L + 0x128b8L; p += 8) {
      long b = getInt(sp.getAddress(p)) & 0xffffffffL;
      long x = getInt(sp.getAddress(p + 4)) & 0xffffffffL;
      if (b == 0) continue;
      long len = ((x >> 8) & 0x3fffff) * 4;
      Address start = sp.getAddress(b), end = sp.getAddress(b + len - 4);
      Function f = getFunctionAt(start);
      if (f != null && f.getBody().contains(end)) continue;
      // disassemble the whole pdata range, then rebuild the function
      for (long a = b; a < b + len; a += 4) {
        Address ad = sp.getAddress(a);
        if (getInstructionAt(ad) == null && getDataAt(ad) == null) disassemble(ad);
      }
      if (f == null) { new CreateFunctionCmd(start).applyTo(currentProgram); recreated++; }
      else if (CreateFunctionCmd.fixupFunctionBody(currentProgram, f, monitor)) fixed++;
    }
    println("bodies fixed: " + fixed + ", created: " + recreated);
  }
}
