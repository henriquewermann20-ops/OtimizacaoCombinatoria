// ils_jifc.cpp
//
// Busca local iterada (ILS) para o Problema do Jardim Imperial das Flores
// Caprichosas (JIFC), INF05010 - Otimizacao Combinatoria, UFRGS, 2026/2.
//
// Uso:
//   ./ils_jifc <arquivo_saida> [opcoes] < instancia.dat
//
// A instancia e lida da entrada padrao (formato "n m p H", depois n linhas
// "e a f" e m linhas "u v"). A melhor solucao encontrada e gravada em
// <arquivo_saida> e tambem impressa na saida padrao.
//
// Opcoes (valores padrao entre parenteses):
//   --tempo T         tempo maximo de relogio em segundos (60)
//   --semente S       semente do gerador aleatorio (1)
//   --amin A          fracao minima de |C| removida na perturbacao (0.01)
//   --amax A          fracao maxima de |C| removida na perturbacao (0.05)
//   --r R             iteracoes sem melhora antes de aumentar k (10)
//   --iter N          limite opcional de iteracoes do ILS (sem limite)
//   --melhor-troca    usa best improvement nas substituicoes (padrao: first)
//   --so-bl           apenas construcao + busca local, sem perturbacao
//
// Formato da saida:
//   linhas de comentario iniciadas por '#' (semente, SI, iteracoes, tempos),
//   "valor <esplendor>", "setores <k>" e, na linha seguinte, os k setores
//   cultivados (numerados de 1 a n).
//
// Resumo do metodo (detalhes no relatorio):
//  - Solucao: vetor booleano + contadores de vizinhos cultivados + conjunto
//    ordenado dos f_i, o que permite avaliar cada movimento em O(1).
//  - Viabilidade: W(C) = soma a_i + soma dos dois maiores f_i <= H, com C
//    conexo e contendo o Palacio.
//  - Construcao gulosa por razao e_v / (aumento real de W).
//  - Busca local: adicoes (best), remocoes sem perda de esplendor e
//    substituicoes (first ou best), com criterio lexicografico (E, -W).
//  - Conectividade preservada via pontos de articulacao de G[C] (Tarjan).
//  - Perturbacao: k remocoes de nos que nao sao pontos de articulacao,
//    seguidas de reenchimento aleatorio.
//  - Aceitacao: o novo otimo local substitui o corrente se nao for pior.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <numeric>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace std;
using ll = long long;

// ---------------------------------------------------------------------------
// Instancia
// ---------------------------------------------------------------------------

struct Instancia {
    int n = 0, p = 0;  // p: indice (0-based) do setor do Palacio
    ll H = 0;
    vector<ll> e, a, f;
    vector<vector<int>> adj;
    vector<uint8_t> mat;  // matriz de adjacencia n x n, para testar portao em O(1)

    bool adjacente(int u, int v) const { return mat[(size_t)u * n + v] != 0; }
};

static bool le_instancia(istream& in, Instancia& I) {
    int m = 0, p = 0;
    if (!(in >> I.n >> m >> p >> I.H)) return false;
    I.p = p - 1;
    I.e.resize(I.n);
    I.a.resize(I.n);
    I.f.resize(I.n);
    for (int i = 0; i < I.n; i++) {
        if (!(in >> I.e[i] >> I.a[i] >> I.f[i])) return false;
    }
    I.adj.assign(I.n, {});
    I.mat.assign((size_t)I.n * I.n, 0);
    for (int k = 0; k < m; k++) {
        int u, v;
        if (!(in >> u >> v)) return false;
        u--;
        v--;
        if (u == v || u < 0 || v < 0 || u >= I.n || v >= I.n) continue;
        if (I.mat[(size_t)u * I.n + v]) continue;  // ignora portoes repetidos
        I.mat[(size_t)u * I.n + v] = I.mat[(size_t)v * I.n + u] = 1;
        I.adj[u].push_back(v);
        I.adj[v].push_back(u);
    }
    return true;
}

