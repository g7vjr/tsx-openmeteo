# Install libOpenMeteo64.dll into TheSkyX Professional Edition on this PC.
# Quit TheSky first. Usage: scripts\install-windows.cmd

$ErrorActionPreference = 'Stop'

function Fail([string]$Message) {
    [Console]::Error.WriteLine($Message)
    exit 1
}

# Windows 11 often keeps C:\Users\<name>\Documents while Explorer's Documents
# library, and TheSky, live under OneDrive. Ask the shell, then the usual
# OneDrive locations, before giving up.
function Get-DocumentsFolders {
    $folders = New-Object System.Collections.Generic.List[string]
    function Add-Folder([string]$Path) {
        if ([string]::IsNullOrWhiteSpace($Path)) { return }
        $expanded = [Environment]::ExpandEnvironmentVariables($Path.Trim().Trim('"'))
        if (-not $folders.Contains($expanded)) { [void]$folders.Add($expanded) }
    }

    Add-Folder ([Environment]::GetFolderPath('MyDocuments'))
    try {
        $shell = New-Object -ComObject Shell.Application
        Add-Folder $shell.NameSpace('shell:Personal').Self.Path
    } catch {
        # The shell folder is optional. The registry and OneDrive paths still apply.
    }
    foreach ($key in @(
        'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders',
        'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Shell Folders'
    )) {
        if (Test-Path -LiteralPath $key) {
            Add-Folder (Get-ItemProperty -Path $key -Name Personal -ErrorAction SilentlyContinue).Personal
        }
    }
    foreach ($name in @('OneDrive', 'OneDriveConsumer', 'OneDriveCommercial')) {
        $root = [Environment]::GetEnvironmentVariable($name)
        if ($root) { Add-Folder (Join-Path $root 'Documents') }
    }
    return $folders
}

function Add-Unique([System.Collections.Generic.List[string]]$List, [string]$Value) {
    if ([string]::IsNullOrWhiteSpace($Value)) { return }
    $clean = $Value.Trim().Trim('"') -replace ',\d+$', ''
    foreach ($existing in $List) {
        if ($existing -eq $clean) { return }
    }
    [void]$List.Add($clean)
}

function Find-TheSkyInstallPathFile {
    $editions = @(
        'TheSkyX Professional Edition',
        'TheSkyX Serious Astronomer Edition'
    )
    $found = New-Object System.Collections.Generic.List[string]
    foreach ($documents in (Get-DocumentsFolders)) {
        foreach ($edition in $editions) {
            $candidate = Join-Path $documents "Software Bisque\$edition\TheSkyXInstallPath.txt"
            if (Test-Path -LiteralPath $candidate) { [void]$found.Add($candidate) }
        }
    }
    if ($found.Count -gt 0) {
        return ($found | Sort-Object { (Get-Item -LiteralPath $_).LastWriteTime } -Descending | Select-Object -First 1)
    }
    return $null
}

function Find-TheSkyInstallPathFileDeep {
    $roots = @($env:USERPROFILE)
    if ($env:PUBLIC) { $roots += (Join-Path $env:PUBLIC 'Documents') }
    $hits = Get-ChildItem -Path $roots -Filter TheSkyXInstallPath.txt -Recurse -Depth 8 -File -Force -ErrorAction SilentlyContinue
    if ($hits) {
        return ($hits | Sort-Object LastWriteTime -Descending | Select-Object -First 1).FullName
    }
    return $null
}

function Get-RegistryInstallHints {
    $hints = New-Object System.Collections.Generic.List[string]
    foreach ($root in @(
        'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths',
        'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\App Paths'
    )) {
        foreach ($name in @('TheSky64.exe', 'TheSkyX.exe')) {
            $key = "$root\$name"
            if (-not (Test-Path -LiteralPath $key)) { continue }
            $item = Get-ItemProperty -LiteralPath $key -ErrorAction SilentlyContinue
            if (-not $item) { continue }
            Add-Unique $hints $item.'(default)'
            Add-Unique $hints $item.Path
        }
    }
    foreach ($root in @(
        'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall',
        'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall',
        'HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall'
    )) {
        if (-not (Test-Path -LiteralPath $root)) { continue }
        foreach ($key in (Get-ChildItem -LiteralPath $root -ErrorAction SilentlyContinue)) {
            $item = Get-ItemProperty -LiteralPath $key.PSPath -ErrorAction SilentlyContinue
            if (-not $item -or $item.DisplayName -notmatch 'TheSky') { continue }
            Add-Unique $hints $item.InstallLocation
            Add-Unique $hints $item.DisplayIcon
        }
    }
    return $hints
}

function Get-DefaultInstallHints {
    $hints = New-Object System.Collections.Generic.List[string]
    $bases = @($env:ProgramFiles, ${env:ProgramFiles(x86)}) | Where-Object { $_ }
    foreach ($base in $bases) {
        foreach ($edition in @('TheSkyX Professional Edition', 'TheSkyX Serious Astronomer Edition')) {
            Add-Unique $hints (Join-Path $base "Software Bisque\$edition")
        }
    }
    return $hints
}

function Test-TheSkyRoot([string]$Path) {
    if ([string]::IsNullOrWhiteSpace($Path)) { return $false }
    $misc = Join-Path $Path 'Resources\Common\Miscellaneous Files'
    return (Test-Path -LiteralPath (Join-Path $misc 'weatherstationlist.txt')) -or
        (Test-Path -LiteralPath (Join-Path $misc 'weatherstationlist64.txt'))
}

