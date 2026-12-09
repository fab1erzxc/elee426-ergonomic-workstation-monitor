[CmdletBinding()]
param(
    [string]$WslDistro = $(if ($env:WSL_DISTRO) { $env:WSL_DISTRO } else { "Ubuntu" })
)

$ErrorActionPreference = "Stop"

function Invoke-WslStep {
    param(
        [Parameter(Mandatory = $true)][string]$Label,
        [Parameter(Mandatory = $true)][string]$Distro,
        [Parameter(Mandatory = $true)][string]$Command
    )

    Write-Host "==> $Label (WSL '$Distro')..."
    wsl -d $Distro -e bash -lc "cd `"`$REPO_ROOT`" && $Command"
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
}

$prevRepoRoot = $env:REPO_ROOT
$prevWslEnv = $env:WSLENV

try {
    $env:REPO_ROOT = $PSScriptRoot
    $env:WSLENV = if ([string]::IsNullOrWhiteSpace($prevWslEnv)) {
        "REPO_ROOT/p"
    } else {
        "$prevWslEnv`:REPO_ROOT/p"
    }

    Invoke-WslStep -Label "Running host C tests (gcc -std=c11 -Wall -Wextra -Werror -pedantic)" -Distro $WslDistro -Command "make -C tests test"
    Invoke-WslStep -Label "Building STM32F103C8 firmware (arduino-cli, pinned profile)" -Distro $WslDistro -Command "bash ./scripts/build_stm32.sh"
} finally {
    $env:REPO_ROOT = $prevRepoRoot
    $env:WSLENV = $prevWslEnv
}