// ---------------------------------------------------------------------------
// Solucao: conjunto C de setores cultivados com estruturas auxiliares
// ---------------------------------------------------------------------------

struct Solucao {
    const Instancia* I = nullptr;
    vector<char> em;        // em[i] = 1 se i pertence a C
    vector<int> cnt;        // cnt[v] = numero de vizinhos de v em C
    vector<int> membros;    // lista dos setores de C (ordem arbitraria)
    vector<int> pos;        // pos[v] = posicao de v em membros (ou -1)
    ll E = 0;               // esplendor total
    ll A = 0;               // agua normal total
    set<pair<ll, int>, greater<pair<ll, int>>> fs;  // (f_i, i), i em C, decrescente

    explicit Solucao(const Instancia& inst)
        : I(&inst), em(inst.n, 0), cnt(inst.n, 0), pos(inst.n, -1) {}

    int tam() const { return (int)membros.size(); }

    void incluir(int v) {
        em[v] = 1;
        pos[v] = (int)membros.size();
        membros.push_back(v);
        E += I->e[v];
        A += I->a[v];
        fs.insert({I->f[v], v});
        for (int w : I->adj[v]) cnt[w]++;
    }

    void remover(int v) {
        em[v] = 0;
        int pv = pos[v], ult = membros.back();
        membros[pv] = ult;
        pos[ult] = pv;
        membros.pop_back();
        pos[v] = -1;
        E -= I->e[v];
        A -= I->a[v];
        fs.erase({I->f[v], v});
        for (int w : I->adj[v]) cnt[w]--;
    }

    // Soma dos dois maiores f de C \ {excluir} U {extra}. Use excluir = -1 e
    // extra = -1 para nao excluir nem acrescentar nada. Como f >= 0, tratar os
    // valores ausentes como 0 nao altera a soma.
    ll phi(int excluir, ll extra) const {
        ll m1 = 0, m2 = 0;
        auto ins = [&](ll x) {
            if (x > m1) {
                m2 = m1;
                m1 = x;
            } else if (x > m2) {
                m2 = x;
            }
        };
        int lidos = 0;
        for (const auto& pr : fs) {
            if (pr.second == excluir) continue;
            ins(pr.first);
            if (++lidos == 2) break;
        }
        if (extra >= 0) ins(extra);
        return m1 + m2;
    }

    // Consumo de pior caso W(C) e variacoes por movimento, todas em O(1).
    ll W() const { return A + phi(-1, -1); }
    ll W_incl(int v) const { return A + I->a[v] + phi(-1, I->f[v]); }
    ll W_rem(int u) const { return A - I->a[u] + phi(u, -1); }
    ll W_troca(int u, int v) const { return A - I->a[u] + I->a[v] + phi(u, I->f[v]); }
};

// Compara pela ordem lexicografica (E, -W): > 0 se x e melhor que y.
static int compara(const Solucao& x, const Solucao& y) {
    if (x.E != y.E) return x.E > y.E ? 1 : -1;
    ll wx = x.W(), wy = y.W();
    if (wx != wy) return wx < wy ? 1 : -1;
    return 0;
}

// ---------------------------------------------------------------------------
// Pontos de articulacao de G[C] (Hopcroft-Tarjan, versao iterativa)
// ---------------------------------------------------------------------------

struct Articulacao {
    vector<int> disc, low, par, it, pilha;
    vector<char> art;

    explicit Articulacao(int n) : disc(n, -1), low(n, 0), par(n, -1), it(n, 0), art(n, 0) {}

