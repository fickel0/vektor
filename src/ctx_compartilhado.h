#ifndef CTX_COMPARTILHADO_H
#define CTX_COMPARTILHADO_H

#include <threads.h>
#include "vetor.h"

typedef struct {
    mtx_t mutex;
    Vetor *vetores;

    char const *const *const cor_chaves;
    const size_t num_cores;

    char* caminho_load_inicial;

    int tela_largura, tela_altura;
    cnd_t sinal_tela;
    bool graficos_sujos;

    bool mostrar_texto_vetores;

    bool deve_encerrar; // Definir como true para encerrar o programa
} CtxCompart;

#endif // CTX_COMPARTILHADO_H
