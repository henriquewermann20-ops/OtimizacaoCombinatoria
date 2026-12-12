#!/usr/bin/env bash
# Gera o modelo compacto de cada instancia JIFC e o resolve com o SCIP.
# Uso: ./rodar_scip.sh <dir_instancias> <dir_saida> [tempo_s=1800] [paralelo=3]
# Requer: gera_compacto compilado ao lado deste script (g++ -std=c++17 -O2 -o gera_compacto gera_compacto.cpp)
#         e o executavel `scip` no PATH.
# Saidas por instancia: <inst>.lp, <inst>.log (log completo do SCIP) e <inst>.sol.
set -euo pipefail

INST_DIR=${1:?uso: $0 <dir_instancias> <dir_saida> [tempo_s] [paralelo]}
OUT_DIR=${2:?uso: $0 <dir_instancias> <dir_saida> [tempo_s] [paralelo]}
TEMPO=${3:-1800}
PARALELO=${4:-3}
GERADOR=${GERADOR:-$(dirname "$0")/gera_compacto}

mkdir -p "$OUT_DIR"

rodar_uma() {
    local arq=$1 out=$2 tempo=$3 gerador=$4
    local nome; nome=$(basename "$arq" .dat)
    "$gerador" "$arq" "$out/$nome.lp" > "$out/$nome.gen.txt"
    # Sem limite de threads explicito: o SCIP usa 1 thread por padrao.
    scip -c "read $out/$nome.lp" \
         -c "set limits time $tempo" \
         -c "optimize" \
         -c "display statistics" \
         -c "write solution $out/$nome.sol" \
         -c "quit" > "$out/$nome.log" 2>&1
    echo "terminou $nome"
}
export -f rodar_uma

ls "$INST_DIR"/*.dat | xargs -P "$PARALELO" -I{} bash -c 'rodar_uma "$@"' _ {} "$OUT_DIR" "$TEMPO" "$GERADOR"
