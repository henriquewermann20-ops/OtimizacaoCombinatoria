#!/usr/bin/env bash
# Executa o ILS em todas as instancias com varias sementes.
# Uso: ./rodar_ils.sh <dir_instancias> <dir_saida> [tempo_s=60] [n_sementes=10] [paralelo=1] [opcoes extras do ils_jifc...]
# Saidas: <dir_saida>/jifcXX_sN.txt (solucao e estatisticas de cada execucao).
# Observacao: o limite de tempo e de relogio; execucoes em paralelo disputam CPU e
# reduzem o numero de iteracoes. Use paralelo <= numero de nucleos fisicos - 1.
set -euo pipefail
INST=${1:?uso: $0 <dir_instancias> <dir_saida> [tempo] [sementes] [paralelo] [extras...]}
OUT=${2:?}
TEMPO=${3:-60}; SEMENTES=${4:-10}; PAR=${5:-1}
shift $(( $# < 5 ? $# : 5 )) || true
EXTRAS=("$@")
EXE=${EXE:-$(dirname "$0")/ils_jifc}
mkdir -p "$OUT"
rodar() { # instancia semente
  local nome; nome=$(basename "$1" .dat)
  "$EXE" "$OUT/${nome}_s$2.txt" --tempo "$TEMPO" --semente "$2" "${EXTRAS[@]}" < "$1" > /dev/null
  echo "terminou $nome semente $2"
}
for f in "$INST"/*.dat; do
  for s in $(seq 1 "$SEMENTES"); do
    rodar "$f" "$s" &
    while [ "$(jobs -r | wc -l)" -ge "$PAR" ]; do sleep 0.2; done
  done
done
wait
