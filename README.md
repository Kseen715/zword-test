# Ghidra 12.2 and zword 0.2.3: can zword replace Ghidra?

16 December 2026. Measured on one Linux laptop. Covers x86-64, ARM
(aarch64 and arm32), WebAssembly, and hand-obfuscated code.

## Abstract

We compiled three programs (C, C++, Rust) from source as ELF and PE,
stripped them, and decompiled all six files with both tools. We graded 20
chosen functions per format against the real code; where possible the grade
is a test, the tool's C recompiled and run against the original machine code
on 20,000 random inputs. We then added a hand-obfuscated C program, the same
samples built for aarch64 and arm32, and a Rust WebAssembly module.

On the x86-64 core the two tools are level on correctness (Ghidra 32 of 40
fully right, zword 33 of 40) but fail in different places. zword is over 100
times faster and finds more functions in stripped ELF files. Ghidra is
better at floating point, returns and interactive work, and is far more
mature.

The wider tests split sharply. On flattened control flow both tools keep the
dispatcher and both stay correct. On aarch64 zword finds nearly every
function where Ghidra finds half, but one function we read was silently
wrong. On arm32 zword decoded only the runtime helpers and none of our own
code, while Ghidra read our functions too. On WebAssembly only zword runs at
all: stock Ghidra 12.2 cannot load the file.

**Verdict: zword is not ready to replace Ghidra. It is ready to use next to
it**, for fast first looks, scripts and AI agents, on the targets it handles
well, if its `partial` marks are respected and important findings are checked
in Ghidra.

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

The zword column is from its README and help text unless marked as tested.
The Ghidra column is from its installed modules and general knowledge of the
tool.

## 2. Method

- **Samples** (`samples/`): our own code plus external source built in: miniz
  3.1.2 (C), nlohmann/json 3.12.0 (C++), serde_json and sha2 (Rust). They
  cover a jump table, callbacks, linked lists, floating point, virtual calls,
  exceptions, STL containers, enums, trait objects and checked arithmetic.
- **Builds**: `-O2`, no debug info, stripped. gcc 15 and rustc 1.100 for
  ELF, mingw gcc 13 and the `windows-gnu` Rust target for PE. The ELF and PE
  builds of each sample print the same output.
- **Tools**: default settings. Ghidra through `analyzeHeadless`, zword
  through `sweep-export`. Both decompiled every function they found.
- **Truth**: function addresses from the unstripped copies.
- **Run test** (`recheck/`): 16 of the 20 functions. Text edits are
  mechanical and the same for all functions. Ghidra's stack variables are
  placed at the offsets their names state. table_put and pack_record call
  library code, so their reference is our source, compiled again, not the
  binary itself. The other 4 functions call too much to run alone and were
  compared by reading.

## 3. Results on x86-64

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

- (a) The left-shift opcode is replaced by an `__opaque(...)` marker. 4,611
  of 20,000 runs reached it.
- (b) The returned pointer is dropped; the function is printed as `void`. A
  comment in the text says so.
- (c) Right, but very hard to read (see 3.2).
- (d) Virtual calls are printed without the object pointer. A person can
  guess it; the recompiled text fails.
- (e) **All floating-point code is gone.** The function sums areas and
  returns the sum; zword prints a `void` function that returns nothing. The
  text only says `partial`. A separate command,
  `read-decompilation-diagnostics`, does name the problem: "floating-point
  return value is not rendered".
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
**`COMPARISON.html` has the same three columns in full for all 20 functions
in both formats.**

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

![Function discovery across all three architectures](assets/discovery.png)

The chart adds the ARM builds (section 4.2). zword leads on x86-64 and
aarch64; the arm32 bars are explained there and do not mean what they seem.

### 3.4 Speed and memory, all functions

![Decompile time, log scale](assets/speed.png)

![Peak memory](assets/memory.png)

| File | Ghidra | zword | Faster | Ghidra memory | zword memory |
| --- | ---: | ---: | ---: | ---: | ---: |
| c.elf | 10.2 s | 0.08 s | 127x | 683 MiB | 60 MiB |
| c.exe | 19.5 s | 0.10 s | 195x | 857 MiB | 58 MiB |
| cpp.elf | 13.9 s | 0.10 s | 139x | 521 MiB | 53 MiB |
| cpp.exe | 26.6 s | 0.19 s | 140x | 928 MiB | 65 MiB |
| rust.elf | 34.1 s | 0.20 s | 170x | 769 MiB | 72 MiB |
| rust.exe | 84.3 s | 0.54 s | 156x | 911 MiB | 81 MiB |
| obf.elf | 9.7 s | 0.01 s | >500x | 405 MiB | 32 MiB |
| obf.exe | 13.8 s | 0.05 s | 276x | 586 MiB | 47 MiB |

