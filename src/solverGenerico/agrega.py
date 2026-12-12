#!/usr/bin/env python3
"""Agrega resultados do ILS e do SCIP e gera as tabelas do relatorio (JIFC).

Uso:
  python agrega.py <dir_resultados_ils> <dir_logs_scip> [dir_saida=tabelas]

- <dir_resultados_ils>: arquivos jifcXX_sN.txt gerados por rodar_ils (um por semente).
- <dir_logs_scip>: arquivos jifcXX.log do SCIP (pode estar vazio ou incompleto).
- Gera, em <dir_saida>: tabela_principal.tex, tabela_estatisticas.tex,
  resumo.csv e execucoes.csv (uma linha por execucao do ILS).

Formulas (problema de maximizacao):
  melhoria % = 100 * (SF - SI) / SI
  desvio %   = 100 * (BKV - SF) / BKV   (negativo se SF supera o BKV)
SF e o melhor valor entre todas as sementes; SI e o valor da solucao inicial
gulosa (identico em todas as sementes). O gap do solver e o impresso pelo SCIP
no log, (limite - solucao) / solucao, em %.
"""
import csv
import glob
import os
import re
import statistics
import sys

BKV = {
    "jifc01": 88063, "jifc02": 136257, "jifc03": 186418, "jifc04": 209722,
    "jifc05": 62273, "jifc06": 103748, "jifc07": 118878, "jifc08": 141621,
    "jifc09": 45345, "jifc10": 59368, "jifc11": 76498, "jifc12": 88180,
}


def le_texto(caminho):
    """Le um arquivo texto, tolerando UTF-8, UTF-16 (PowerShell) e CRLF."""
    dados = open(caminho, "rb").read()
    for enc in ("utf-8-sig", "utf-16"):
        try:
            texto = dados.decode(enc)
            if "\x00" not in texto:
                return texto.replace("\r", "")
        except UnicodeDecodeError:
            pass
    return dados.decode("latin-1").replace("\r", "")


def le_ils(caminho):
    d = {}
    for linha in le_texto(caminho).split("\n"):
        if linha.startswith("# "):
            p = linha[2:].split()
            if len(p) >= 2:
                d[p[0]] = p[1]
        elif linha.startswith("valor "):
            d["valor"] = linha.split()[1]
    return {
        "valor": int(d["valor"]),
        "SI": int(d["SI"]),
        "iteracoes": int(d["iteracoes"]),
        "tempo_melhor": float(d["tempo_melhor_s"]),
        "tempo_total": float(d["tempo_total_s"]),
    }


def le_scip(caminho):
    """Extrai solucao, limite, gap, tempo e status do log do SCIP."""
    t = le_texto(caminho)

    def acha(padrao):
        m = re.search(padrao, t, re.M)
        return m.group(1) if m else None

    prim = acha(r"^Primal Bound\s*:\s*([+-]?[0-9.]+(?:[eE][+-]?\d+)?)")
    dual = acha(r"^Dual Bound\s*:\s*([+-]?[0-9.]+(?:[eE][+-]?\d+)?)")
    gap = acha(r"^Gap\s*:\s*(\S+)")
    tempo = acha(r"^Solving Time \(sec\)\s*:\s*([0-9.]+)")
    status = acha(r"^SCIP Status\s*:\s*(.*)")
    nsol = acha(r"^Primal Bound\s*:.*\((\d+) solutions?\)")
    prim_v = float(prim) if prim is not None else None
    if prim_v is not None and abs(prim_v) > 1e19:
        prim_v = None  # sem solucao viavel
    return {
        "sol": prim_v,
        "lim": float(dual) if dual is not None else None,
        "gap": gap,
        "tempo": float(tempo) if tempo is not None else None,
        "status": status,
        "nsol": int(nsol) if nsol is not None else None,
    }


def fmt_int(x):
    return "--" if x is None else str(int(round(x)))


def fmt_f(x, casas=2):
    return "--" if x is None else f"{x:.{casas}f}".replace(".", ",")


