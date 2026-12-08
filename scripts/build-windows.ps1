# Build libOpenMeteo64.dll against a local copy of Software Bisque's X2 examples.
# Usage: scripts\build-windows.cmd C:\path\to\X2-Examples

param(
    [Parameter(Mandatory = $true, Position = 0)]
    [string]$X2Examples
)

$ErrorActionPreference = 'Stop'

function Fail([string]$Message) {
    [Console]::Error.WriteLine($Message)
    exit 1
}

# rmdir follows a reparse point. A link copied from macOS points at a Unix path,
# and rmdir then fails with "The directory name is invalid." Open the reparse
# point itself and delete that directory entry, leaving the target untouched.
function Remove-ReparsePoint([string]$Path) {
    if (-not ('OpenMeteo.ReparseDelete' -as [type])) {
        Add-Type -Namespace OpenMeteo -Name ReparseDelete -MemberDefinition @'
[DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
public static extern System.IntPtr CreateFile(
    string lpFileName,
    uint dwDesiredAccess,
    uint dwShareMode,
    System.IntPtr lpSecurityAttributes,
    uint dwCreationDisposition,
    uint dwFlagsAndAttributes,
    System.IntPtr hTemplateFile);

[DllImport("kernel32.dll", SetLastError = true)]
public static extern bool SetFileInformationByHandle(
    System.IntPtr hFile,
    int FileInformationClass,
    System.IntPtr lpFileInformation,
    uint dwBufferSize);

[DllImport("kernel32.dll", SetLastError = true)]
public static extern bool CloseHandle(System.IntPtr hObject);
'@
    }

    $win32Path = $Path
    if ($Path.StartsWith('\\') -and -not $Path.StartsWith('\\?\')) {
        $win32Path = '\\?\UNC\' + $Path.Substring(2)
    } elseif (-not $Path.StartsWith('\\?\')) {
        $win32Path = '\\?\' + $Path
    }

    $handle = [OpenMeteo.ReparseDelete]::CreateFile(
        $win32Path,
        [uint32]0x00010000,
        [uint32]0x00000007,
        [IntPtr]::Zero,
        [uint32]3,
        [uint32]0x02200000,
        [IntPtr]::Zero)
    $invalid = New-Object IntPtr -1
    if ($handle -eq [IntPtr]::Zero -or $handle -eq $invalid) {
        $code = [Runtime.InteropServices.Marshal]::GetLastWin32Error()
        Fail "Could not open the link at $Path (Win32 $code). Delete it in Explorer, then run the build again."
    }

    $deleted = $false
    $code = 0
    $buffer = [Runtime.InteropServices.Marshal]::AllocHGlobal(1)
    try {
        [Runtime.InteropServices.Marshal]::WriteByte($buffer, 1)
        $deleted = [OpenMeteo.ReparseDelete]::SetFileInformationByHandle($handle, 4, $buffer, [uint32]1)
        if (-not $deleted) {
            $code = [Runtime.InteropServices.Marshal]::GetLastWin32Error()
        }
    } finally {
        [Runtime.InteropServices.Marshal]::FreeHGlobal($buffer)
        [void][OpenMeteo.ReparseDelete]::CloseHandle($handle)
    }
    if (-not $deleted) {
        Fail "Could not remove the link at $Path (Win32 $code). Delete it in Explorer, then run the build again."
    }
}

$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$X2 = (Resolve-Path -LiteralPath $X2Examples).Path
$Header = Join-Path $X2 'licensedinterfaces\weatherstationdatainterface.h'
if (-not (Test-Path -LiteralPath $Header)) {
    Fail "Could not find $Header`nDownload X2 Examples from bisque.com (free account, Other Downloads) and unzip them."
}

$Dest = Join-Path $X2 'weatherplugins\OpenMeteo'
if (Test-Path -LiteralPath $Dest) {
    $existing = Get-Item -LiteralPath $Dest -Force
    if ($existing.Attributes -band [IO.FileAttributes]::ReparsePoint) {
        Remove-ReparsePoint $Dest
    }
}
New-Item -ItemType Directory -Force -Path $Dest | Out-Null

$names = @(
    'OpenMeteo.sln',
    'OpenMeteo.vcxproj',
    'OpenMeteo.ui',
    'main.cpp',
    'main.h',
    'x2weatherstation.cpp',
    'x2weatherstation.h',
    'openmeteo.cpp',
    'openmeteo.h',
    'openmeteo_fetch.h',
    'openmeteo_fetch_win.cpp'
)
foreach ($name in $names) {
    Copy-Item -LiteralPath (Join-Path $Root $name) -Destination (Join-Path $Dest $name) -Force
}

# Bisque headers include ../../licensedinterfaces from inside licensedinterfaces,
# which resolves next to the examples folder.
$Parent = Split-Path -Parent $X2
$Link = Join-Path $Parent 'licensedinterfaces'
$Target = Join-Path $X2 'licensedinterfaces'
if (Test-Path -LiteralPath $Link) {
    $linkItem = Get-Item -LiteralPath $Link -Force
    $isLink = ($linkItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0
    if ($isLink) {
        Remove-ReparsePoint $Link
        New-Item -ItemType Junction -Path $Link -Target $Target | Out-Null
    } elseif (-not (Test-Path -LiteralPath (Join-Path $Link 'weatherstationdatainterface.h'))) {
        Fail "Need $Link to be the X2 licensedinterfaces directory.`nA different folder is already there, so the Bisque headers cannot be included."
    }
} else {
    New-Item -ItemType Junction -Path $Link -Target $Target | Out-Null
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) {
    Fail "Visual Studio was not found.`nInstall Visual Studio 2022 or 2026 and select the workload Desktop development with C++."
}
$msbuild = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) {
    Fail "The C++ build tools are not installed.`nIn Visual Studio Installer, add the workload Desktop development with C++."
}
$msbuild = $msbuild.Trim()

$project = Join-Path $Dest 'OpenMeteo.vcxproj'
& $msbuild $project /nologo /m /v:minimal /p:Configuration=Release /p:Platform=x64
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$built = Join-Path $Dest 'build\Release\libOpenMeteo64.dll'
if (-not (Test-Path -LiteralPath $built)) {
    Fail "The build reported success but $built is missing."
}
Copy-Item -LiteralPath $built -Destination (Join-Path $Root 'libOpenMeteo64.dll') -Force
Write-Host "Built $Root\libOpenMeteo64.dll"
