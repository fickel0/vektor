#ifndef VETOR_H
#define VETOR_H

#include <stdbool.h>
#include "vektor.h"

typedef struct {
	double x, y;
} Cartesiano;

typedef struct Vetor {
	char nome[NOME_TAMANHO_MAX];
	Cartesiano valor;
	char const *cor_chave;
	bool salvar_polar; // Para depois salvar no mesmo formato

	struct Vetor *prox;
	struct Vetor *ant;
} Vetor;

void insere_vetor_frente(
	char *nome,
	Cartesiano valor,
	char const *cor_chave,
	bool salvar_polar,
	Vetor **inicio
);
void remove_vetor(Vetor *vetor, Vetor **inicio);
Vetor* acha_vetor(char *nome, Vetor const *inicio);
void limpa_vetores(Vetor **inicio);
Cartesiano calcula_resultante(Vetor const *inicio);

#endif // VETOR_H
