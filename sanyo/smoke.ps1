# Check window bounds and a 6502 keyboard polling loop.
$ErrorActionPreference = 'Stop'
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class SanyoTest {
    [DllImport("user32.dll", CharSet=CharSet.Unicode)]
    public static extern IntPtr FindWindow(string cls, string name);
    [DllImport("user32.dll")]
    public static extern IntPtr SendMessage(IntPtr hwnd, int msg, int key, int flags);
    [DllImport("user32.dll")]
    public static extern int GetWindowLong(IntPtr hwnd, int index);
    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr hwnd, [Out] int[] rect);
    [DllImport("user32.dll")]
    public static extern IntPtr MonitorFromWindow(IntPtr hwnd, int flags);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)]
    public static extern bool GetMonitorInfo(IntPtr monitor, [In,Out] int[] info);
    [DllImport("user32.dll")]
    public static extern bool PostMessage(IntPtr hwnd, int msg, int key, int flags);
}
"@
function Get-CrtWindow { [SanyoTest]::FindWindow('SanyoVM4092', 'Apple-1  |  SANYO VM-4092') }
if ((Get-CrtWindow) -ne [IntPtr]::Zero) { throw 'Close existing Sanyo windows before this test.' }
$dir = [IO.Directory]::CreateDirectory([IO.Path]::Combine([IO.Path]::GetTempPath(), 'sanyo test ' + [guid]::NewGuid()))
try {
    # Poll KBDCR, read KBD and jump to FF1F only for an uppercase K.
    Set-Content -Encoding ascii -Path (Join-Path $dir.FullName 'test.hex') -Value '1000: AD 11 D0 10 FB AD 10 D0 C9 CB D0 F4 4C 1F FF'
    $exe = Join-Path (Split-Path $PSScriptRoot) 'ntvao.exe'
    $result = & $exe -c (Join-Path (Split-Path $PSScriptRoot) 'hello.hex')
    if ($LASTEXITCODE -ne 0 -or "$result" -notmatch 'HELLO DAVID LEE') { throw 'Console output failed' }
    # Use the same binary and guest with redirected console input first.
    $console = [Diagnostics.Process]::new()
    $console.StartInfo.FileName = $exe
    $console.StartInfo.WorkingDirectory = $dir.FullName
    $console.StartInfo.Arguments = '-c test.hex'
    $console.StartInfo.UseShellExecute = $false
    $console.StartInfo.RedirectStandardInput = $true
    $console.StartInfo.RedirectStandardOutput = $true
    try {
        [void]$console.Start()
        $console.StandardInput.Write('k')
        $console.StandardInput.Flush()
        if (!$console.WaitForExit(2000)) {
            $console.Kill()
            throw 'Console keyboard input timed out'
        }
        if ($console.ExitCode -ne 0) { throw "Console guest exited with $($console.ExitCode)" }
    } finally {
        $console.Dispose()
    }

    $p = Start-Process -PassThru -WorkingDirectory $dir.FullName -FilePath $exe -ArgumentList '-sanyo -x test.hex'
    for ($i=0; $i -lt 100 -and !$p.HasExited; $i++) {
        Start-Sleep -Milliseconds 50
        $window = Get-CrtWindow
        if ($window -ne [IntPtr]::Zero) { break }
    }
    if (!$window -or $p.HasExited) { throw "No CRT, exit code $($p.ExitCode)" }
    Start-Sleep -Milliseconds 300
    $before = [int[]]::new(4)
    $after = [int[]]::new(4)
    $monitor = [int[]]::new(10)
    $monitor[0] = 40
    $id = [SanyoTest]::MonitorFromWindow($window,2)
    if (![SanyoTest]::GetMonitorInfo($id,$monitor) -or ![SanyoTest]::GetWindowRect($window,$before)) {
        throw 'Cannot query monitor or CRT bounds'
    }
    # F11 down, auto-repeat and release must toggle once without reaching the Apple-1.
    [void][SanyoTest]::SendMessage($window,0x100,122,0x570001)
    [void][SanyoTest]::SendMessage($window,0x100,122,0x40570001)
    [void][SanyoTest]::SendMessage($window,0x101,122,0xC0570001)
    if (([SanyoTest]::GetWindowLong($window,-16) -band 0xCF0000) -or
        ![SanyoTest]::GetWindowRect($window,$after) -or "$after" -ne "$($monitor[1..4])") {
        throw "Expected borderless monitor bounds $($monitor[1..4]), got $after"
    }
    [void][SanyoTest]::SendMessage($window,0x100,122,0x570001)
    [void][SanyoTest]::SendMessage($window,0x101,122,0xC0570001)
    if (!([SanyoTest]::GetWindowLong($window,-16) -band 0xCF0000) -or
        ![SanyoTest]::GetWindowRect($window,$after) -or "$after" -ne "$before") {
        throw "Expected restored window bounds $before, got $after"
    }
    if (![SanyoTest]::PostMessage($window,0x102,107,1)) { throw 'Sending K failed' }
    # The guest is already polling. A multi-second wait masks input starvation.
    if (!$p.WaitForExit(750)) { throw 'Apple-1 did not respond to K within 750 ms' }
    if ($p.ExitCode -ne 0 -or (Get-CrtWindow) -ne [IntPtr]::Zero) {
        throw "Expected window closure and exit code 0, got $($p.ExitCode)"
    }
    'Sanyo smoke test passed.'
} finally {
    if ($window -and $p -and !$p.HasExited) {
        [void][SanyoTest]::PostMessage($window,0x10,0,0)
        [void]$p.WaitForExit(2000)
    }
    [IO.File]::Delete((Join-Path $dir.FullName 'test.hex'))
    $dir.Delete()
}
