# Shared private stdin transport. Arguments must contain public, non-secret values only.
function Invoke-Master92PrivateProcess {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)][string]$NodePath,
        [Parameter(Mandatory = $true)][string]$Arguments,
        [Parameter(Mandatory = $true)][string]$WorkingDirectory,
        [Parameter(Mandatory = $true)][byte[]]$InputBytes,
        [ValidateRange(1, 2147483647)][int]$TimeoutMilliseconds = 300000
    )

    $process = $null
    $started = $false
    $stdoutTask = $null
    $stderrTask = $null
    $stdinStream = $null
    $stdout = ''
    $timedOut = $false
    $phase = 'start'
    try {
        $start = New-Object System.Diagnostics.ProcessStartInfo
        $start.FileName = $NodePath
        $start.Arguments = $Arguments
        $start.WorkingDirectory = $WorkingDirectory
        $start.UseShellExecute = $false
        $start.CreateNoWindow = $true
        $start.RedirectStandardInput = $true
        $start.RedirectStandardOutput = $true
        $start.RedirectStandardError = $true
        $utf8 = New-Object System.Text.UTF8Encoding($false, $true)
        $hasInputEncoding = $null -ne $start.PSObject.Properties['StandardInputEncoding']
        if ($hasInputEncoding) { $start.StandardInputEncoding = $utf8 }

        $process = New-Object System.Diagnostics.Process
        $process.StartInfo = $start
        $originalInputEncoding = $null
        try {
            if (-not $hasInputEncoding) {
                # .NET Framework inherits Console.InputEncoding when creating the
                # redirected StreamWriter. Its preamble can precede BaseStream bytes.
                $originalInputEncoding = [Console]::InputEncoding
                [Console]::InputEncoding = $utf8
            }
            if (-not $process.Start()) { throw 'private_process_start_failed' }
            $started = $true
            $stdinStream = $process.StandardInput.BaseStream
        }
        finally {
            if ($null -ne $originalInputEncoding) {
                [Console]::InputEncoding = $originalInputEncoding
            }
        }

        $phase = 'transport'
        $stdoutTask = $process.StandardOutput.ReadToEndAsync()
        $stderrTask = $process.StandardError.ReadToEndAsync()
        try {
            $stdinStream.Write($InputBytes, 0, $InputBytes.Length)
            $stdinStream.Flush()
            $process.StandardInput.Close()
        }
        finally {
            [Array]::Clear($InputBytes, 0, $InputBytes.Length)
        }

        if (-not $process.WaitForExit($TimeoutMilliseconds)) {
            $timedOut = $true
            $process.Kill()
            if (-not $process.WaitForExit(5000)) { throw 'private_process_stop_failed' }
        }
        # A descendant could hold an inherited output handle open after Node exits.
        # Bound draining too; never forward raw stderr or exception text.
        if (-not $stdoutTask.Wait(5000) -or -not $stderrTask.Wait(5000)) {
            throw 'private_process_output_timeout'
        }
        $stdout = $stdoutTask.Result
        $discardedError = $stderrTask.Result
        $discardedError = $null
        [pscustomobject]@{
            ExitCode = $process.ExitCode
            StdOut = $stdout
            TimedOut = $timedOut
        }
    }
    catch {
        if ($phase -eq 'start') { throw 'Private verification process could not start.' }
        throw 'Private verification process transport failed; child diagnostics were withheld.'
    }
    finally {
        if ($null -ne $InputBytes) { [Array]::Clear($InputBytes, 0, $InputBytes.Length) }
        if ($null -ne $process) {
            if ($started) {
                try {
                    if (-not $process.HasExited) {
                        $process.Kill()
                        [void]$process.WaitForExit(5000)
                    }
                }
                catch { }
            }
            $process.Dispose()
        }
        $stdoutTask = $null
        $stderrTask = $null
        $stdinStream = $null
        $stdout = $null
        $InputBytes = $null
    }
}
