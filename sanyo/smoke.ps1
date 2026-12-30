# Verify the normal Windows console and the shared SDL event loop.
$ErrorActionPreference = 'Stop'
& "$PSScriptRoot\build.bat" sanyo_smoke
if ($LASTEXITCODE) { throw 'Sanyo test build failed' }
$dir = [IO.Directory]::CreateDirectory([IO.Path]::Combine([IO.Path]::GetTempPath(), 'sanyo test ' + [guid]::NewGuid()))
try {
    # Poll KBDCR, read KBD and jump to FF1F only for an uppercase K.
    Set-Content -Encoding ascii -Path (Join-Path $dir.FullName 'test.hex') -Value '1000: AD 11 D0 10 FB AD 10 D0 C9 CB D0 F4 4C 1F FF'
    $exe = Join-Path (Split-Path $PSScriptRoot) 'ntvao.exe'
    $result = & $exe -c (Join-Path (Split-Path $PSScriptRoot) 'hello.hex')
    if ($LASTEXITCODE -ne 0 -or "$result" -notmatch 'HELLO DAVID LEE') { throw 'Console output failed' }
    $result = & $exe -sanyo -x (Join-Path (Split-Path $PSScriptRoot) 'hello.hex')
    if ($LASTEXITCODE -ne 0 -or "$result" -match 'HELLO DAVID LEE') { throw 'Sanyo mode failed' }
    # Check redirected input with the normal console executable.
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

    & "$PSScriptRoot\sanyo_smoke.exe" -sanyo
    if ($LASTEXITCODE) { throw "SDL smoke test failed with exit code $LASTEXITCODE" }
    'Sanyo console and SDL smoke tests passed.'
} finally {
    [IO.File]::Delete((Join-Path $dir.FullName 'test.hex'))
    $dir.Delete()
}
