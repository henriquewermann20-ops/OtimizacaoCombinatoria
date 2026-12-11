
#ifndef INSTANCIA_HPP
#define INSTANCIA_HPP

#include <iostream>
#include <vector>
#include <stdexcept>

using namespace std;

struct Setor {
    int esplendor;
    int agua;
    int agua_c;
};

struct Instancia {
    int n;
    int m;
    int palacio;
    int capacidade;

    vector<Setor> setores;
    vector<vector<int>> adj;
};

Instancia le_instancia(istream& entrada) {
    Instancia inst;

    if (!(entrada >> inst.n
                  >> inst.m
                  >> inst.palacio
                  >> inst.capacidade)) {
        throw runtime_error("Erro ao ler o cabecalho.");
    }

    if (inst.n <= 0 || inst.m < 0) {
        throw runtime_error("Quantidade de setores ou conexoes invalida.");
    }

    inst.palacio--;

    if (inst.palacio < 0 || inst.palacio >= inst.n) {
        throw runtime_error("Identificador do palacio invalido.");
    }

    inst.setores.resize(inst.n);

    for (int i = 0; i < inst.n; i++) {
        if (!(entrada >> inst.setores[i].esplendor
                      >> inst.setores[i].agua
                      >> inst.setores[i].agua_c)) {
            throw runtime_error("Erro ao ler os setores.");
        }
    }

    inst.adj.resize(inst.n);

    for (int i = 0; i < inst.m; i++) {
        int u, v;

        if (!(entrada >> u >> v)) {
            throw runtime_error("Erro ao ler as conexoes.");
        }

        u--;
        v--;

        if (u < 0 || u >= inst.n || v < 0 || v >= inst.n) {
            throw runtime_error("Conexao com setor inexistente.");
        }

        if (u == v) {
            throw runtime_error("Conexao de um setor com ele mesmo.");
        }

        inst.adj[u].push_back(v);
        inst.adj[v].push_back(u);
    }

    return inst;
}

#endif
