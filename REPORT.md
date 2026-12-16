# Ghidra 12.2 and zword 0.2.3: can zword replace Ghidra?

16 December 2026. Measured on one Linux laptop, x86-64 only.

## Abstract

We compiled three programs (C, C++, Rust) from source as ELF and PE, stripped
them, and decompiled all six files with both tools. We then graded 20 chosen
functions per format against the real code. Where possible the grade is a
test: the tool's C was recompiled and run against the original machine code on
20,000 random inputs.

The two tools are level on correctness (Ghidra 32 of 40 fully right, zword 33
of 40) but fail in different places. zword is over 100 times faster and finds
more functions in stripped ELF files. Ghidra is better at floating point,
returns and interactive work, and is far more mature.

**Verdict: zword is not ready to replace Ghidra. It is ready to use next to
it**, for fast first looks, scripts and AI agents, if its `partial` marks are
respected and important findings are checked in Ghidra.

## 1. What each tool is

| | Ghidra 12.2 | zword 0.2.3 |
| --- | --- | --- |
| First public | March 2019 | 7 December 2026, 9 days before this test |
| Form | Desktop suite, Java and C++ | One Rust program, CLI and MCP server |
| Processors | 37 processor modules, user-extensible | 11 or so families, built in |
| File formats | ELF, PE, Mach-O and many more | The same, plus APK, IPSW, dyld cache, .NET, WebAssembly, console images |
| Graphical interface | Full: listing, graphs, type editor, patching | Separate "preview" desktop client |
| Automation | Java and Python scripts with a full API | JSON from every command, MCP tools |
| Debugger | gdb, lldb, WinDbg, x64dbg | Through MCP (not tested) |
| Emulator | Yes | Yes (tested: correct CRC32C result) |
| Binary diffing | Version Tracking, BSim | `diff` command (not tested) |
| Team work | Shared project server | Shared MCP server, annotation export |
| Output promise | Readable C, not meant to compile | C meant to recompile with `zword.h` |

The zword column is from its README and help text unless marked as tested. The
Ghidra column is from its installed modules and general knowledge of the tool.

## 2. Method

- **Samples** (`samples/`): our own code plus external source built in: miniz
  3.1.2 (C), nlohmann/json 3.12.0 (C++), serde_json and sha2 (Rust). They
  cover a jump table, callbacks, linked lists, floating point, virtual calls,
  exceptions, STL containers, enums, trait objects and checked arithmetic.
- **Builds**: `-O2`, no debug info, stripped. gcc 15 and rustc 1.100 for ELF,
  mingw gcc 13 and the `windows-gnu` Rust target for PE. The ELF and PE builds
  of each sample print the same output.
- **Tools**: default settings. Ghidra through `analyzeHeadless`, zword through
  `sweep-export`. Both decompiled every function they found.
- **Truth**: function addresses from the unstripped copies.
- **Run test** (`recheck/`): 16 of the 20 functions. Text edits are mechanical
  and the same for all functions. Ghidra's stack variables are placed at the
  offsets their names state. table_put and pack_record call library code, so
  their reference is our source, compiled again, not the binary itself. The
  other 4 functions call too much to run alone and were compared by reading.

## 3. Results

### 3.1 Correctness of the 20 graded functions

`ok`: same behavior as the original. `part`: some behavior is missing or
wrong. Functions marked (r) were compared by reading, all others by running.