obf.elf's zword time (0.01 s) is at the resolution of `/usr/bin/time`, so its
ratio is a floor. Most of Ghidra's time is start, import and analysis; zword
used 11 threads. By CPU time zword is 34 to 54 times cheaper on the six
library samples, which fits its published claim of 41.

### 3.5 Readability and completeness

![goto count on shared functions](assets/gotos.png)

- On the functions both tools found, zword has 46% fewer `goto`s (4,816
  against 8,957) and about the same number of lines.
- zword marked 1,122 of its 5,172 functions (22%) `partial`, up to 29% in
  `rust.exe`. Ghidra failed on 22 of 4,517. For the rest it prints warnings
  for some problems only: nothing warned of (d) or (h).

## 4. Beyond x86-64

### 4.1 Obfuscated code

`samples/obf/main.c` is hand-obfuscated with four common techniques, built
as ELF and PE and graded like the rest.

- **Control-flow flattening.** `obf_checksum` runs its loop through a
  `switch (state)` dispatcher, with the state kept in a `volatile` so `-O2`
  cannot thread it away. **Neither tool unflattens it.** Both reproduce the
  dispatcher as a state machine, both keep the return value, and both
  recompile and pass 20,000 of 20,000 runs. The structure is ugly in both;
  the behavior is right in both.
- **Opaque predicate.** The guard `(n*n - n) & 1 == 0` is always true, so the
  `else` branch is dead. Neither tool proves this, so both keep the dead
  branch (shown in the ELF excerpt below).
- **Mixed boolean arithmetic.** `a + b` is written as `(a^b) + 2*(a&b)`. With
  the dispatcher present both tools keep it literal and correct (Ghidra:
  `(uVar3 ^ uVar5 * 0x1000193) + (uVar3 & uVar5 * 0x1000193) * 2`). An earlier
  build, before the `state` variable was made `volatile`, let `-O2` thread
  the dispatcher away; on that build Ghidra both dropped the return (printed
  `void`) and mis-simplified this expression into `a ^ b`. That build is not
  in the repository, so this note is not reproducible from the scripts; the
  current, dispatcher-present build is.
- **Encoded string.** `"reverse"` is xor'd with a constant key and decoded at
  run time. On ELF, gcc 15 folds the constant decode away before either tool
  runs, so both simply show `"reverse"` (this tests the compiler, not the
  tools). On PE, mingw gcc 13 keeps the loop, and both tools recover it
  correctly: the cipher bytes at a fixed address, xor `0x42`, length 7, null
  terminator. Neither resolves that loop to the plaintext, which is right, the
  text exists only at run time.

