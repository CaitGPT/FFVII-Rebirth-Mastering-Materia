param(
    [ValidateSet('Install', 'Uninstall', 'Status')] [string]$Mode = 'Status',
    [Parameter(Mandatory = $true)] [string]$Game,
    [string]$NativeDll = (Join-Path (Split-Path $PSScriptRoot -Parent) 'build\native\Release\main.dll'),
    [switch]$Dev,
    [string]$Backup = (Join-Path (Split-Path $PSScriptRoot -Parent) 'build\backups')
)
# Installs Mastering Materia (C++) into a game's UE4SS Mods folder.
#   -Mode Install   copies the DLL, adds "MasteringMateria : 1" above "Keybinds" in mods.txt (mods.txt backed up first)
#   -Mode Uninstall removes the folder and the line (mods.txt backed up first)
#   Both also remove the prototype's old name (MateriaBirthNative folder and line), if present.
#   -Mode Status    shows what is installed and the hashes
#   -Dev            also writes dev.txt: enables the TEST-ONLY preset.txt (AP) and full.txt (act as if full). Never for a release.
# The game must be closed for Install/Uninstall.
$ErrorActionPreference = 'Stop'
$mods = Join-Path $Game 'End\Binaries\Win64\ue4ss\Mods'
$modsTxt = Join-Path $mods 'mods.txt'
$cpp = Join-Path $mods 'MasteringMateria'
$old = Join-Path $mods 'MateriaBirthNative'   # the prototype's name before 2026-12-08
$lineRe = '^\s*(MasteringMateria|MateriaBirthNative)\s*:'

function Save-ModsTxt {
    New-Item -ItemType Directory -Force $Backup | Out-Null
    $stamp = (Get-Date).ToUniversalTime().ToString('yyyyMMddTHHmmssZ')
    Copy-Item -LiteralPath $modsTxt (Join-Path $Backup "mods.txt.$stamp")
}
function Write-Lines([string[]]$lines) {
    [System.IO.File]::WriteAllText($modsTxt, ($lines -join "`r`n") + "`r`n", (New-Object System.Text.UTF8Encoding($false)))
}

if ($Mode -ne 'Status' -and (Get-Process ff7rebirth_ -ErrorAction SilentlyContinue)) { throw 'Close the game first.' }

switch ($Mode) {
    'Install' {
        if (-not (Test-Path -LiteralPath $NativeDll)) { throw "Build the native helper first: $NativeDll" }
        Save-ModsTxt
        if (Test-Path -LiteralPath $old) { Remove-Item -LiteralPath $old -Recurse -Force }
        New-Item -ItemType Directory -Force (Join-Path $cpp 'dlls') | Out-Null
        Copy-Item -LiteralPath $NativeDll (Join-Path $cpp 'dlls\main.dll') -Force
        $devFile = Join-Path $cpp 'dev.txt'
        if ($Dev) { [System.IO.File]::WriteAllText($devFile, "dev`r`n") } elseif (Test-Path $devFile) { Remove-Item $devFile }
        $lines = @(Get-Content -LiteralPath $modsTxt | Where-Object { $_ -notmatch $lineRe })
        $at = [Array]::FindIndex([string[]]$lines, [Predicate[string]]{ param($l) $l -match '^\s*Keybinds\s*:' })
        if ($at -lt 0) { $at = $lines.Count }
        $new = @()
        if ($at -gt 0) { $new += $lines[0..($at - 1)] }
        $new += 'MasteringMateria : 1'
        if ($at -lt $lines.Count) { $new += $lines[$at..($lines.Count - 1)] }
        Write-Lines $new
        "installed to $cpp (dev: $([bool]$Dev))"
    }
    'Uninstall' {
        Save-ModsTxt
        foreach ($dir in $cpp, $old) { if (Test-Path -LiteralPath $dir) { Remove-Item -LiteralPath $dir -Recurse -Force } }
        Write-Lines @(Get-Content -LiteralPath $modsTxt | Where-Object { $_ -notmatch $lineRe })
        'uninstalled'
    }
    'Status' {
        Get-Content -LiteralPath $modsTxt | Where-Object { $_ -match $lineRe }
        $dll = Join-Path $cpp 'dlls\main.dll'
        if (Test-Path -LiteralPath $dll) { Get-FileHash -Algorithm SHA256 -LiteralPath $dll | Format-List Hash, Path } else { 'not installed' }
        if (Test-Path -LiteralPath (Join-Path $cpp 'dev.txt')) { 'dev.txt present: TEST-ONLY AP preset enabled' }
    }
}