def fmt_gap(g):
    if g is None:
        return "--"
    try:
        return fmt_f(float(g), 1)
    except ValueError:
        return "--"  # 'infinite' etc.


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        sys.exit(1)
    dir_ils, dir_scip = sys.argv[1], sys.argv[2]
    dir_out = sys.argv[3] if len(sys.argv) > 3 else "tabelas"
    os.makedirs(dir_out, exist_ok=True)

    execs = {}
    for arq in sorted(glob.glob(os.path.join(dir_ils, "jifc*_s*.txt"))):
        nome = os.path.basename(arq).split("_s")[0]
        semente = int(os.path.basename(arq).split("_s")[1].split(".")[0])
        r = le_ils(arq)
        r["semente"] = semente
        execs.setdefault(nome, []).append(r)

    scip = {}
    for nome in BKV:
        log = os.path.join(dir_scip, nome + ".log")
        if os.path.exists(log):
            scip[nome] = le_scip(log)

    with open(os.path.join(dir_out, "execucoes.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["instancia", "semente", "SI", "valor", "iteracoes", "tempo_melhor_s", "tempo_total_s"])
        for nome in sorted(execs):
            for r in sorted(execs[nome], key=lambda x: x["semente"]):
                w.writerow([nome, r["semente"], r["SI"], r["valor"], r["iteracoes"],
                            r["tempo_melhor"], r["tempo_total"]])

    linhas_p, linhas_e, resumo = [], [], []
    for nome in sorted(BKV):
        bkv = BKV[nome]
        s = scip.get(nome)
        if nome in execs:
            rs = execs[nome]
            vals = [r["valor"] for r in rs]
            SI = rs[0]["SI"]
            SF = max(vals)
            melhor = max(rs, key=lambda r: r["valor"])
            melh = 100.0 * (SF - SI) / SI
            desv = 100.0 * (bkv - SF) / bkv
            th = statistics.mean(r["tempo_total"] for r in rs)
            media = statistics.mean(vals)
            dp = statistics.stdev(vals) if len(vals) > 1 else 0.0
            pior = min(vals)
            desv_med = 100.0 * (bkv - media) / bkv
            t_melhor = statistics.mean(r["tempo_melhor"] for r in rs)
            iters = statistics.mean(r["iteracoes"] for r in rs)
            row_ils = [fmt_int(SI), fmt_int(SF)]
            extra = (fmt_f(melh), fmt_f(desv), fmt_f(th, 1))
            linhas_e.append(" & ".join([
                nome, str(len(rs)), fmt_int(pior), fmt_f(media, 1), fmt_f(dp, 1), fmt_int(SF),
                fmt_f(desv_med), str(melhor["semente"]), fmt_f(t_melhor, 1), fmt_int(iters)]) + r" \\")
            resumo.append([nome, len(rs), SI, SF, bkv, melh, desv, media, dp, pior, desv_med,
                           melhor["semente"], t_melhor, iters, th])
        else:
            row_ils = ["--", "--"]
            extra = ("--", "--", "--")
        sol = lim = gap = ts = "--"
        if s:
            sol, lim = fmt_int(s["sol"]), fmt_int(s["lim"])
            gap, ts = fmt_gap(s["gap"]), fmt_f(s["tempo"], 0) if s["tempo"] is not None else "--"
        linhas_p.append(" & ".join([nome, row_ils[0], row_ils[1], str(bkv), extra[0], extra[1], extra[2],
                                   sol, lim, gap, ts]) + r" \\")

    cab_p = (
        "\\begin{tabular}{lrrrrrrrrrr}\n\\toprule\n"
        "Inst. & SI & SF & BKV & Melh. & Desv. & $t_h$ & Sol. & Lim. & Gap & $t_s$\\\\\n\\midrule\n"
    )
    with open(os.path.join(dir_out, "tabela_principal.tex"), "w", encoding="utf-8") as f:
        f.write(cab_p + "\n".join(linhas_p) + "\n\\bottomrule\n\\end{tabular}\n")

    cab_e = (
        "\\begin{tabular}{lrrrrrrrrr}\n\\toprule\n"
        "Inst. & Exec. & Pior & M\\'edia & DP & Melhor & Desv. m\\'ed. & Sem. & $t_{melhor}$ & Itera\\c{c}\\~oes\\\\\n\\midrule\n"
    )
    with open(os.path.join(dir_out, "tabela_estatisticas.tex"), "w", encoding="utf-8") as f:
        f.write(cab_e + "\n".join(linhas_e) + "\n\\bottomrule\n\\end{tabular}\n")

    with open(os.path.join(dir_out, "resumo.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["instancia", "execucoes", "SI", "SF", "BKV", "melhoria_pct", "desvio_pct", "media", "dp",
                    "pior", "desvio_medio_pct", "semente_melhor", "tempo_melhor_medio_s", "iteracoes_medias",
                    "tempo_medio_s"])
        w.writerows(resumo)

    print(f"Instancias com ILS: {len(execs)}; com log do SCIP: {len(scip)}. Arquivos em {dir_out}/")
    for nome in sorted(scip):
        s = scip[nome]
        print(f"  {nome}: SCIP sol={fmt_int(s['sol'])} lim={fmt_int(s['lim'])} gap={s['gap']} "
              f"t={s['tempo']} nsol={s['nsol']} status={s['status']}")


if __name__ == "__main__":
    main()
