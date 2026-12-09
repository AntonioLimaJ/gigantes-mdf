# gravar.ps1 - Compila o firmware e grava no Arduino Uno, achando a porta sozinho.
# Use pelo gravar.bat (dois cliques). Opções:
#   gravar.bat              compila e grava
#   gravar.bat -Portas      só lista as portas encontradas
#   gravar.bat -Porta COM5  força uma porta
param(
  [string]$Porta = "",
  [switch]$Portas
)
$ErrorActionPreference = "Stop"
$raiz = $PSScriptRoot
if (-not $raiz) { $raiz = Split-Path -Parent $MyInvocation.MyCommand.Path }
Set-Location $raiz

function Pausar { if (-not $env:GIGANTES_SEM_PAUSA) { Read-Host "`nPressione Enter para fechar" | Out-Null } }
function Falhar([string]$msg) { Write-Host "`nERRO: $msg" -ForegroundColor Red; Pausar; exit 1 }

# Qualquer erro inesperado aparece na tela em vez de a janela fechar sozinha.
trap { Write-Host "`nERRO inesperado: $($_.Exception.Message)" -ForegroundColor Red; Write-Host $_.ScriptStackTrace; Pausar; exit 1 }

Write-Host "Gigantes de MDF - gravador do Uno" -ForegroundColor Cyan
Write-Host "Procurando ferramentas e portas (pode levar alguns segundos)..."

# ---------- 1. Ferramentas (PATH ou as que vêm com o Arduino IDE) ----------
function Achar([string]$exe) {
  $cmd = Get-Command $exe -ErrorAction SilentlyContinue
  if ($cmd) { return $cmd.Source }
  $bases = @(
    "$env:LOCALAPPDATA\Arduino15\packages\arduino\tools",       # Arduino IDE 2.x
    "$env:USERPROFILE\Documents\ArduinoData\packages\arduino\tools", # IDE da Microsoft Store
    "${env:ProgramFiles(x86)}\Arduino\hardware\tools",           # Arduino IDE 1.8
    "$env:ProgramFiles\Arduino\hardware\tools"
  )
  foreach ($b in $bases) {
    if (Test-Path $b) {
      $f = Get-ChildItem -Path $b -Recurse -Filter $exe -ErrorAction SilentlyContinue |
           Sort-Object FullName -Descending | Select-Object -First 1
      if ($f) { return $f.FullName }
    }
  }
  return $null
}

# ---------- 2. Porta do Uno ----------
function Listar-Portas {
  Get-CimInstance Win32_PnPEntity -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -match '\((COM\d+)\)' } |
    ForEach-Object {
      $null = $_.Name -match '\((COM\d+)\)'
      $id = "$($_.PNPDeviceID)"
      [pscustomobject]@{
        Porta     = $Matches[1]
        Nome      = $_.Name
        Bluetooth = $id -match '^BTHENUM'
        Arduino   = ($id -match 'VID_(2341|2A03|1A86|0403|10C4)') -or ($_.Name -match 'Arduino|CH340|CH341|USB-SERIAL|USB Serial')
      }
    } | Sort-Object Porta
}

$todas = @(Listar-Portas)
if ($Portas) {
  if ($todas.Count -eq 0) { Write-Host "Nenhuma porta COM encontrada." }
  $todas | Format-Table Porta, Nome, Arduino, Bluetooth -AutoSize
  Pausar; exit 0
}

if (-not $Porta) {
  $unos = @($todas | Where-Object { $_.Arduino -and -not $_.Bluetooth })
  if ($unos.Count -eq 1) {
    $Porta = $unos[0].Porta
    Write-Host "Uno encontrado em $Porta ($($unos[0].Nome))" -ForegroundColor Green
  } else {
    $opcoes = if ($unos.Count -gt 1) { $unos } else { @($todas | Where-Object { -not $_.Bluetooth }) }
    if ($opcoes.Count -eq 0) {
      Falhar "Nenhuma porta encontrada. Ligue o Uno com um cabo USB de DADOS e tente de novo."
    }
    Write-Host "Não deu para ter certeza de qual porta é o Uno. Escolha:"
    for ($i = 0; $i -lt $opcoes.Count; $i++) { Write-Host "  [$($i+1)] $($opcoes[$i].Porta)  $($opcoes[$i].Nome)" }
    $n = Read-Host "Número"
    if (-not ($n -as [int]) -or [int]$n -lt 1 -or [int]$n -gt $opcoes.Count) { Falhar "Opção inválida." }
    $Porta = $opcoes[[int]$n - 1].Porta
  }
}

# ---------- 3. Compilar ----------
$gcc     = Achar "avr-gcc.exe"
$objcopy = Achar "avr-objcopy.exe"
$avrdude = Achar "avrdude.exe"
if (-not $avrdude) { Falhar "avrdude não encontrado. Instale o Arduino IDE (arduino.cc/en/software) e abra-o uma vez com a placa Arduino Uno selecionada." }

$hex = Join-Path $raiz "gigantes_mdf.hex"
if ($gcc -and $objcopy) {
  Write-Host "Compilando..."
  New-Item -ItemType Directory -Force -Path "build" | Out-Null
  & $gcc -DF_CPU=16000000UL -mmcu=atmega328p -std=c11 -Os -Wall -Wextra `
         -ffunction-sections -fdata-sections "-Wl,--gc-sections" `
         -o build\gigantes_mdf.elf src\main.c
  if ($LASTEXITCODE -ne 0) { Falhar "A compilação falhou. Veja as mensagens acima." }
  & $objcopy -O ihex -R .eeprom build\gigantes_mdf.elf build\gigantes_mdf.hex
  if ($LASTEXITCODE -ne 0) { Falhar "avr-objcopy falhou." }
  $hex = Join-Path $raiz "build\gigantes_mdf.hex"
  Write-Host "Compilado: $hex" -ForegroundColor Green
} else {
  Write-Host "avr-gcc não encontrado: vou gravar o gigantes_mdf.hex já compilado do repositório." -ForegroundColor Yellow
  Write-Host "(Mudanças no src\ só entram se o Arduino IDE estiver instalado.)" -ForegroundColor Yellow
}

# ---------- 4. Gravar ----------
$conf = @(
  (Join-Path (Split-Path (Split-Path $avrdude)) "etc\avrdude.conf"),
  (Join-Path (Split-Path $avrdude) "avrdude.conf")
) | Where-Object { Test-Path $_ } | Select-Object -First 1
$argsDude = @()
if ($conf) { $argsDude += "-C$conf" }
$argsDude += @("-p", "m328p", "-c", "arduino", "-P", $Porta, "-b", "115200", "-D", "-U", "flash:w:$($hex):i")

Write-Host "Gravando em $Porta (feche o Monitor Serial se estiver aberto)..."
& $avrdude @argsDude
if ($LASTEXITCODE -ne 0) {
  Falhar "A gravação falhou. Confira o cabo, feche outros programas que usam a $Porta e tente de novo."
}
Write-Host "`nPronto! Firmware gravado no Uno em $Porta." -ForegroundColor Green
Pausar
