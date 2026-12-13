# Gera o modelo compacto de cada instancia JIFC e o resolve com o SCIP (Windows PowerShell).
#
# Uso (pode ser chamado de qualquer pasta; o gerador padrao fica ao lado do script):
#   powershell -ExecutionPolicy Bypass -File .\rodar_scip.ps1 -InstDir ..\..\instancias -OutDir ..\..\resultados\solver -Tempo 1800 -Paralelo 1 -Memoria 3000
#
# Requer: gera_compacto.exe compilado e o executavel `scip` no PATH.
# Saidas por instancia, em OutDir: <inst>.lp, <inst>.log (log completo do SCIP, ASCII),
# <inst>.sol (melhor solucao) e <inst>.gen.txt (resumo do gerador).

param(
    [Parameter(Mandatory = $true)][string]$InstDir,
    [Parameter(Mandatory = $true)][string]$OutDir,
    [int]$Tempo = 1800,
    [int]$Paralelo = 1,
    [int]$Memoria = 3000,   # limite de memoria do SCIP por instancia, em MB
    [string]$Gerador = ""
)

$ErrorActionPreference = "Stop"
if (-not $Gerador) { $Gerador = Join-Path $PSScriptRoot "gera_compacto.exe" }

if (-not (Get-Command scip -ErrorAction SilentlyContinue)) {
    throw "Comando 'scip' nao encontrado. Adicione a pasta bin do SCIP ao PATH e abra um novo terminal."
}
if (-not (Test-Path $Gerador)) {
    throw "Gerador '$Gerador' nao encontrado. Compile: g++ -std=c++17 -O2 -o gera_compacto gera_compacto.cpp"
}
if (-not (Test-Path $InstDir)) {
    throw "Pasta de instancias '$InstDir' nao encontrada."
}

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$inst = (Resolve-Path $InstDir).Path
$out = (Resolve-Path $OutDir).Path
$gerador = (Resolve-Path $Gerador).Path

$arquivos = @(Get-ChildItem -Path $inst -Filter *.dat | Sort-Object Name)
if ($arquivos.Count -eq 0) {
    throw "Nenhum arquivo .dat em '$inst'."
}

# Cada instancia roda em um job separado. Dentro do job, o SCIP usa nomes de arquivo
# relativos a pasta de saida, porque o comando -c do SCIP separa argumentos por espaco.
$bloco = {
    param($arq, $out, $tempo, $gerador, $memoria)
    $nome = [System.IO.Path]::GetFileNameWithoutExtension($arq)
    & $gerador $arq (Join-Path $out "$nome.lp") | Out-File -Encoding ascii (Join-Path $out "$nome.gen.txt")
    Set-Location $out
    & scip -c "read $nome.lp" -c "set limits time $tempo" -c "set limits memory $memoria" -c "optimize" -c "display statistics" -c "write solution $nome.sol" -c "quit" 2>&1 | Out-File -Encoding ascii "$nome.log"
    "terminou $nome"
}

foreach ($f in $arquivos) {
    while (@(Get-Job -State Running).Count -ge $Paralelo) {
        Start-Sleep -Seconds 2
    }
    Start-Job -ScriptBlock $bloco -ArgumentList $f.FullName, $out, $Tempo, $gerador, $Memoria | Out-Null
}

Get-Job | Wait-Job | Receive-Job
Get-Job | Remove-Job
Write-Output "Concluido. Resultados em $out"
