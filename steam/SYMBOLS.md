# Reading crash reports

Players get no debug symbols, because they are about 100 MB. Without them, a crash report has only lines such as

```
MinkowskiKart.exe+0x617060
```

With the files of exactly the same build, such a line becomes a function and a line of the source.

## Keep the files of every build

`build-steam-package.ps1` copies them for each release to

```
steam\symbols\<version>-<commit>\MinkowskiKart.exe
steam\symbols\<version>-<commit>\MinkowskiKart.pdb
```

This folder is not in git. Copy it to another drive or a cloud after each upload. They can't be made again later: a new build of the same source has other addresses.

The packages on GitHub have their own builds. Their symbols are in `MinkowskiKart-<version>-win-symbols.zip` of the same release.

## Look up a line

```powershell
.\steam\lookup-address.ps1 -Folder steam\symbols\2.4.0-1a2b3c4d -Offset 0x617060, 0x303bc0
```

```
+0x617060  CrashReporting::getCallStack+0x20  ...\src\utils\crash_reporting.cpp:315
+0x303bc0  runUnitTests+0x40  ...\src\main.cpp:3010
```

Ask the player for the version in the message. With files of another build, the result looks right, but is wrong. Lines with another name, such as `shaderc.dll+0x...` or a driver of the graphics card, can't be looked up in this way, but tell where the crash was.

## Look at a dump

The game keeps up to three files `crash-<version>-<time>.dmp` in `%APPDATA%\MinkowskiKart\config-0.10`. Players can add one to a bug report. A dump can contain names of folders and parts of the memory, so tell them that issues on GitHub are public.

1. Install WinDbg from the Microsoft Store.
2. File > Open dump file.
3. Type `.sympath+ C:\...\steam\symbols\<version>-<commit>`, then `.reload`, then `!analyze -v`.