<table>
<tr><th>Real code</th><th>Ghidra</th><th>zword</th></tr>
<tr><td colspan="3">
<b>obf_checksum, flattened: neither tool recovers the plain loop. The two
tool columns are verbatim, cut with ...; the first is the source,
abbreviated</b></td></tr>
<tr><td><pre>
int state = 1;   // volatile
while (state) {
 switch (state) {
  case 1:
   state = index < len
     ? 2 : 0;
   break;
  case 2:
   if (opaque_true(hash))
    hash = mba_xor(hash,
      data[index]);
   else hash = ~hash;
   state = 3;
   break;
  case 3:
   hash = mba_add(hash
     * 16777619u,
     index & 0xff);
   index++;
   state = 1;
 }
}
</pre></td><td><pre>
while (cVar2 != '\0') {
 if (cVar1 == '\x02') {
  if (((uVar5 - 1) *
     uVar5 & 1) == 0) {
   cVar2 = '\x03';
   uVar5 = uVar5 ^
     *(byte *)(param_1
     + uVar4);
   cVar1 = cVar2;
  }
  else {
   ...
   uVar5 = ~uVar5;
  }
 }
 else if (cVar1=='\x03'){
  uVar3 = (uint)uVar4
    & 0xff;
  ...
  uVar5 = (uVar3 ^ uVar5
    * 0x1000193) + (uVar3
    & uVar5 * 0x1000193)
    * 2;
  ...
</pre></td><td><pre>
while (local_4 != 0) {
 while (true) {
  if (local_4 == 2) {
   uint32_t v3 = v2;
   if ((((v2 - 1) * v3)
      & 1) != 0) {
    local_4 = 3;
    v2 = v3 ^ 0xffffffff;
    break;
   }
   local_4 = 3;
   v2 = v3 ^ rdi[v1];
   break;
  }
  if (local_4 == 3) {
   uint32_t v4 =
     v2 * 0x1000193;
   uint32_t v5 =
     (uint8_t)v1;
   ...
   v2 = (v5 ^ v4)
     + (v5 & v4) * 2;
   ...
</pre></td></tr>
</table>

### 4.2 ARM: aarch64 and arm32

We built the C, C++ and obfuscated samples for aarch64 and arm32 with
`zig cc`, stripped them, and ran discovery (there is no emulator here, so no
run test). The ground truth is the unstripped symbols.

| File | Real | Ghidra | zword |
| --- | ---: | ---: | ---: |
| c.a64 | 155 | 68 (44%) | 153 (99%) |
| cpp.a64 | 761 | 376 (49%) | 758 (100%) |
| obf.a64 | 7 | 6 (86%) | 5 (71%) |
| c.a32 | 246 | 213 (87%) | 90 (37%) |
| cpp.a32 | 853 | 647 (76%) | 90 (11%) |
| obf.a32 | 98 | 94 (96%) | 90 (92%) |

Two very different stories:

- **aarch64: zword is strong, but discovery is not correctness.** It finds
  nearly every function where Ghidra finds about half, the same lead it holds
  on ELF, and it did find all three of our graded C functions and all three
  obfuscated ones. But reading `crc32c_update`, where the compiler had
  unrolled the bit loop, zword emitted a `void` function with an empty
  counter loop and no checksum, and marked it `complete`; Ghidra recovered
  the real arithmetic. We proved this one wrong against the disassembly. We
  have no run test on ARM, so we cannot say how common it is: zword prints a
  bare `void` return where Ghidra gives a type in about 10 of the 94 matched
  c.a64 functions (and 5 of 96 on c.elf, where the run tests show some are
  real losses like table_put and some are runtime stubs that are void
  anyway), and crc32c_update is the one we checked. A `complete` mark is not
  a guarantee.
- **arm32: zword does not yet read the program.** Its hit count is the same
  90 functions in all three files, and every one is a linked runtime helper
  (`__aeabi_memcpy`, `__aeabi_memset`, the division helpers, and so on).
  **None of our own functions were decompiled**, and most of the 90 are
  `partial`. The chart's arm32 bars count those helpers, so they overstate
  what zword did. Ghidra found 76 to 96% of functions on arm32, our own
  crc32c_update, parse_duration and vm_run among them. (Our arm32 code is A32,
  not Thumb: the function addresses are even.)

<table>
<tr><th>crc32c_update</th><th>Ghidra, aarch64</th><th>zword, aarch64</th></tr>
<tr><td><pre>
crc = ~crc;
while (len--) {
 crc ^= *data++;
 for (int bit = 0;
      bit < 8; bit++)
  crc = (crc >> 1) ^
    (0x82F63B78u &
     -(crc & 1));
}
return ~crc;
</pre></td><td><pre>
if (param_3 != 0) {
 uVar4 = ~(uint)param_1;
 do {
  param_3 = param_3 + -1;
  uVar4 = uVar4 ^ *param_2;
  uVar1 = -(uVar4 & 1) &
    0x82f63b78 ^ uVar4 >> 1;
  ...
  param_2 = param_2 + 1;
 } while (param_3 != 0);
 param_1 = (ulong)~uVar4;
}
return param_1;
</pre></td><td><pre>
void sub_1013d28(
  uint32_t x0, uint8_t *x1,
  uint64_t x2) {
 if (x2 == 0) return;
 uint64_t v1 = x2;
 while (true) {
  if (v1 == 1) break;
  v1 = v1 - 1;
 }
}
</pre></td></tr>
</table>

### 4.3 WebAssembly

`samples/wasm/` is a Rust `no_std` module compiled to
`wasm32-unknown-unknown`, four exported functions (fnv1a, collatz_steps, gcd,
classify).

- **Stock Ghidra 12.2 cannot load it.** None of its 37 processor modules is
  WebAssembly; the format needs a third-party extension that is not part of
  the release. So there is nothing to compare.
- **zword decompiles it.** Its `wasm-decompile` returns a structured
  stack-machine pseudocode (blocks, loops, `select`, typed operators), not
  the C-like output it gives native code. It is lower level, but it recovers
  the logic: `gcd` as an `i64_rem_u` (modulo) loop, `collatz_steps` as the
  3n+1 iteration, `fnv1a` with the FNV constants (offset basis `0x811c9dc5`,
  prime `0x01000193`). Every function came back `complete`.

Verbatim zword WebAssembly pseudocode for `gcd` (Euclid's loop: `i64_rem_u`
is `a % b`, then `a = b`, `b = a % b`, repeat while `b != 0`, return `a`):

```
block L0(0, 0) {
    push(local[1]);
    replace(1, i64_eqz(top(0)));
    if (pop()) break_to(L0);
    loop L4(0, 0) {
        push(local[0]);
        push(local[1]);
        replace(2, i64_rem_u(top(1), top(0)));
        local[2] = pop();
        push(local[1]);
        local[0] = pop();
        push(local[2]);
        local[1] = pop();
        push(local[2]);
        replace(1, i64_eqz(top(0)));
        replace(1, i32_eqz(top(0)));
        if (pop()) continue_at(L4);
    }
}
push(local[0]);
return_values(1);
```

### 4.4 What we could not test

Three axes need software that is not installed. The laptop is online (miniz,
nlohmann/json, the Rust target and seaborn all downloaded for this study),
but these specific downloads were declined, so we did not pursue them or work
around the block:

- **MSVC with a real link / PDB.** We have `clang-cl`, but no Windows SDK and
  no `lld-link` to produce a linked MSVC binary or a PDB. clang-cl alone
  cannot.
- **Packed code.** No UPX or other packer is installed, so there is no packed
  sample to unpack and compare.

These remain open. With that software the same harness would cover them.

## 5. Is zword ready to replace Ghidra?

**No**, for these reasons:

1. **It can lose meaning.** Lost floating-point code (e), a lost shift (a)
   and a silently wrong aarch64 function all came from ordinary code at a
   normal optimization level, some marked `complete`.
2. **Floating-point code is unreadable**, so graphics, audio, science or
   machine learning code is a poor fit.
3. **Coverage is uneven by target.** Excellent on x86-64 and aarch64, it read
   none of our arm32 program and cannot stand in for Ghidra there; stock
   Ghidra in turn cannot open WebAssembly.
4. **A fifth of the output is `partial`** and needs a second source.
5. **It is nine days old**: four releases in a week, one main author, and
   saved sweeps must be redone after updates. On 14 December the project
   corrected its own accuracy scores down by up to 3.6 points.
6. **No mature workbench.** Long manual work (renaming, retyping, graphs,
   patching, team projects) still belongs in Ghidra.

**Use zword today for** quick triage, stripped ELF files, many files at once,
CI checks, C++ exception handlers, Rust code, aarch64, WebAssembly, and as a
tool for AI agents. It can export its names to a Ghidra script.

| Task | Choose |
| --- | --- |
| First look at an unknown x86 or aarch64 file | zword, then Ghidra |
| Deep manual analysis | Ghidra |
| Floating-point code | Ghidra |
| Stripped ELF, finding all functions | zword |
| C++ `catch` logic | zword |
| Batch jobs, CI, AI agents | zword |
| arm32, or rare processors | Ghidra |
| WebAssembly | zword (Ghidra needs an extension) |
| A conclusion that matters | both, and the disassembly |

## 6. Limits of this study

- Small programs and a few dozen functions, chosen by us. Percentages this
  close do not rank the tools.
- The run test is x86-64 only. ARM and WebAssembly were graded by discovery
  and by reading, not by running.
- No MSVC-linked binary, no PDB, no packed code (section 4.4).
- The obfuscation is hand-written and single-layer, not the output of a tool
  like OLLVM or Tigress; a real obfuscator stacks more and harder passes.
- Ghidra ran with default analyzers; tuning may find more functions. Stock
  Ghidra has no WebAssembly processor; an extension exists.
- The run test favors zword: its output is designed to recompile.
- Functions judged by reading were judged by one reviewer.
- Each timing is one run.

## 7. Reproduce

```sh
scripts/build.sh                      # x86 ELF and PE, needs windows-gnu
scripts/arm.sh                        # aarch64 and arm32, needs zig
scripts/run_samples.sh                # ELF and PE print the same
scripts/decompile.sh                  # both tools, x86 and ARM
python3 scripts/recheck.py > out/recheck.txt    # 3.1, 4.1 run tests
python3 scripts/discovery.py          # 3.3
python3 scripts/metrics.py            # 3.5
python3 scripts/arm_report.py         # 4.2
python3 scripts/wasm_report.py        # 4.3 (zword only)
python3 scripts/compare_page.py       # COMPARISON.html
uv run --no-project --with seaborn,pandas python3 scripts/charts.py
```

## Sources

- zword: <https://github.com/sai2fast/zword>, commit `1d2f55fbc66b`, its
  README, release notes and `docs/pseudocode-semantics.md`.
- Ghidra: <https://github.com/NationalSecurityAgency/ghidra>, snap 12.2.
- miniz: <https://github.com/richgel999/miniz>. nlohmann/json:
  <https://github.com/nlohmann/json>.
</content>
</invoke>