    // Apos a chamada, art[u] = 1 se u (membro diferente do Palacio) separa C.
    void calcula(const Solucao& S) {
        const Instancia& I = *S.I;
        for (int v : S.membros) {
            disc[v] = -1;
            art[v] = 0;
        }
        int tempo = 0;
        int raiz = I.p;
        disc[raiz] = low[raiz] = tempo++;
        par[raiz] = -1;
        it[raiz] = 0;
        pilha.clear();
        pilha.push_back(raiz);
        while (!pilha.empty()) {
            int u = pilha.back();
            if (it[u] < (int)I.adj[u].size()) {
                int v = I.adj[u][it[u]++];
                if (!S.em[v]) continue;
                if (disc[v] == -1) {
                    par[v] = u;
                    disc[v] = low[v] = tempo++;
                    it[v] = 0;
                    pilha.push_back(v);
                } else if (v != par[u]) {
                    low[u] = min(low[u], disc[v]);
                }
            } else {
                pilha.pop_back();
                int w = par[u];
                if (w != -1) {
                    low[w] = min(low[w], low[u]);
                    if (w != raiz && low[u] >= disc[w]) art[w] = 1;
                }
            }
        }
    }
};

// ---------------------------------------------------------------------------
// Parametros
// ---------------------------------------------------------------------------

struct Parametros {
    double tempo = 60.0;
    unsigned long long semente = 1;
    double amin = 0.01, amax = 0.05;
    int r = 10;
    long long max_iter = -1;
    bool melhor_troca = false;
    bool so_bl = false;
};

// ---------------------------------------------------------------------------
// ILS
// ---------------------------------------------------------------------------

class ILS {
public:
    ILS(const Instancia& inst, const Parametros& par)
        : I(inst), P(par), rng(par.semente), art(inst.n), ban(inst.n, 0), por_e(inst.n) {
        iota(por_e.begin(), por_e.end(), 0);
        stable_sort(por_e.begin(), por_e.end(), [&](int x, int y) { return I.e[x] > I.e[y]; });
        t0 = chrono::steady_clock::now();
    }

    // Executa o metodo e devolve a melhor solucao encontrada.
    Solucao executa() {
        Solucao cur = construir();
        valor_inicial = cur.E;
        busca_local(cur);
        Solucao best = cur;
        tempo_melhor = agora();

        int k = 1, sem_melhora = 0;
        while (!P.so_bl && !tempo_esgotado() && (P.max_iter < 0 || iteracoes < P.max_iter)) {
            int kmin = max(1, (int)ceil(P.amin * cur.tam()));
            int kmax = max(kmin, (int)ceil(P.amax * cur.tam()));
            k = min(max(k, kmin), kmax);

            Solucao cand = cur;
            perturba(cand, k);
            busca_local(cand);
            iteracoes++;

            if (compara(cand, cur) >= 0) cur = cand;
            if (compara(cand, best) > 0) {
                best = cand;
                tempo_melhor = agora();
                iter_melhor = iteracoes;
                k = kmin;
                sem_melhora = 0;
            } else if (++sem_melhora >= P.r) {
                k = min(k + 1, kmax);
                sem_melhora = 0;
            }
        }
        tempo_total = agora();
        return best;
    }

    ll valor_inicial = 0;
    long long iteracoes = 0, iter_melhor = 0;
    double tempo_melhor = 0, tempo_total = 0;

private:
    const Instancia& I;
    const Parametros& P;
    mt19937_64 rng;
    Articulacao art;
    vector<int> ban;       // ban[v] == carimbo: v removido na perturbacao corrente
    int carimbo = 0;
    vector<int> por_e;     // setores em ordem nao crescente de esplendor
    chrono::steady_clock::time_point t0;

    double agora() const {
        return chrono::duration<double>(chrono::steady_clock::now() - t0).count();
    }
    bool tempo_esgotado() const { return agora() >= P.tempo; }
    int sorteia(int n) { return (int)(rng() % (unsigned long long)n); }

    // ---- Construcao gulosa ------------------------------------------------
    // Razao e_v / delta_v com delta_v = aumento real de W; delta_v = 0 conta
    // como razao infinita. Compara por multiplicacao cruzada (inteiros).
    static bool razao_melhor(ll e1, ll d1, ll e2, ll d2) {
        if (d1 == 0 || d2 == 0) {
            if (d1 == 0 && d2 != 0) return true;
            if (d2 == 0 && d1 != 0) return false;
            return e1 > e2;
        }
        ll l = e1 * d2, r = e2 * d1;
        if (l != r) return l > r;
        return e1 > e2;
    }

