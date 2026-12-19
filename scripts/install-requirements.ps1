# Install the tools needed to build Spongebob.exe on Windows with winget.
# Called by the Install Requirements button in launcher.exe.

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

function Write-Step {
    param([string]$Message)
    Write-Output ("==> " + $Message)
    [Console]::Out.Flush()
}

function Refresh-Path {
    $parts = @()
    foreach ($scope in @('Machine', 'User')) {
        $value = [Environment]::GetEnvironmentVariable('Path', $scope)
        if ($value) {
            $value = [Environment]::ExpandEnvironmentVariables($value)
            foreach ($part in ($value -split ';')) {
                $trimmed = $part.Trim()
                if ($trimmed -and ($parts -notcontains $trimmed)) {
                    $parts += $trimmed
                }
            }
        }
    }
    if ($env:LOCALAPPDATA) {
        $links = Join-Path $env:LOCALAPPDATA 'Microsoft\WinGet\Links'
        if ((Test-Path $links) -and ($parts -notcontains $links)) {
            $parts += $links
        }
    }
    if ($parts.Count -gt 0) {
        $env:Path = ($parts -join ';')
    }
}

function Test-Command {
    param([string]$Name, [string[]]$Arguments = @())
    if (-not (Get-Command $Name -ErrorAction SilentlyContinue)) {
        return $false
    }
    try {
        & $Name @Arguments *> $null
        return ($LASTEXITCODE -eq 0)
    } catch {
        return $false
    }
}

function Test-Msvc {
    $pf86 = ${env:ProgramFiles(x86)}
    if (-not $pf86) {
        return $false
    }
    $vswhere = Join-Path $pf86 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) {
        return $false
    }
    try {
        $install = & $vswhere -latest -products '*' `
            -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
            -property installationPath 2>$null
        return [bool]$install
    } catch {
        return $false
    }
}

try {
    Refresh-Path

    $winget = Get-Command winget.exe -ErrorAction SilentlyContinue
    if (-not $winget) {
        throw "winget was not found. Install 'App Installer' from the Microsoft Store, then click Install Requirements again."
    }

    $common = @(
        'install',
        '--exact',
        '--source', 'winget',
        '--accept-package-agreements',
        '--accept-source-agreements',
        '--disable-interactivity'
    )

    function Invoke-Winget {
        param([string[]]$Arguments)
        & $winget.Source @Arguments
        if ($LASTEXITCODE -ne 0) {
            throw ("winget failed with exit code " + $LASTEXITCODE)
        }
    }

    function Install-Package {
        param([string]$Id, [string[]]$Extra = @())
        Write-Step ("Installing " + $Id + " ...")
        $arguments = @($common) + @('--id', $Id) + $Extra
        Invoke-Winget -Arguments $arguments
        Refresh-Path
    }

    $gitShell = Join-Path $env:ProgramFiles 'Git\bin\sh.exe'
    if (-not ((Test-Path $gitShell) -or (Test-Command -Name 'git' -Arguments @('--version')))) {
        Install-Package -Id 'Git.Git' -Extra @('--silent')
    }

    if (-not ((Test-Command -Name 'python' -Arguments @('--version')) -or
              (Test-Command -Name 'python3' -Arguments @('--version')))) {
        Install-Package -Id 'Python.Python.3.12' -Extra @(
            '--override',
            '/quiet InstallAllUsers=0 PrependPath=1 Include_test=0 Include_pip=1 Include_launcher=1'
        )
    }

    if (-not (Test-Command -Name 'cmake' -Arguments @('--version'))) {
        Install-Package -Id 'Kitware.CMake' -Extra @('--silent')
    }

    if (-not (Test-Command -Name 'ninja' -Arguments @('--version'))) {
        Install-Package -Id 'Ninja-build.Ninja'
    }

    if (-not (Test-Command -Name 'make' -Arguments @('--version'))) {
        Install-Package -Id 'ezwinports.make'
    }

    if (-not (Test-Msvc)) {
        Write-Step "Installing Visual Studio 2022 Build Tools with C++. This is large and can take 10-20 minutes..."
        $vsArgs = '--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended'
        Install-Package -Id 'Microsoft.VisualStudio.2022.BuildTools' -Extra @(
            '--force',
            '--override',
            $vsArgs
        )
    }

    Refresh-Path
    foreach ($tool in @('git', 'python', 'cmake', 'ninja', 'make')) {
        if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
            Write-Step ("Warning: " + $tool + " is not on PATH yet. Restart Windows before Build if Build cannot find it.")
        }
    }

    Write-Step "All requirements are installed."
    exit 0
} catch {
    Write-Output ("ERROR: " + $_.Exception.Message)
    exit 1
}
