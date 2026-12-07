$ErrorActionPreference = "Stop"

Write-Host "==> Running host C tests (gcc -Wall -Wextra -Werror)..."
wsl -d Ubuntu -e bash -lc 'cd /mnt/c/Users/Makar1/PROG/embedded_sys_wokwi && make -C tests test'

Write-Host "==> Building STM32F103C8 firmware (arduino-cli)..."
wsl -d Ubuntu -e bash -lc 'cd /mnt/c/Users/Makar1/PROG/embedded_sys_wokwi && chmod +x scripts/build_stm32.sh && ./scripts/build_stm32.sh'
