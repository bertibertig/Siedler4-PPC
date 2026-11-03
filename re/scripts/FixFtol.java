// Gives MSVC's __ftol (the "ftol" import and its thunks) its real
// signature: the value comes in ST0, the integer goes out in EAX. Without
// it the decompiler drops every float expression that feeds a ftol call
// (MapGenerator.dll, the x87 parts of S4_Main). Analysis aid only; the
// change stays in the git-ignored database.
//   tools/ghidra_headless.sh run MapGenerator.dll FixFtol.java
// @category S4PPC
import ghidra.app.script.GhidraScript;
import ghidra.program.model.data.*;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.SourceType;

public class FixFtol extends GhidraScript {
    @Override
    public void run() throws Exception {
        Register st0 = currentProgram.getRegister("ST0");
        Register eax = currentProgram.getRegister("EAX");
        for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
            String n = f.getName();
            if (!n.equals("ftol") && !n.equals("_ftol") && !n.equals("__ftol"))
                continue;
            f.setCustomVariableStorage(true);
            ParameterImpl p = new ParameterImpl("value", new Float10DataType(), st0, currentProgram);
            ReturnParameterImpl r = new ReturnParameterImpl(IntegerDataType.dataType, eax, currentProgram);
            f.updateFunction(null, r, Function.FunctionUpdateType.CUSTOM_STORAGE, true,
                             SourceType.USER_DEFINED, p);
            println("S4PPC ftol " + f.getEntryPoint());
        }
    }
}
