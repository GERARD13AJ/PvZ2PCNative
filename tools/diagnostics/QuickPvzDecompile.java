// One-off targeted analysis for the exact PvZ2 ROW 13.5.2 ARM32 ELF.
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.program.model.address.Address;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.Function;
import java.math.BigInteger;

public class QuickPvzDecompile extends GhidraScript {
    @Override
    protected void run() throws Exception {
        String[] names = {
            "asset_path_resolver_thumb",
            "file_driver_site_a",
            "file_driver_site_b",
            "frame_virtual_call"
        };
        String[] entries = {
            "0x2334118",
            "0x750a14",
            "0x85568c",
            "0x217785c"
        };
        boolean[] thumb = { true, false, false, false };

        DecompInterface decomp = new DecompInterface();
        decomp.openProgram(currentProgram);
        Register tMode = currentProgram.getProgramContext().getRegister("TMode");

        for (int i = 0; i < entries.length; i++) {
            Address start = toAddr(Long.decode(entries[i]));
            println("\n===== " + names[i] + " @ " + start + " =====");
            if (thumb[i] && tMode != null) {
                currentProgram.getProgramContext().setValue(
                    tMode, start, start.add(0x220), BigInteger.ONE);
            }
            DisassembleCommand dis = new DisassembleCommand(start, null, true);
            boolean disOk = runCommand(dis);
            println("DISASSEMBLE=" + disOk + " status=" + dis.getStatusMsg());

            Function f = currentProgram.getFunctionManager().getFunctionAt(start);
            if (f == null) {
                CreateFunctionCmd create = new CreateFunctionCmd(start);
                boolean createOk = runCommand(create);
                println("CREATE_FUNCTION=" + createOk + " status=" + create.getStatusMsg());
                f = currentProgram.getFunctionManager().getFunctionAt(start);
            }
            if (f == null) {
                println("FUNCTION_NOT_CREATED");
                continue;
            }
            println("FUNCTION=" + f.getName() + " ENTRY=" + f.getEntryPoint()
                + " BODY=" + f.getBody().getNumAddresses());
            DecompileResults result = decomp.decompileFunction(f, 90, monitor);
            println("DECOMPILE_COMPLETED=" + result.decompileCompleted());
            if (result.getErrorMessage() != null) {
                println("DECOMPILE_ERROR=" + result.getErrorMessage());
            }
            if (result.getDecompiledFunction() != null) {
                println(result.getDecompiledFunction().getC());
            } else {
                println("NO_PSEUDOCODE");
            }
        }
        decomp.dispose();
    }
}
