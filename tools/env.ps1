$root = Join-Path $env:LOCALAPPDATA 'PixelShopTools'
$env:PLATFORMIO_CORE_DIR = "$root\pio"
$env:PLATFORMIO_BUILD_DIR = "$root\build"
$env:PLATFORMIO_LIBDEPS_DIR = "$root\libdeps"
$env:PATH = "$root\venv\Scripts;$env:PATH"
$env:PYTHONPATH = ''
