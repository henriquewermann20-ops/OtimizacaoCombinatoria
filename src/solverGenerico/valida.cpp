// valida.cpp
//
// Validador independente de solucoes do JIFC.
//
// Uso:
//   ./valida <instancia.dat> <solucao> [--scip]
//
// Sem --scip, a solucao esta no formato do ils_jifc: linhas '#' sao
// comentarios, depois "valor V", "setores K" e os K setores (1..n).
// Com --scip, a solucao e um arquivo .sol do SCIP: os setores cultivados sao
// as variaveis "x_i" com valor 1.
//
// Confere: Palacio em C, setores validos e sem repeticao, conexidade de G[C],
// capacidade W(C) = soma a_i + dois maiores f_i <= H e, se houver, o valor
// declarado. Imprime "OK" e o esplendor, ou "INVALIDA: motivo". Codigo de
// saida 0 se valida, 1 caso contrario.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace std;
using ll = long long;

static int invalida(const string& motivo) {
    printf("INVALIDA: %s\n", motivo.c_str());
    return 1;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        fprintf(stderr, "Uso: %s <instancia.dat> <solucao> [--scip]\n", argv[0]);
        return 2;
    }
    bool scip = argc >= 4 && string(argv[3]) == "--scip";

    ifstream fi(argv[1]);
    int n, m, p;
    ll H;
    if (!(fi >> n >> m >> p >> H)) return invalida("instancia ilegivel");
    p--;
    vector<ll> e(n), a(n), f(n);
    for (int i = 0; i < n; i++) fi >> e[i] >> a[i] >> f[i];
    vector<vector<int>> adj(n);
    for (int k = 0; k < m; k++) {
        int u, v;
        fi >> u >> v;
        u--;
        v--;
        if (u == v) continue;
        adj[u].push_back(v);
        adj[v].push_back(u);
    }

    ifstream fs(argv[2]);
    if (!fs) return invalida("arquivo de solucao nao encontrado");
    vector<int> setores;
    bool tem_valor = false;
    ll valor_decl = 0;
    string linha;
    if (scip) {
        while (getline(fs, linha)) {
            if (!linha.empty() && linha.back() == '\r') linha.pop_back();
            if (linha.rfind("x_", 0) != 0) continue;
            istringstream ls(linha);
            string nome;
            double val;
            ls >> nome >> val;
            if (val > 0.5) setores.push_back(atoi(nome.c_str() + 2));
        }
    } else {
        int k = -1;
        while (getline(fs, linha)) {
            if (!linha.empty() && linha.back() == '\r') linha.pop_back();
            if (linha.empty() || linha[0] == '#') continue;
            istringstream ls(linha);
            string chave;
            ls >> chave;
            if (chave == "valor") {
                ls >> valor_decl;
                tem_valor = true;
            } else if (chave == "setores") {
                ls >> k;
            } else {
                istringstream nums(linha);
                int s;
                while (nums >> s) setores.push_back(s);
            }
        }
        if (k >= 0 && k != (int)setores.size()) return invalida("quantidade de setores difere do declarado");
    }

    vector<char> em(n, 0);
    for (int s : setores) {
        if (s < 1 || s > n) return invalida("setor fora do intervalo: " + to_string(s));
        if (em[s - 1]) return invalida("setor repetido: " + to_string(s));
        em[s - 1] = 1;
    }
    if (!em[p]) return invalida("o Palacio nao esta na solucao");

    vector<char> vis(n, 0);
    vector<int> pilha = {p};
    vis[p] = 1;
    int alcancados = 0;
    while (!pilha.empty()) {
        int u = pilha.back();
        pilha.pop_back();
        alcancados++;
        for (int v : adj[u]) {
            if (em[v] && !vis[v]) {
                vis[v] = 1;
                pilha.push_back(v);
            }
        }
    }
    if (alcancados != (int)setores.size()) return invalida("setores nao conexos ao Palacio");

    ll E = 0, A = 0;
    vector<ll> fs_sel;
    for (int s : setores) {
        E += e[s - 1];
        A += a[s - 1];
        fs_sel.push_back(f[s - 1]);
    }
    sort(fs_sel.rbegin(), fs_sel.rend());
    ll phi = 0;
    for (size_t i = 0; i < fs_sel.size() && i < 2; i++) phi += fs_sel[i];
    ll W = A + phi;
    if (W > H) return invalida("capacidade excedida: W = " + to_string(W) + " > H = " + to_string(H));
    if (tem_valor && valor_decl != E)
        return invalida("valor declarado " + to_string(valor_decl) + " difere do calculado " + to_string(E));

    printf("OK valor=%lld setores=%zu W=%lld H=%lld\n", E, setores.size(), W, H);
    return 0;
}
