import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import java.math.BigInteger;

public class PvzContextProbe extends GhidraScript {
    private String hex(byte[] b) {
        StringBuilder s = new StringBuilder();
        for (byte v : b) s.append(String.format("%02x ", v & 0xff));
        return s.toString().trim();
    }
    @Override public void run() throws Exception {
        println("LANG=" + currentProgram.getLanguage().getLanguageID());
        Register t = currentProgram.getProgramContext().getRegister("TMode");
        println("TMODE_REGISTER=" + t + " BITS=" + (t == null ? -1 : t.getBitLength()));
        for (String spec : getScriptArgs()) {
            String[] f = spec.split(":");
            Address a = toAddr(Long.decode(f[0]));
            Address e = a.add(Integer.decode(f[2]) - 1L);
            boolean thumb = f[1].equalsIgnoreCase("thumb");
            if (t != null) {
                println("BEFORE " + spec + " = " + currentProgram.getProgramContext().getValue(t,a,false));
                currentProgram.getProgramContext().setValue(t,a,e,thumb?BigInteger.ONE:BigInteger.ZERO);
                println("AFTER  " + spec + " = " + currentProgram.getProgramContext().getValue(t,a,false));
            }
            currentProgram.getListing().clearCodeUnits(a,e,false);
            AddressSet set = new AddressSet(a,e);
            DisassembleCommand d = new DisassembleCommand(a,set,false);
            println("DIS=" + d.applyTo(currentProgram,monitor) + " STATUS=" + d.getStatusMsg());
            InstructionIterator it=currentProgram.getListing().getInstructions(set,true);
            int n=0;
            while(it.hasNext() && n<30) {
                Instruction x=it.next();
                println(String.format("%08x  %s  %s  %s",
                    x.getAddress().getOffset(),hex(x.getBytes()),x.getMnemonicString(),x.toString()));
                n++;
            }
            println("COUNT="+n);
        }
    }
}