    Solucao construir() {
        Solucao S(I);
        S.incluir(I.p);
        while (true) {
            ll w0 = S.W();
            int bv = -1;
            ll be = 0, bd = 0;
            for (int v = 0; v < I.n; v++) {
                if (S.em[v] || S.cnt[v] == 0 || I.e[v] <= 0) continue;
                ll wn = S.W_incl(v);
                if (wn > I.H) continue;
                ll d = wn - w0;
                if (bv < 0 || razao_melhor(I.e[v], d, be, bd)) {
                    bv = v;
                    be = I.e[v];
                    bd = d;
                }
            }
            if (bv < 0) break;
            S.incluir(bv);
        }
        return S;
    }

    // ---- Busca local ------------------------------------------------------
    // Melhor adicao: maior e_v, empate pelo menor W resultante.
    int melhor_adicao(const Solucao& S) const {
        int bv = -1;
        ll be = 0, bw = 0;
        for (int v = 0; v < I.n; v++) {
            if (S.em[v] || S.cnt[v] == 0 || I.e[v] <= 0) continue;
            ll wn = S.W_incl(v);
            if (wn > I.H) continue;
            if (bv < 0 || I.e[v] > be || (I.e[v] == be && wn < bw)) {
                bv = v;
                be = I.e[v];
                bw = wn;
            }
        }
        return bv;
    }

    // Remocao que libera agua sem perder esplendor (so ocorre com e_u = 0).
    int remocao_melhorante(const Solucao& S) const {
        ll w0 = S.W();
        for (int u : S.membros) {
            if (u == I.p || art.art[u] || I.e[u] != 0) continue;
            if (S.W_rem(u) < w0) return u;
        }
        return -1;
    }

    // Substituicao de u (nao articulacao) por v (com vizinho em C \ {u}).
    // Primeira melhora (padrao) ou melhor melhora (--melhor-troca).
    bool troca(Solucao& S) {
        ll w0 = S.W();
        vector<int> ordem = S.membros;
        shuffle(ordem.begin(), ordem.end(), rng);
        int bu = -1, bv = -1;
        ll bdE = 0, bw = 0;
        for (int u : ordem) {
            if (u == I.p || art.art[u]) continue;
            for (int v : por_e) {
                if (I.e[v] < I.e[u]) break;
                if (S.em[v]) continue;
                if (S.cnt[v] - (I.adjacente(u, v) ? 1 : 0) < 1) continue;
                ll wn = S.W_troca(u, v);
                if (wn > I.H) continue;
                ll dE = I.e[v] - I.e[u];
                if (!(dE > 0 || (dE == 0 && wn < w0))) continue;
                if (!P.melhor_troca) {
                    S.remover(u);
                    S.incluir(v);
                    return true;
                }
                if (bu < 0 || dE > bdE || (dE == bdE && wn < bw)) {
                    bu = u;
                    bv = v;
                    bdE = dE;
                    bw = wn;
                }
            }
        }
        if (bu >= 0) {
            S.remover(bu);
            S.incluir(bv);
            return true;
        }
        return false;
    }

    void busca_local(Solucao& S) {
        bool art_ok = false;
        while (!tempo_esgotado()) {
            while (true) {  // 1. adicoes
                int v = melhor_adicao(S);
                if (v < 0) break;
                S.incluir(v);
                art_ok = false;
            }
            if (!art_ok) {
                art.calcula(S);
                art_ok = true;
            }
            int u = remocao_melhorante(S);  // 2. remocoes
            if (u >= 0) {
                S.remover(u);
                art_ok = false;
                continue;
            }
            if (troca(S)) {  // 3. substituicoes
                art_ok = false;
                continue;
            }
            break;  // nenhum vizinho melhora: otimo local
        }
    }

