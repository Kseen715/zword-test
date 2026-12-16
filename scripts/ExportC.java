// Decompiles every function and writes one JSON object per line.
import com.google.gson.Gson;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import java.io.PrintWriter;
import java.util.LinkedHashMap;
import java.util.Map;

public class ExportC extends GhidraScript {
    private static final int TIMEOUT_SECONDS = 120;

    @Override
    public void run() throws Exception {
        long start = System.currentTimeMillis();
        DecompInterface decompiler = new DecompInterface();
        decompiler.openProgram(currentProgram);
        Gson gson = new Gson();

        try (PrintWriter out = new PrintWriter(getScriptArgs()[0], "UTF-8")) {
            for (Function f : currentProgram.getFunctionManager()
                    .getFunctions(true)) {
                out.println(gson.toJson(describe(decompiler, f)));
            }
        }

        decompiler.dispose();
        println("base " + currentProgram.getImageBase() + " decompile_ms "
            + (System.currentTimeMillis() - start));
    }

    private Map<String, Object> describe(
            DecompInterface decompiler, Function f) {
        DecompileResults result =
            decompiler.decompileFunction(f, TIMEOUT_SECONDS, monitor);
        boolean ok = result.getDecompiledFunction() != null;

        Map<String, Object> row = new LinkedHashMap<>();
        row.put("address", f.getEntryPoint().getOffset());
        row.put("name", f.getName());
        row.put("thunk", f.isThunk());
        row.put("status", ok ? "complete" : "failed");
        row.put("c", ok ? result.getDecompiledFunction().getC()
                        : result.getErrorMessage());
        return row;
    }
}
