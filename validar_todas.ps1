
$validador = ".\src\ils\valida.exe"
$instDir = ".\instancias"

$pastas = @(
    ".\resultados\ils\resultados_ils_1_min",
    ".\resultados\ils\resultados_ils_30_sec"
)

$testados = 0
$erros = 0
$ausentes = 0

foreach ($pasta in $pastas) {
    for ($i = 1; $i -le 12; $i++) {
        $instancia = "jifc{0:D2}.dat" -f $i
        $instPath = Join-Path $instDir $instancia

        for ($seed = 1; $seed -le 10; $seed++) {
            $arquivo = "jifc{0:D2}_s{1}.txt" -f $i, $seed
            $solPath = Join-Path $pasta $arquivo

            if (!(Test-Path $instPath) -or !(Test-Path $solPath)) {
                Write-Host "AUSENTE: $solPath"
                $ausentes++
                continue
            }

            $saida = & $validador $instPath $solPath 2>&1
            $codigo = $LASTEXITCODE
            $testados++

            if ($codigo -ne 0) {
                Write-Host "INVALIDA: $solPath"
                Write-Host "  $saida"
                $erros++
            }
        }
    }
}

Write-Host ""
Write-Host "===== RESUMO ====="
Write-Host "Testados: $testados"
Write-Host "Invalidos: $erros"
Write-Host "Ausentes: $ausentes"
