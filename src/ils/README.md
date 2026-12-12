# ILS para o JIFC (INF05010, 2026/2)

Arquivos: `ils_jifc.cpp` (heuristica), `valida.cpp` (validador independente),
`rodar_ils.ps1` / `rodar_ils.sh` (varias instancias x varias sementes) e
`agrega.py` (gera as tabelas do relatorio a partir das saidas do ILS e dos logs do SCIP).

Instancias em `../../instancias/`; resultados em `../../resultados/ils/`.
Os comandos abaixo sao executados a partir desta pasta (`src/ils`).

## Compilar (g++ com C++17; no Windows, MinGW)
    g++ -std=c++17 -O2 -o ils_jifc ils_jifc.cpp
    g++ -std=c++17 -O2 -o valida valida.cpp

## Uma execucao
    ./ils_jifc saida.txt --tempo 30 --semente 1 < ../../instancias/jifc01.dat
O primeiro argumento e o arquivo onde a melhor solucao e gravada (ela tambem sai na saida padrao).
Parametros: `--tempo` (s), `--semente`, `--amin`, `--amax`, `--r`, `--iter`, `--melhor-troca`, `--so-bl`.
Padroes: amin 0.01, amax 0.05, r 10 (valores de um piloto; recalibrar com varias sementes).

## Validar
    ./valida ../../instancias/jifc01.dat saida.txt            # solucao do ILS
    ./valida ../../instancias/jifc01.dat ../../resultados/solver/original/jifc01.sol --scip   # solucao do SCIP

## Todas as instancias (PowerShell, a partir desta pasta)
    powershell -ExecutionPolicy Bypass -File .\rodar_ils.ps1 -InstDir ..\..\instancias -OutDir ..\..\resultados\ils -Tempo 30 -Sementes 10 -Paralelo 1

## Tabelas (logs do SCIP em `../../resultados/solver/original`)
    python agrega.py ..\..\resultados\ils ..\..\resultados\solver\original ..\..\resultados\tabelas
Gera `tabela_principal.tex`, `tabela_estatisticas.tex`, `resumo.csv` e `execucoes.csv`.
