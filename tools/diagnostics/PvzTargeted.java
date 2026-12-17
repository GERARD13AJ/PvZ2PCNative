// Focused ARM32 ELF VA disassembly/decompilation.
// Important: ELF VAs must be translated through currentProgram.getImageBase().
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import java.math.BigInteger;

public class PvzTargeted extends GhidraScript {
    private String hex(byte[] b) {
        StringBuilder s = new StringBuilder();
        for (byte v : b) s.append(String.format("%02x ", v & 0xff));
        return s.toString().trim();
    }
    @Override public void run() throws Exception {
        String[] args = getScriptArgs();
        Address imageBase = currentProgram.getImageBase();
        println("PROGRAM=" + currentProgram.getName());
        println("LANGUAGE=" + currentProgram.getLanguage().getLanguageID());
        println("IMAGEBASE=" + imageBase);

        Register tmode = currentProgram.getProgramContext().getRegister("TMode");
        println("TMODE_REGISTER=" + tmode);

        for (String spec : args) {
            String[] fields = spec.split(":");
            if (fields.length != 3) {
                println("SKIP invalid target spec: " + spec);
                continue;
            }
            long elfVa = Long.decode(fields[0]);
            boolean thumb = fields[1].equalsIgnoreCase("thumb");
            int span = Integer.decode(fields[2]);

            // Convert ELF virtual address to Ghidra's imported memory address.
            Address start = imageBase.add(elfVa);
            Address end = start.add(span - 1L);
            println("\n===== TARGET ELF_VA=" + fields[0] +
                    " GHIDRA_ADDR=" + start + " MODE=" + fields[1] + " =====");
            println("MAPPED=" + currentProgram.getMemory().contains(start));

            if (tmode != null) {
                currentProgram.getProgramContext().setValue(
                    tmode, start, end, thumb ? BigInteger.ONE : BigInteger.ZERO
                );
                println("TMODE_VALUE=" +
                    currentProgram.getProgramContext().getValue(tmode,start,false));
            }

            // Clear stale code units in this exact range before decoding the chosen mode.
            currentProgram.getListing().clearCodeUnits(start,end,false);
            AddressSet restricted = new AddressSet(start,end);
            DisassembleCommand dis = new DisassembleCommand(start,restricted,false);
            boolean disOk = dis.applyTo(currentProgram,monitor);
            println("DISASSEMBLE=" + disOk + " STATUS=" + dis.getStatusMsg());

            InstructionIterator iter = currentProgram.getListing().getInstructions(restricted,true);
            int count=0;
            while(iter.hasNext() && count<220) {
                Instruction ins=iter.next();
                println(String.format("%08x: %-12s %-8s %s",
                    ins.getAddress().getOffset(),hex(ins.getBytes()),
                    ins.getMnemonicString(),ins.toString()));
                count++;
            }
            println("INSTRUCTION_COUNT="+count);

            Function fn=currentProgram.getFunctionManager().getFunctionAt(start);
            if(fn==null) {
                CreateFunctionCmd create=new CreateFunctionCmd(start);
                boolean made=create.applyTo(currentProgram,monitor);
                println("CREATE_FUNCTION="+made+" STATUS="+create.getStatusMsg());
                fn=currentProgram.getFunctionManager().getFunctionAt(start);
            }
            if(fn==null) {
                println("DECOMPILE=SKIPPED no function at exact entry");
                continue;
            }
            println("FUNCTION="+fn.getName()+" BODY="+fn.getBody().getNumAddresses());
            DecompInterface decomp=new DecompInterface();
            try {
                decomp.toggleCCode(true);
                decomp.toggleSyntaxTree(true);
                decomp.setSimplificationStyle("decompile");
                if(!decomp.openProgram(currentProgram)) {
                    println("DECOMPILE_OPEN_ERROR="+decomp.getLastMessage());
                    continue;
                }
                DecompileResults result=decomp.decompileFunction(fn,45,monitor);
                if(result==null) {
                    println("DECOMPILE=NULL");
                } else if(result.getDecompiledFunction()==null) {
                    println("DECOMPILE_ERROR="+result.getErrorMessage());
                } else {
                    println("===== PSEUDOCODE " + spec + " =====");
                    println(result.getDecompiledFunction().getC());
                }
            } finally {
                decomp.dispose();
            }
        }
    }
}