    // ---- Perturbacao ------------------------------------------------------
    // k remocoes de setores que nao sao pontos de articulacao (a conexidade e
    // preservada por construcao), seguidas de reenchimento aleatorio sem
    // reinserir os setores removidos.
    void perturba(Solucao& S, int k) {
        carimbo++;
        vector<int> cand;
        for (int i = 0; i < k; i++) {
            art.calcula(S);
            cand.clear();
            for (int u : S.membros) {
                if (u != I.p && !art.art[u]) cand.push_back(u);
            }
            if (cand.empty()) break;
            int u = cand[sorteia((int)cand.size())];
            S.remover(u);
            ban[u] = carimbo;
        }
        while (true) {
            cand.clear();
            for (int v = 0; v < I.n; v++) {
                if (S.em[v] || S.cnt[v] == 0 || I.e[v] <= 0 || ban[v] == carimbo) continue;
                if (S.W_incl(v) <= I.H) cand.push_back(v);
            }
            if (cand.empty()) break;
            S.incluir(cand[sorteia((int)cand.size())]);
        }
    }
};

// ---------------------------------------------------------------------------
// Principal
// ---------------------------------------------------------------------------

static void uso(const char* prog) {
    fprintf(stderr,
            "Uso: %s <arquivo_saida> [--tempo T] [--semente S] [--amin A] [--amax A] [--r R]\n"
            "          [--iter N] [--melhor-troca] [--so-bl] < instancia.dat\n",
            prog);
}

int main(int argc, char** argv) {
    if (argc < 2) {
        uso(argv[0]);
        return 1;
    }
    string arq_saida = argv[1];
    Parametros P;
    for (int i = 2; i < argc; i++) {
        string o = argv[i];
        auto prox = [&]() -> const char* {
            if (i + 1 >= argc) {
                fprintf(stderr, "Falta valor para %s\n", o.c_str());
                exit(1);
            }
            return argv[++i];
        };
        if (o == "--tempo") P.tempo = atof(prox());
        else if (o == "--semente") P.semente = strtoull(prox(), nullptr, 10);
        else if (o == "--amin") P.amin = atof(prox());
        else if (o == "--amax") P.amax = atof(prox());
        else if (o == "--r") P.r = atoi(prox());
        else if (o == "--iter") P.max_iter = atoll(prox());
        else if (o == "--melhor-troca") P.melhor_troca = true;
        else if (o == "--so-bl") P.so_bl = true;
        else {
            fprintf(stderr, "Opcao desconhecida: %s\n", o.c_str());
            uso(argv[0]);
            return 1;
        }
    }

    ios::sync_with_stdio(false);
    Instancia I;
    if (!le_instancia(cin, I)) {
        fprintf(stderr, "Erro ao ler a instancia da entrada padrao.\n");
        return 1;
    }
    if (I.a[I.p] + I.f[I.p] > I.H) {
        fprintf(stderr, "Instancia sem solucao: o Palacio sozinho excede a capacidade.\n");
        return 1;
    }

    ILS ils(I, P);
    Solucao best = ils.executa();

    vector<int> setores = best.membros;
    sort(setores.begin(), setores.end());
    ostringstream os;
    os << "# semente " << P.semente << "\n";
    os << "# tempo_limite_s " << P.tempo << "\n";
    os << "# amin " << P.amin << " amax " << P.amax << " r " << P.r << "\n";
    os << "# SI " << ils.valor_inicial << "\n";
    os << "# iteracoes " << ils.iteracoes << "\n";
    os << "# iteracao_melhor " << ils.iter_melhor << "\n";
    os << "# tempo_melhor_s " << ils.tempo_melhor << "\n";
    os << "# tempo_total_s " << ils.tempo_total << "\n";
    os << "valor " << best.E << "\n";
    os << "setores " << setores.size() << "\n";
    for (size_t i = 0; i < setores.size(); i++) os << (i ? " " : "") << setores[i] + 1;
    os << "\n";

    cout << os.str();
    ofstream fout(arq_saida);
    if (!fout) {
        fprintf(stderr, "Nao foi possivel gravar %s\n", arq_saida.c_str());
        return 1;
    }
    fout << os.str();
    return 0;
}
