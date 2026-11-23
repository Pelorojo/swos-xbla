// Creates functions from Xbox 360 .pdata and names import thunks (imports.txt next to the binary).
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.symbol.SourceType;
import ghidra.app.cmd.function.CreateFunctionCmd;
import java.io.*;
public class XboxPdataImports extends GhidraScript {
  public void run() throws Exception {
    AddressSpace sp = currentProgram.getAddressFactory().getDefaultAddressSpace();
    String[] args = getScriptArgs();
    int n = 0;
    long pd = 0x82071800L, pdEnd = pd + 0x128b8L;
    for (long a = pd; a < pdEnd; a += 8) {
      long begin = getInt(sp.getAddress(a)) & 0xffffffffL;
      if (begin == 0) continue;
      Address f = sp.getAddress(begin);
      if (getFunctionAt(f) == null) {
        disassemble(f);
        new CreateFunctionCmd(f).applyTo(currentProgram);
        n++;
      }
    }
    println("pdata functions created: " + n);
    BufferedReader r = new BufferedReader(new FileReader(args[0]));
    String line; int m = 0;
    while ((line = r.readLine()) != null) {
      String[] p = line.trim().split(" ");
      if (p.length < 3) continue;
      Address a = sp.getAddress(Long.parseLong(p[0], 16));
      createLabel(a, p[2], true, SourceType.IMPORTED); m++;
    }
    println("import labels: " + m);
  }
}
