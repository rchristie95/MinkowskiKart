<#
.SYNOPSIS
    Names the functions behind lines such as "MinkowskiKart.exe+0x303bc0" in a crash
    report. Needs the MinkowskiKart.exe and MinkowskiKart.pdb of exactly that build.

.EXAMPLE
    .\steam\lookup-address.ps1 -Folder steam\symbols\2.4.0-1a2b3c4d -Offset 0x303bc0, 0x617060
#>
param(
    [Parameter(Mandatory = $true)] [string] $Folder,
    [Parameter(Mandatory = $true)] [object[]] $Offset
)
$ErrorActionPreference = "Stop"

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class MkSymbols
{
    [DllImport("dbghelp.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool SymInitializeW(IntPtr process, string path, bool invade);
    [DllImport("dbghelp.dll")]
    static extern uint SymSetOptions(uint options);
    [DllImport("dbghelp.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern ulong SymLoadModuleExW(IntPtr process, IntPtr file, string image,
        string module, ulong start, uint size, IntPtr data, uint flags);
    [DllImport("dbghelp.dll", SetLastError = true)]
    static extern bool SymFromAddr(IntPtr process, ulong address, out ulong displacement,
        IntPtr symbol);
    [DllImport("dbghelp.dll", SetLastError = true)]
    static extern bool SymGetLineFromAddr64(IntPtr process, ulong address,
        out uint displacement, ref Line line);
    [StructLayout(LayoutKind.Sequential)]
    struct Line { public uint Size; public IntPtr Key; public uint Number;
                  public IntPtr File; public ulong Address; }

    static readonly IntPtr Process = new IntPtr(0x4d4b);
    const ulong Start = 0x140000000;

    public static void Load(string exe, string folder)
    {
        SymSetOptions(0x12);    // load lines, show readable names
        if (!SymInitializeW(Process, folder, false) ||
            SymLoadModuleExW(Process, IntPtr.Zero, exe, null, Start, 0, IntPtr.Zero, 0) == 0)
            throw new Exception("The symbols could not be loaded.");
    }

    public static string Find(ulong offset)
    {
        const int Header = 88, Longest = 2000;
        IntPtr symbol = Marshal.AllocHGlobal(Header + Longest);
        for (int i = 0; i < Header; i++) Marshal.WriteByte(symbol, i, 0);
        Marshal.WriteInt32(symbol, 0, Header);
        Marshal.WriteInt32(symbol, 80, Longest);
        ulong inside;
        string text = "?";
        if (SymFromAddr(Process, Start + offset, out inside, symbol))
            text = Marshal.PtrToStringAnsi(IntPtr.Add(symbol, 84)) + "+0x" + inside.ToString("x");
        Marshal.FreeHGlobal(symbol);
        Line line = new Line();
        line.Size = (uint)Marshal.SizeOf(typeof(Line));
        uint column;
        if (SymGetLineFromAddr64(Process, Start + offset, out column, ref line))
            text += "  " + Marshal.PtrToStringAnsi(line.File) + ":" + line.Number;
        return text;
    }
}
"@

$Folder = (Resolve-Path -LiteralPath $Folder).ProviderPath
[MkSymbols]::Load((Join-Path $Folder "MinkowskiKart.exe"), $Folder)
foreach ($text in $Offset)
{
    # PowerShell itself turns 0x303bc0 into a number, but not program.exe+0x303bc0
    if ($text -is [string])
    {
        $number = [Convert]::ToUInt64(($text -replace '^(.*\+)?0x', ''), 16)
    }
    else { $number = [uint64]$text }
    "+0x{0:x}  {1}" -f $number, [MkSymbols]::Find($number)
}