function Resolve-TheSkyRoot([string]$Path) {
    if ([string]::IsNullOrWhiteSpace($Path)) { return $null }
    $current = [Environment]::ExpandEnvironmentVariables($Path.Trim().Trim('"'))
    if (Test-Path -LiteralPath $current -PathType Leaf) {
        $current = Split-Path -Parent $current
    }
    for ($i = 0; $i -lt 4; $i++) {
        if ([string]::IsNullOrWhiteSpace($current)) { break }
        if (Test-TheSkyRoot $current) { return $current }
        $parent = Split-Path -Parent $current
        if (-not $parent -or $parent -eq $current) { break }
        $current = $parent
    }
    return $null
}

function Get-TheSky64Exe([string]$Root) {
    foreach ($relative in @('TheSky64.exe', 'TheSky64\TheSky64.exe', 'TheSky64\TheSkyX.exe')) {
        $candidate = Join-Path $Root $relative
        if (Test-Path -LiteralPath $candidate) { return $candidate }
    }
    return $null
}

function Select-TheSkyRoot([System.Collections.Generic.List[string]]$Candidates) {
    $roots = New-Object System.Collections.Generic.List[string]
    foreach ($candidate in $Candidates) {
        $root = Resolve-TheSkyRoot $candidate
        if ($root) { Add-Unique $roots $root }
    }
    foreach ($root in $roots) {
        if (Get-TheSky64Exe $root) { return $root }
    }
    if ($roots.Count -gt 0) { return $roots[0] }
    return $null
}

function Find-TheSkyRoot {
    $candidates = New-Object System.Collections.Generic.List[string]
    $pathFile = Find-TheSkyInstallPathFile
    if ($pathFile) {
        Add-Unique $candidates ((Get-Content -LiteralPath $pathFile -Raw).Trim())
    }
    foreach ($hint in (Get-RegistryInstallHints)) { Add-Unique $candidates $hint }
    foreach ($hint in (Get-DefaultInstallHints)) { Add-Unique $candidates $hint }
    $root = Select-TheSkyRoot $candidates
    if ($root) { return $root }

    # Documents on OneDrive is sometimes invisible to an elevated prompt. Search the
    # profile only after the registry and Program Files guesses have failed.
    $pathFile = Find-TheSkyInstallPathFileDeep
    if ($pathFile) {
        Add-Unique $candidates ((Get-Content -LiteralPath $pathFile -Raw).Trim())
        return Select-TheSkyRoot $candidates
    }
    return $null
}

$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$Dll = Join-Path $Root 'libOpenMeteo64.dll'
$Ui = Join-Path $Root 'OpenMeteo.ui'
$List = Join-Path $Root 'weatherstationlist64 OpenMeteo.txt'
if (-not (Test-Path -LiteralPath $Dll)) {
    Fail "Build the plugin first: scripts\build-windows.cmd C:\path\to\X2-Examples"
}

$sky = Find-TheSkyRoot
if (-not $sky) {
    $looked = (Get-DocumentsFolders) -join "`n  "
    $defaults = (Get-DefaultInstallHints) -join "`n  "
    Fail @"
Could not find a TheSky install folder.
TheSkyXInstallPath.txt was not under Documents:
  $looked
These install folders were checked as well, and none contains TheSky's weatherstationlist.txt:
  $defaults
Launch TheSky 64-bit once, quit it, and run this again.
"@
}

$plugins = Join-Path $sky 'Resources\Common\PlugIns64\WeatherStationPlugIns'
$misc = Join-Path $sky 'Resources\Common\Miscellaneous Files'
$stockList = @(
    (Join-Path $misc 'weatherstationlist.txt'),
    (Join-Path $misc 'weatherstationlist64.txt')
) | Where-Object { Test-Path -LiteralPath $_ }
if (-not $stockList) {
    Fail @"
TheSkyXInstallPath.txt points at:
  $sky
That folder has no weatherstationlist.txt, so it is not the TheSky this PC is running. Launch TheSky 64-bit once, quit it, and run this again. The path file is rewritten on every launch, and an earlier launch may have recorded a different copy.
"@
}
New-Item -ItemType Directory -Force -Path $plugins | Out-Null

try {
    Copy-Item -LiteralPath $List -Destination (Join-Path $misc 'weatherstationlist64 OpenMeteo.txt') -Force
    Copy-Item -LiteralPath $Dll -Destination (Join-Path $plugins 'libOpenMeteo64.dll') -Force
    Copy-Item -LiteralPath $Ui -Destination (Join-Path $plugins 'OpenMeteo.ui') -Force
} catch {
    Fail "Could not copy into $sky.`nTheSky is usually under Program Files, so run this from an elevated PowerShell window.`n$($_.Exception.Message)"
}

$sky64 = Get-TheSky64Exe $sky
Write-Host "Installed into $plugins"
Write-Host "List file: $(Join-Path $misc 'weatherstationlist64 OpenMeteo.txt')"
if ($sky64) {
    Write-Host "Start $sky64. The title bar ends with `"(64 bit)`". The TheSkyX shortcut starts the 32-bit program, which keeps its own device list and will not show this station."
} else {
    Write-Host "TheSky64.exe was not found under $sky. Start the TheSky whose title bar ends with `"(64 bit)`". The 32-bit TheSkyX shortcut reads a different list and will not show this station."
}
Write-Host "In Telescope Setup, choose weather station Open-Meteo / Virtual Station and connect."
