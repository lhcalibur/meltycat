param([Parameter(Mandatory)][string]$Adapter)

$ErrorActionPreference = 'Stop'
$adapterPath = (Resolve-Path -LiteralPath $Adapter).Path
$root = Join-Path (Split-Path -Parent $adapterPath) ('adapter-test-' + [guid]::NewGuid().ToString('N'))
$signals = Join-Path $root 'signals'
$lockPath = Join-Path $root 'signal-locks/codex.lock'
$alpha = Join-Path $signals 'codex.alpha.json'
$beta = Join-Path $signals 'codex.beta.json'
$elapsed = [Collections.Generic.List[double]]::new()
$originalInputEncoding = [Console]::InputEncoding

function Assert($condition, [string]$message) {
    if (-not $condition) { throw $message }
}

function Send-Json([string]$payload, [string]$arguments = '--source codex', [int]$InputDelayMs = 0) {
    $start = [Diagnostics.ProcessStartInfo]::new($adapterPath)
    $start.Arguments = $arguments
    $start.UseShellExecute = $false
    $start.RedirectStandardInput = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.EnvironmentVariables['MELTYCAT_ADAPTER_TEST_ROOT'] = $root
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $process = [Diagnostics.Process]::Start($start)
    try {
        $bytes = [Text.Encoding]::UTF8.GetBytes($payload)
        if ($InputDelayMs) { Start-Sleep -Milliseconds $InputDelayMs }
        $process.StandardInput.BaseStream.Write($bytes, 0, $bytes.Length)
        $process.StandardInput.Close()
        if (-not $process.WaitForExit(1000)) {
            $process.Kill()
            throw 'Adapter exceeded one second'
        }
        $watch.Stop()
        $elapsed.Add($watch.Elapsed.TotalMilliseconds)
        Assert ($process.ExitCode -eq 0 -and -not $process.StandardOutput.ReadToEnd() -and
                -not $process.StandardError.ReadToEnd()) 'Adapter must exit successfully and silently'
    } finally {
        $process.Dispose()
    }
}

function Send-Hook([string]$name, [string]$session, [string]$turn = '', [int]$InputDelayMs = 0) {
    $script:lastHook = "$name ($session, $turn)"
    $payload = @{ hook_event_name = $name; session_id = $session; prompt = 'not for the signal';
                  cwd = 'C:/private'; tool_name = 'private tool' }
    if ($turn) { $payload.turn_id = $turn }
    Send-Json ($payload | ConvertTo-Json -Compress) -InputDelayMs $InputDelayMs
}

function Read-Snapshot([string]$path) {
    $wait = [Diagnostics.Stopwatch]::StartNew()
    do {
        if (Test-Path -LiteralPath $path -PathType Leaf) {
            return (Get-Content -LiteralPath $path -Raw | ConvertFrom-Json)
        }
        Start-Sleep -Milliseconds 25
    } while ($wait.ElapsedMilliseconds -lt 2500)
    throw "Expected snapshot $(Split-Path -Leaf $path) within 2.5 seconds after $script:lastHook"
}