| Function | Tests | Ghidra ELF | Ghidra PE | zword ELF | zword PE |
| --- | --- | --- | --- | --- | --- |
| **C** | | | | | |
| crc32c_update | bit loop | ok | ok | ok | ok |
| parse_duration | parser, switch | ok | ok | ok | ok |
| vm_run | jump table | ok | ok | part (a) | part (a) |
| table_put | structs, list, malloc | ok | ok | part (b) | part (b) |
| sort_items | callback | ok | ok | ok | ok |
| variance | floating point | ok | ok | ok (c) | ok (c) |
| pack_record | miniz call | ok | ok | ok | ok |
| **C++** | | | | | |
| total_area | virtual calls, double | part (d) | part (d) | ok | **part (e)** |
| ring_push | template | ok | ok | ok | ok |
| ring_drain | throw, catch | part (f) | part (f) | part (i) | ok |
| weighted_sum | lambda, clamp | ok | ok | ok | ok |
| json_port (r) | JSON, try/catch | part (f) | part (f) | ok | ok |
| top_word (r) | map, string | ok | ok | ok | ok |
| **Rust** | | | | | |
| expr_eval | enum, recursion | ok | ok | ok | ok |
| fletcher32 | iterator | ok | ok | ok | ok |
| collatz_peak | saturating math | ok | ok | ok | ok |
| month_days | table lookup | ok (g) | ok (g) | ok | ok |
| encode_all | trait objects | ok | ok | ok | ok |
| config_port (r) | `Option<u16>` | part (h) | part (h) | ok | part (h) |
| digest_hex (r) | SHA-256 | ok | ok | ok | ok |
| **Fully right** | | **16/20** | **16/20** | **17/20** | **16/20** |

- (a) The left-shift opcode is replaced by an `__opaque(...)` marker. 4,611 of
  20,000 runs reached it.
- (b) The returned pointer is dropped; the function is printed as `void`. A
  comment in the text says so.
- (c) Right, but very hard to read (see 3.2).
- (d) Virtual calls are printed without the object pointer. A person can guess
  it; the recompiled text fails.
- (e) **All floating-point code is gone.** The function sums areas and returns
  the sum; zword prints a `void` function that returns nothing. The text only
  says `partial`. A separate command, `read-decompilation-diagnostics`, does
  name the problem: "floating-point return value is not rendered".
- (f) The `catch` code is missing. Ghidra's ELF text gives the handler
  addresses in comments; its PE text has nothing.
- (g) Right, but the table's address is printed as `"r" + param_1 * 4`: a
  letter of a nearby string. The number is visible in Ghidra's window, not in
  the text, so this one was compared by reading.
- (h) Rust returns the port in a second register. Ghidra drops it in both
  formats, zword only in PE.
- (i) The `catch` code is printed, but as a separate function.

Run tests, 32 per tool: Ghidra passed 28, failed 2 (d) and 2 could not run
(g). zword passed 27, failed 3 (a, e), and 2 behaved correctly but without
the returned pointer (b). The run test of ring_drain never throws, so its
`catch` was compared by reading.

Rust strings have no end mark, and both tools stumble on them in config_port.
Ghidra cuts `"server"` to `"serve"` (ELF) and `"port"` to `"por"` (PE). zword
runs past the end of `"port"` (ELF) and shows no text for either key (PE).

### 3.2 Real code, Ghidra, zword

Excerpts of the telling cases, shortened and re-wrapped to fit.
**`COMPARISON.html` has the same three columns in full for all 20 functions in
both formats.**

<table>
<tr><th>Real code</th><th>Ghidra</th><th>zword</th></tr>
<tr><td colspan="3">
<b>vm_run, C, ELF and PE: zword loses the shift</b></td></tr>
<tr><td><pre>
case OP_SHL:
    sp--;
    stack[sp - 1] <<=
        stack[sp] & 31;
    break;
</pre></td><td><pre>
case '\x05':
  auStack_98[iVar3 + -2] =
    auStack_98[iVar3 + -2] <<
    ((byte)auStack_98[iVar3 + -1]
     & 0x1f);
  uVar5 = uVar1;
  iVar3 = iVar3 + -1;
  break;
