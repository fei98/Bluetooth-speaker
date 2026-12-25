$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot\.."
New-Item -Path local -ItemType Directory -Force | Out-Null
$compiler = Join-Path $env:PLATFORMIO_CORE_DIR 'packages\toolchain-xtensa-esp32\bin\xtensa-esp32-elf-gcc.exe'
& $compiler -mtext-section-literals -mlongcalls -nostdlib -Os -ffreestanding -T ram/ram.ld ram/start.S ram/clock.c -lgcc -o local/clock.elf
if ($LASTEXITCODE) {throw 'Compilation failed'}
python -m esptool --chip esp32 elf2image -o local/clock.bin local/clock.elf
if ($LASTEXITCODE) {throw 'Image generation failed'}