try {
    [Console]::InputEncoding = [Text.UTF8Encoding]::new($false)
    $adapterSources = Join-Path $PSScriptRoot '../encounters/adapters/codex'
    $template = Get-Content -Raw (Join-Path $adapterSources 'codex-hooks.windows.json') | ConvertFrom-Json
    $events = $template.hooks.PSObject.Properties
    Assert (-not (Compare-Object @($events.Name) @('UserPromptSubmit', 'PreToolUse', 'Stop', 'Interrupt'))) 'Unexpected hook set'
    foreach ($event in $events) {
        Assert ($event.Value.hooks.command -ceq "& 'C:/MeltyCat/meltycat-signal.exe' --source codex") "Invalid command for $($event.Name)"
    }
    $background = @($events | Where-Object { $_.Value.hooks.async })
    Assert ($background.Count -eq 1 -and $background[0].Name -eq 'PreToolUse') 'Only PreToolUse may run in the background'
    $guide = (Get-Content -Raw (Join-Path $PSScriptRoot '../encounters/GUIDE.md')).Replace("`r`n", "`n")
    $fence = ([string][char]96) * 3
    foreach ($copy in @(@{ Language = 'cpp'; File = 'windows.cpp' }, @{ Language = 'json'; File = 'codex-hooks.windows.json' })) {
        $source = (Get-Content -Raw (Join-Path $adapterSources $copy.File)).Replace("`r`n", "`n")
        Assert ($guide.Contains($fence + $copy.Language + "`n" + $source + $fence)) "Guide and $($copy.File) differ"
    }

    New-Item -ItemType Directory -Path $root | Out-Null
    $validStart = '{"hook_event_name":"UserPromptSubmit","session_id":"alpha","turn_id":"first"}'
    foreach ($invalidArguments in @('', '--source', '--source claude-code', '--unknown codex', '--source codex extra')) {
        Send-Json $validStart $invalidArguments
        Assert (-not (Test-Path -LiteralPath $signals) -and -not (Test-Path -LiteralPath $lockPath)) "Unexpected side effects with arguments '$invalidArguments'"
    }
    Send-Json 'invalid JSON'
    Send-Json '{"hook_event_name":"UserPromptSubmit","session_id":"alpha","turn_id":null}'
    Send-Hook SessionStart alpha
    Send-Hook PreToolUse alpha orphan
    Assert (-not (Test-Path -LiteralPath $signals)) 'Unowned or malformed events must not create signals'

    Send-Hook UserPromptSubmit alpha first
    $snapshot = Read-Snapshot $alpha
    $fields = $snapshot.PSObject.Properties.Name -join ','
    Assert ($fields -eq 'protocol,protocolVersion,source,instance,state,turn,updatedAt,ttlSeconds') 'Unexpected data in snapshot'
    Assert ($snapshot.protocol -eq 'meltycat-signal' -and $snapshot.protocolVersion -eq 1 -and
            $snapshot.source -eq 'codex' -and $snapshot.instance -eq 'alpha' -and $snapshot.state -eq 'working' -and
            $snapshot.turn -eq 'first' -and $snapshot.updatedAt -match '^\d{4}-.+Z$' -and $snapshot.ttlSeconds -eq 900) 'Invalid start snapshot'

    $before = Get-Content -LiteralPath $alpha -Raw
    Send-Hook PreToolUse alpha first
    Assert ($before -ceq (Get-Content -LiteralPath $alpha -Raw)) 'Working refresh was not throttled'
    [IO.File]::SetLastWriteTimeUtc($alpha, [DateTime]::UtcNow.AddSeconds(-6))
    Send-Hook PreToolUse alpha first
    Assert ($before -cne (Get-Content -LiteralPath $alpha -Raw)) 'Working did not refresh after five seconds'

    $before = Get-Content -LiteralPath $alpha -Raw
    [IO.File]::SetLastWriteTimeUtc($alpha, [DateTime]::UtcNow.AddSeconds(-6))
    Send-Hook PermissionRequest alpha first
    Send-Hook PostToolUse alpha first
    Assert ($before -ceq (Get-Content -LiteralPath $alpha -Raw)) 'Unregistered events changed the snapshot'

    Send-Hook UserPromptSubmit beta second
    Send-Hook UserPromptSubmit alpha newer
    $newer = Get-Content -LiteralPath $alpha -Raw
    [IO.File]::SetLastWriteTimeUtc($alpha, [DateTime]::UtcNow.AddSeconds(-6))
    Send-Hook Stop alpha first
    Send-Hook PreToolUse alpha first
    Send-Hook Stop alpha
    Assert ($newer -ceq (Get-Content -LiteralPath $alpha -Raw)) 'An old event changed the new turn'
    Send-Hook Interrupt alpha newer
    Assert (-not (Test-Path -LiteralPath $alpha) -and (Test-Path -LiteralPath $beta)) 'Interrupt removed the wrong session'
    Send-Hook Stop beta second
    Send-Hook PreToolUse beta second
    Assert (-not (Test-Path -LiteralPath $beta)) 'Stop failed to remove its session'

    Send-Json ([string][char]0xFEFF + '{"hook_event_name":"UserPromptSubmit","session_id":"beta","turn_id":"utf8"}')
    Assert ((Read-Snapshot $beta).turn -eq 'utf8') 'A UTF-8 byte order mark prevented a valid event'
    Send-Hook Stop beta utf8

    # Exercise a late pipe writer without depending on CI runner scheduling.
    Send-Hook UserPromptSubmit alpha -InputDelayMs 60
    Assert (-not (Read-Snapshot $alpha).PSObject.Properties['turn']) 'Missing turn was published'
    Send-Hook Stop alpha
    Assert (-not (Test-Path -LiteralPath $alpha)) 'Turnless Stop did not clean up its snapshot'

    $normalizedId = 'invalid--' + ('a' * 55)
    Send-Hook UserPromptSubmit ('invalid/' + [char]0x2603 + ('a' * 80)) 'part/one'
    $normalized = Read-Snapshot (Join-Path $signals "codex.$normalizedId.json")
    Assert ($normalized.instance -ceq $normalizedId -and $normalized.turn -ceq 'part-one') 'IDs were not normalized'

    $held = [IO.File]::Open($lockPath, 'Open', 'ReadWrite', 'ReadWrite')
    try {
        $held.Lock(0, 1)
        Send-Hook UserPromptSubmit alpha locked
        Assert (-not (Test-Path -LiteralPath $alpha)) 'Adapter wrote without the source lock'
    } finally {
        $held.Dispose()
    }

    Send-Hook UserPromptSubmit alpha first
    $held = [IO.File]::Open($alpha, 'Open', 'Read', 'Read')
    try {
        Send-Hook UserPromptSubmit alpha blocked
        Send-Hook Stop alpha first
        Assert ((Read-Snapshot $alpha).turn -eq 'first') 'A failed replace or delete lost the previous signal'
        Assert (@(Get-ChildItem -LiteralPath $signals -Force -Filter '.codex.*').Count -eq 0) 'Failed publish left a temporary file'
    } finally {
        $held.Dispose()
    }
    Send-Hook Stop alpha first
    Assert (-not (Test-Path -LiteralPath $alpha)) 'Snapshot could not be removed after reader closed'

    $elapsed.Sort()
    $p50 = $elapsed[[int][Math]::Ceiling($elapsed.Count * 0.50) - 1]
    $p95 = $elapsed[[int][Math]::Ceiling($elapsed.Count * 0.95) - 1]
    Write-Host ('Windows Codex adapter passed ({0} hook processes, p50 {1:N0} ms, p95 {2:N0} ms, maximum {3:N0} ms)' -f
                $elapsed.Count, $p50, $p95, $elapsed[$elapsed.Count - 1])
} finally {
    [Console]::InputEncoding = $originalInputEncoding
    # This GUID-named fixture sits beside the test executable in the build directory.
    if (Test-Path -LiteralPath $root) {
        $resolvedRoot = (Resolve-Path -LiteralPath $root).Path
        if ($resolvedRoot -ceq $root -and (Split-Path -Parent $resolvedRoot) -ceq (Split-Path -Parent $adapterPath)) {
            Remove-Item -LiteralPath $resolvedRoot -Recurse -Force
        }
    }
}