</pre></td><td><pre>
case 5:
    v1 = (uint32_t)(v1 - 1);
    __opaque("a zero shift count
      may suppress a memory
      write", memory);
    v3 = v5;
    break;
</pre></td></tr>
<tr><td colspan="3">
<b>total_area, C++, PE: zword loses the sum</b></td></tr>
<tr><td><pre>
double total = 0;
for (size_t i = 0; i < count; i++)
    if (shapes[i]->sides() >= sides)
        total += shapes[i]->area();
return total;
</pre></td><td><pre>
iVar1 = (**(code **)(**(longlong **)
  (param_1 + lVar2 * 8) + 0x18))();
if (param_3 <= iVar1) {
  dVar3 = (double)(**(code **)
    (**(longlong **)(param_1 +
    lVar2 * 8) + 0x10))();
  dVar4 = dVar4 + dVar3;
}
...
return dVar4;
</pre></td><td><pre>
if ((int32_t)((uint64_t (*)())
    *(uint64_t*)(*v3 + 0x18))(v3)
    >= (int32_t)r8) {
    uint64_t *v4 =
        *(uint64_t **)v2;
    ((uint64_t (*)())*(uint64_t*)
        (*v4 + 0x10))(v4);
}
...
(no sum, no return value)
</pre></td></tr>
<tr><td colspan="3">
<b>variance, C, ELF and PE: floating point</b></td></tr>
<tr><td><pre>
sum += (values[i] - mean) *
       (values[i] - mean);
</pre></td><td><pre>
dVar4 = dVar4 - dVar3 /
        (double)(long)param_2;
dVar5 = dVar5 + dVar4 * dVar4;
</pre></td><td><pre>
v11 = __x86_float_bits64_subtract
  __xmm1(mxcsr=mxcsr, xmm1=v10,
  src=(uint64_t)v7);
v12 = __x86_float_bits64_multiply
  __xmm1(mxcsr=mxcsr, xmm1=v11,
  src=(uint64_t)v11);
v8 = __x86_float_bits64_add
  __xmm2(mxcsr=mxcsr, xmm2=v8,
  src=(uint64_t)v12);
</pre></td></tr>
<tr><td colspan="3">
<b>json_port, C++, ELF: Ghidra loses the handlers</b></td></tr>
<tr><td><pre>
} catch (const
    parse_error &) {
    return -2;
} catch (const
    std::exception &) {
    return -3;
}
</pre></td><td><pre>
/* try { // try from 00405c11 to
   00405c15 has its CatchHandler
   @ 00405cd6 */
