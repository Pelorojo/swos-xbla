# Analysis tools

Not needed to build or play. These are what the port and `docs/` were worked out with.

## xexdump

Decrypts and decompresses `default.xex` into a flat image (memory layout, base 0x82000000)
and lists the import thunks. Links against XenonUtils from
[XenonRecomp](https://github.com/hedge-dev/XenonRecomp):

```
R=path/to/XenonRecomp   # built, so build/XenonUtils/libXenonUtils.a exists
clang++ -std=c++20 -O1 xexdump.cpp -I$R/XenonUtils -I$R/thirdparty/fmt/include -I$R/thirdparty \
  $R/build/XenonUtils/libXenonUtils.a $(find $R/build/thirdparty -name "*.a") -o xexdump
./xexdump default.xex SWOS2007.pe imports.txt
```

## Ghidra scripts (`ghidra/`)

For a headless Ghidra project of `SWOS2007.pe`, imported with
`-loader BinaryLoader -loader-baseAddr 0x82000000 -processor PowerPC:BE:64:64-32addr`.

| Script | Arguments | Does |
|---|---|---|
| `XboxPdataImports.java` | `imports.txt` | creates every function from `.pdata`, names the import thunks |
| `FixHelpers.java` | – | marks the `__savegprlr`/`__restgprlr`/fpr/vmx helpers inline, so the decompiler continues past them |
| `Redo.java` | function addresses | clears and re-disassembles a function over its `.pdata` length (bodies cut after a helper call) |
| `FixBodies.java` | – | the same for every `.pdata` function whose body is too short |
| `XrefDump.java` | out file, address ranges | every reference into the ranges, with the referencing function |
| `DecompDump.java` | out file, function addresses | decompiled C of each function |

Run them with `-process SWOS2007.pe -noanalysis -scriptPath <this folder> -postScript <Script> <args>`.
