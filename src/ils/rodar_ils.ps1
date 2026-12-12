# Executa o ILS em todas as instancias com varias sementes (Windows PowerShell).
#
# Uso (pode ser chamado de qualquer pasta; o .exe padrao fica ao lado do script):
#   powershell -ExecutionPolicy Bypass -File .\rodar_ils.ps1 -InstDir ..\..\instancias -OutDir ..\..\resultados\ils -Tempo 60 -Sementes 10 -Paralelo 1
# Parametros extras do ILS (opcional), por exemplo:
#   ... -Extras "--amin 0.01 --amax 0.05 --r 10"
#
# Saidas: <OutDir>\jifcXX_sN.txt (solucao e estatisticas de cada execucao).
# O limite de tempo e de relogio: execucoes em paralelo disputam CPU e reduzem o numero
# de iteracoes. Use Paralelo <= numero de nucleos fisicos - 1 (ou 1 para tempos limpos).

param(
    [Parameter(Mandatory = $true)][string]$InstDir,
    [Parameter(Mandatory = $true)][string]$OutDir,
    [int]$Tempo = 60,
    [int]$Sementes = 10,
    [int]$Paralelo = 1,
    [string]$Extras = "",
    [string]$Exe = ""
)

$ErrorActionPreference = "Stop"
if (-not $Exe) { $Exe = Join-Path $PSScriptRoot "ils_jifc.exe" }

if (-not (Test-Path $Exe)) { throw "Executavel '$Exe' nao encontrado. Compile: g++ -std=c++17 -O2 -o ils_jifc ils_jifc.cpp" }
if (-not (Test-Path $InstDir)) { throw "Pasta de instancias '$InstDir' nao encontrada." }

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$inst = (Resolve-Path $InstDir).Path
$out = (Resolve-Path $OutDir).Path
$exe = (Resolve-Path $Exe).Path
$arquivos = @(Get-ChildItem -Path $inst -Filter *.dat | Sort-Object Name)
if ($arquivos.Count -eq 0) { throw "Nenhum arquivo .dat em '$inst'." }

$bloco = {
    param($arq, $out, $exe, $tempo, $semente, $extras)
    $nome = [System.IO.Path]::GetFileNameWithoutExtension($arq)
    $saida = Join-Path $out "${nome}_s${semente}.txt"
    $stdout = Join-Path $out "${nome}_s${semente}.stdout"
    $argumentos = "`"$saida`" --tempo $tempo --semente $semente $extras"
    Start-Process -FilePath $exe -ArgumentList $argumentos -RedirectStandardInput $arq `
        -RedirectStandardOutput $stdout -NoNewWindow -Wait
    Remove-Item $stdout -ErrorAction SilentlyContinue
    "terminou $nome semente $semente"
}

foreach ($f in $arquivos) {
    for ($s = 1; $s -le $Sementes; $s++) {
        while (@(Get-Job -State Running).Count -ge $Paralelo) { Start-Sleep -Milliseconds 500 }
        Start-Job -ScriptBlock $bloco -ArgumentList $f.FullName, $out, $exe, $Tempo, $s, $Extras | Out-Null
    }
}

Get-Job | Wait-Job | Receive-Job
Get-Job | Remove-Job
Write-Output "Concluido. Resultados em $out"