</pre></td><td><pre>
if (*(uint64_t*)rsp == 1) {
    __cxa_begin_catch(rax);
    __cxa_end_catch();
    v1 = 0xfffffffe;
    ...
if (*(uint64_t*)rsp == 2) {
    ...
    v1 = 0xfffffffd;
</pre></td></tr>
<tr><td colspan="3">
<b>month_days, Rust, ELF: Ghidra hides the address</b></td></tr>
<tr><td><pre>
DAYS[month - 1]
  + (leap && month == 2) as u32
</pre></td><td><pre>
return (uint)(param_1 == 2
    & param_2)
  + *(int *)("r" + param_1 * 4);
</pre></td><td><pre>
return (uint8_t)((rdi == 2) & rsi)
  + *(uint32_t*)
      (rdi * 4 + 0x207868);
</pre></td></tr>
</table>

### 3.3 Finding functions in stripped files

| File | Real functions | Ghidra | zword |
| --- | ---: | ---: | ---: |
| c.elf | 156 | 63 (40%) | 156 (100%) |
| cpp.elf | 112 | 89 (79%) | 112 (100%) |
| rust.elf | 669 | 503 (75%) | 669 (100%) |
| c.exe | 293 | 291 (99%) | 291 (99%) |
| cpp.exe | 895 | 788 (88%) | 893 (100%) |
| rust.exe | 2,741 | 2,167 (79%) | 2,310 (84%) |

Most functions Ghidra missed are never called directly: unused library code,
but also real callbacks, such as both comparators of our sort. On the other
side, zword listed 185 false functions in `cpp.elf` (pieces of exception
cleanup); Ghidra listed 10.

### 3.4 Speed and memory, all functions

| File | Ghidra | zword | Faster | Ghidra memory | zword memory |
| --- | ---: | ---: | ---: | ---: | ---: |
| c.elf | 14.7 s | 0.09 s | 164x | 589 MiB | 60 MiB |
| c.exe | 23.2 s | 0.09 s | 258x | 936 MiB | 60 MiB |
| cpp.elf | 15.1 s | 0.10 s | 151x | 536 MiB | 55 MiB |
| cpp.exe | 28.0 s | 0.20 s | 140x | 973 MiB | 65 MiB |
| rust.elf | 37.6 s | 0.20 s | 188x | 880 MiB | 73 MiB |
| rust.exe | 73.2 s | 0.60 s | 122x | 866 MiB | 82 MiB |

Most of Ghidra's time is start, import and analysis; decompiling alone took
it 2 to 27 s. zword used 11 threads. By CPU
time, zword is 35 to 69 times cheaper, which fits its published claim of 41.

### 3.5 Readability and completeness

- On the functions both tools found, zword has 46% fewer `goto`s (4,816
  against 8,957) and about the same number of lines.
- zword marked 1,111 of its 4,875 functions (23%) `partial`, up to 29% in
  `rust.exe`. Ghidra failed on 22 of 4,150. For the rest it prints warnings
  for some problems only: nothing warned of (d) or (h).

## 4. Is zword ready to replace Ghidra?

**No**, for these reasons:

1. **It can lose meaning.** Lost floating-point code (e) and a lost shift (a)
   came from ordinary code at a normal optimization level.
2. **Floating-point code is unreadable**, so graphics, audio, science or
   machine learning code is a poor fit.
3. **A quarter of the output is `partial`** and needs a second source.
4. **It is nine days old**: four releases in a week, one main author, and
   saved sweeps must be redone after updates. On 14 December the project
   corrected its own accuracy scores down by up to 3.6 points.
5. **No mature workbench.** Long manual work (renaming, retyping, graphs,
   patching, team projects) still belongs in Ghidra.

**Use zword today for** quick triage, stripped ELF files, many files at once,
CI checks, C++ exception handlers, Rust code, and as a tool for AI agents. It
can export its names to a Ghidra script.

| Task | Choose |
| --- | --- |
| First look at an unknown file | zword, then Ghidra |
| Deep manual analysis | Ghidra |
| Floating-point code | Ghidra |
| Stripped ELF, finding all functions | zword |
| C++ `catch` logic | zword |
| Batch jobs, CI, AI agents | zword |
| Rare processors | Ghidra |
| A conclusion that matters | both, and the disassembly |

## 5. Limits of this study

- Three small programs and 20 functions, chosen by us. Percentages this close
  do not rank the tools.
- x86-64 only. No ARM, no MSVC, no PDB, no obfuscated or packed code.
- Ghidra ran with default analyzers; tuning may find more functions.
- The run test favors zword: its output is designed to recompile.
- Four functions were judged by reading, by one reviewer.
- Each Ghidra timing is one run.

## 6. Reproduce

```sh
scripts/build.sh                      # needs the Rust windows-gnu target
scripts/run_samples.sh                # ELF and PE print the same
scripts/decompile.sh                  # both tools, about 3 minutes
python3 scripts/discovery.py          # 3.3
python3 scripts/recheck.py > out/recheck.txt    # 3.1
python3 scripts/metrics.py            # 3.5
python3 scripts/compare_page.py       # COMPARISON.html
```

## Sources

- zword: <https://github.com/sai2fast/zword>, commit `1d2f55fbc66b`, its
  README, release notes and `docs/pseudocode-semantics.md`.
- Ghidra: <https://github.com/NationalSecurityAgency/ghidra>, snap 12.2.
- miniz: <https://github.com/richgel999/miniz>. nlohmann/json:
  <https://github.com/nlohmann/json>.
