$ErrorActionPreference = "Stop"

$wslRepo = (wsl -d Ubuntu -e wslpath -u "$PSScriptRoot").Trim()
if (-not $wslRepo) {
    throw "Failed to resolve WSL repository path from '$PSScriptRoot'."
}

Write-Host "==> Running host C tests (gcc -Wall -Wextra -Werror)..."
wsl -d Ubuntu -e bash -lc 'cd "$1" && make -C tests test' _ "$wslRepo"

Write-Host "==> Building STM32F103C8 firmware (arduino-cli)..."
wsl -d Ubuntu -e bash -lc 'cd "$1" && chmod +x scripts/build_stm32.sh && ./scripts/build_stm32.sh' _ "$wslRepo"
