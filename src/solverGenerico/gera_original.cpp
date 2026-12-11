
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

// Escreve a soma de consumo basico soma(a_i * x_i)
void escrever_agua_base(const Instancia& inst, ostream& out, bool& primeiro) {
    for (int i = 0; i < inst.n; i++) {
        escrever_termo(out, inst.setores[i].agua, x(i), primeiro);
    }
}

// Escreve o modelo
void gerar_modelo(const Instancia& inst, ostream& out) {
    const int n = inst.n;
    const int p = inst.palacio;
    const int M = n;

    // Matriz que indica a existencia de portao
    // y[i][j] = 1 se existe portao entre i e j
    vector<vector<bool>> y(n, vector<bool>(n, false));

    for (int i = 0; i < n; i++) {
        for (int j : inst.adj[i]) {
            y[i][j] = true;
        }
    }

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

    
    // Restricao 1
    // soma(a_i*x_i) + f_k*x_k + f_j*x_j <= A, para todo k < j

    for (int k = 0; k < n; k++) {
        for (int j = k + 1; j < n; j++) {
            out << " r1_" << k + 1 << "_" << j + 1 << ":";

            primeiro = true;
            escrever_agua_base(inst, out, primeiro);

            escrever_termo(
                out,
                inst.setores[k].agua_c,
                x(k),
                primeiro
            );

            escrever_termo(
                out,
                inst.setores[j].agua_c,
                x(j),
                primeiro
            );

            if (primeiro) out << " 0";

            out << " <= " << inst.capacidade << "\n";
        }
    }

    // Restricao 1a
    // soma(a_i*x_i) + f_k*x_k <= A
    // para todo k

    for (int k = 0; k < n; k++) {
        out << " r1a_" << k + 1 << ":";

        primeiro = true;
        escrever_agua_base(inst, out, primeiro);

        escrever_termo(
            out,
            inst.setores[k].agua_c,
            x(k),
            primeiro
        );

        if (primeiro) out << " 0";

        out << " <= " << inst.capacidade << "\n";
    }

    // Restricao 2 escolhe palacio

    out << " palacio: " << x(p) << " = 1\n";

    // Restricao 3
    // soma_j z_ij = x_i, para i != p

    for (int i = 0; i < n; i++) {
        if (i == p) continue;

        out << " r3_" << i + 1 << ":";

        primeiro = true;

        for (int j = 0; j < n; j++) {
            escrever_termo(out, 1, z(i, j), primeiro);
        }

        escrever_termo(out, -1, x(i), primeiro);

        out << " = 0\n";
    }

    // Restricao 4
    // z_ij <= y_ij, para todos i,j

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            out << " r4_" << i + 1 << "_" << j + 1
                << ": " << z(i, j)
                << " <= " << (y[i][j] ? 1 : 0) << "\n";
        }
    }

    // Restricao 5
    // z_ij <= x_j, para todos i,j

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            out << " r5_" << i + 1
                << "_" << j + 1 << ": "
                << z(i, j) << " - " << x(j)
                << " <= 0\n";
        }
    }

    // Restricao 6
    // z_pj = 0, para todo j

    for (int j = 0; j < n; j++) {
        out << " p_sem_pred_" << j + 1
            << ": " << z(p, j) << " = 0\n";
    }

    // Restricoes 7 e 8
    // d_i >= d_j + 1 - M(1-z_ij)
    // d_i <= d_j + 1 + M(1-z_ij)
    // para i != p e todo j

    for (int i = 0; i < n; i++) {
        if (i == p) continue;

        for (int j = 0; j < n; j++) {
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

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            out << " " << z(i, j) << "\n";
        }
    }

    // Restricao 15 profundidades 

    out << "\nGenerals\n";

    for (int i = 0; i < n; i++) {
        out << " " << d(i) << "\n";
    }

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
        cout << "Variaveis z: "
             << static_cast<long long>(inst.n) * inst.n << "\n";
        cout << "Variaveis d: " << inst.n << "\n";

    } catch (const exception& e) {
        cerr << "Erro: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
