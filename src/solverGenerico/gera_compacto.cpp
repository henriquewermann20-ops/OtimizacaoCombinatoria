
#include "instancia.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace std;

string x(int i) {
    return "x_" + to_string(i + 1);
}

string z(int i, int j) {
    return "z_" + to_string(i + 1) + "_" + to_string(j + 1);
}

string mu(int i) {
    return "mu_" + to_string(i + 1);
}

string d(int i) {
    return "d_" + to_string(i + 1);
}

void escrever_termo(ostream& out, long long coef, const string& variavel, bool& primeiro) {
    if (coef == 0) return;

    if (primeiro) {
        if (coef < 0) out << " - ";
        else out << " ";
    } else {
        if (coef < 0) out << " - ";
        else out << " + ";
    }

    out << llabs(coef) << " " << variavel;
    primeiro = false;
}

// Escreve o modelo
void gerar_modelo(const Instancia& inst, ostream& out) {
    const int n = inst.n;
    const int p = inst.palacio;
    const int M = n;

    // Funcao objetivo: Maximizar soma(e_i * x_i)

    out << "Maximize\n";
    out << " obj:";

    bool primeiro = true;

    for (int i = 0; i < n; i++) {
        escrever_termo(
            out,
            inst.setores[i].esplendor,
            x(i),
            primeiro
        );
    }

    if (primeiro) out << " 0";

    out << "\n\nSubject To\n";

    // Variavel auxiliar: w = soma(a_i * x_i)
    out << " agua_base: w";

    for (int i = 0; i < n; i++) {
        escrever_termo(
            out,
            -inst.setores[i].agua,
            x(i),
            primeiro = false
        );
    }

    out << " = 0\n";

    // Restricoes 1 e 1a em forma compacta (pior caso com no maximo dois
    // setores em florescimento caprichoso, via dualidade):
    //   w + 2*lambda + soma(mu_i) <= H
    //   mu_i + lambda - f_i*x_i >= 0,  mu_i >= 0, lambda >= 0
    // Equivale a w + (soma dos dois maiores f_i entre os cultivados) <= H
    // usando O(n) restricoes em vez de O(n^2).

    out << " cap: w + 2 lambda";
    for (int i = 0; i < n; i++) {
        out << " + " << mu(i);
    }
    out << " <= " << inst.capacidade << "\n";

    for (int i = 0; i < n; i++) {
        out << " rmu_" << i + 1 << ": " << mu(i) << " + lambda";
        escrever_termo(out, -inst.setores[i].agua_c, x(i), primeiro = false);
        out << " >= 0\n";
    }

    // Restricao 2 escolhe palacio

    out << " palacio: " << x(p) << " = 1\n";

    // Restricao 3
    // soma_j z_ij = x_i, para i != p

    for (int i = 0; i < n; i++) {
        if (i == p) continue;

        out << " r3_" << i + 1 << ":";

        primeiro = true;

        // Considera apenas setores conectados
        for (int j : inst.adj[i]) {
            escrever_termo(out, 1, z(i, j), primeiro);
        }

        escrever_termo(out, -1, x(i), primeiro);

        out << " = 0\n";
    }

    // Restricao 5
    // z_ij <= x_j, apenas para conexoes existentes

    for (int i = 0; i < n; i++) {
        if (i == p) continue;

        for (int j : inst.adj[i]) {
            out << " r5_" << i + 1
                << "_" << j + 1 << ": "
                << z(i, j) << " - " << x(j)
                << " <= 0\n";
        }
    }

    // Restricoes 7 e 8
    // Apenas para conexoes existentes

    for (int i = 0; i < n; i++) {
        if (i == p) continue;

        for (int j : inst.adj[i]) {
            //7 d_i - d_j - M*z_ij >= 1-M
            out << " r7_" << i + 1 << "_" << j + 1
                << ": " << d(i) << " - " << d(j)
                << " - " << M << " " << z(i, j)
                << " >= " << 1 - M << "\n";

            //8 d_i - d_j + M*z_ij <= 1+M
            out << " r8_" << i + 1 << "_" << j + 1
                << ": " << d(i) << " - " << d(j)
                << " + " << M << " " << z(i, j)
                << " <= " << 1 + M << "\n";
        }
    }

    // Restricao 9
    // d_i >= 0, para todo i

    for (int i = 0; i < n; i++) {
        out << " r9_" << i + 1
            << ": " << d(i) << " >= 0\n";
    }

    // Restricao 10
    // d_i <= n-1, para todo i

    for (int i = 0; i < n; i++) {
        out << " r10_" << i + 1
            << ": " << d(i) << " <= " << n - 1 << "\n";
    }

    // Restricao 11
    // d_p = 0

    out << " dist_p: " << d(p) << " = 0\n";

    // Restricao 12
    // d_i >= x_i, para i != p

    for (int i = 0; i < n; i++) {
        if (i == p) continue;

        out << " r12_" << i + 1
            << ": " << d(i) << " - " << x(i)
            << " >= 0\n";
    }

    // Restricoes 13 e 14 variaveis binarias

    out << "\nBinary\n";

    for (int i = 0; i < n; i++) {
        out << " " << x(i) << "\n";
    }

    // Cria z apenas para conexoes existentes
    for (int i = 0; i < n; i++) {
        if (i == p) continue;

        for (int j : inst.adj[i]) {
            out << " " << z(i, j) << "\n";
        }
    }

    // Restricao 15 profundidades

    out << "\nGenerals\n";

    for (int i = 0; i < n; i++) {
        out << " " << d(i) << "\n";
    }

    // w, lambda e mu_i sao continuas, com limite inferior 0 por padrao

    out << "\nEnd\n";
}

int main(int argc, char* argv[]) {
    try {
        if (argc < 2) {
            cerr << "Uso: gerar_modelo <instancia.dat> [modelo.lp]\n";
            return 1;
        }

        ifstream entrada(argv[1]);

        if (!entrada) {
            throw runtime_error(
                "Nao foi possivel abrir a instancia."
            );
        }

        string nome_saida =
            (argc >= 3) ? argv[2] : "modelo.lp";

        Instancia inst = le_instancia(entrada);

        ofstream saida(nome_saida);

        if (!saida) {
            throw runtime_error(
                "Nao foi possivel criar o arquivo LP."
            );
        }

        gerar_modelo(inst, saida);

        saida.close();

        cout << "Modelo gerado: " << nome_saida << "\n";
        cout << "Setores: " << inst.n << "\n";
        cout << "Conexoes: " << inst.m << "\n";
        cout << "Variaveis x: " << inst.n << "\n";

        // Conta apenas as variaveis z criadas
        long long total_z = 0;
        for (int i = 0; i < inst.n; i++) {
            if (i == inst.palacio) continue;
            total_z += inst.adj[i].size();
        }

        cout << "Variaveis z: " << total_z << "\n";
        cout << "Variaveis d: " << inst.n << "\n";

    } catch (const exception& e) {
        cerr << "Erro: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
