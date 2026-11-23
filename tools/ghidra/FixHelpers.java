// Marks the compiler register save/restore helpers (0x821FA2A0..0x821FA440, 0x821FF160..0x821FF6A0)
// as returning, so the decompiler continues after "bl __savegprlr_NN".
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import ghidra.program.model.address.*;
public class FixHelpers extends GhidraScript {
  public void run() throws Exception {
    int n = 0;
    long[][] ranges = {{0x821FA2A0L, 0x821FA440L}, {0x821FF160L, 0x821FF700L}};
    for (long[] r : ranges)
      for (Function f : currentProgram.getFunctionManager().getFunctions(
               new AddressSet(toAddr(r[0]), toAddr(r[1])), true)) {
        f.setNoReturn(false); f.setInline(true); n++;
      }
    // re-run flow for functions that were cut short
    println("helpers fixed: " + n);
  }
}
