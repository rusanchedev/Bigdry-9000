# Compila y ejecuta las pruebas en C en el PC. Necesita un compilador de C (gcc o clang) en el PATH.
$ErrorActionPreference = 'Stop'
# Acepta gcc, clang o zig (zig cc). Zig se instala con: winget install zig.zig
$cc = (Get-Command gcc -ErrorAction SilentlyContinue), (Get-Command clang -ErrorAction SilentlyContinue),
      (Get-Command zig -ErrorAction SilentlyContinue) |
      Where-Object { $_ } | Select-Object -First 1
if (-not $cc) {
    $z = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages" -Recurse -Filter zig.exe -ErrorAction SilentlyContinue |
         Select-Object -First 1
    if ($z) { $cc = Get-Command $z.FullName }
}
if (-not $cc) { Write-Error 'No hay gcc, clang ni zig en el PATH. Instala uno (por ejemplo: winget install zig.zig).' }
$pre = @()
if ($cc.Source -like '*zig*') { $pre = @('cc') }
$aqui = $PSScriptRoot
$exe = Join-Path $aqui 'test_main.exe'
& $cc.Source @pre -std=c11 -Wall -Wextra -Werror -O2 -fwrapv -o $exe `
    (Join-Path $aqui 'test_main.c') `
    (Join-Path $aqui '..\comun\bigdry_proto.c') `
    (Join-Path $aqui '..\comun\bigdry_control.c') `
    (Join-Path $aqui '..\comun\bigdry_sht40.c') `
    (Join-Path $aqui '..\comun\bigdry_zumbador.c') `
    (Join-Path $aqui '..\comun\bigdry_nivel.c') `
    (Join-Path $aqui '..\comun\bigdry_prog.c')
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $exe
exit $LASTEXITCODE
