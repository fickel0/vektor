#include "vetor.h"
#include <string.h>
#include <stdlib.h>

void insere_vetor_frente(
	char *nome,
	Cartesiano valor,
	char const *cor_chave,
	bool salvar_polar,
	Vetor **inicio
) {
	Vetor *vetor = (Vetor *)malloc(sizeof(Vetor));

	strncpy(vetor->nome, nome, NOME_TAMANHO_MAX - 1);
	vetor->nome[NOME_TAMANHO_MAX - 1] = '\0'; // Pra ter certeza
	vetor->valor = valor;
	vetor->cor_chave = cor_chave;
	vetor->salvar_polar = salvar_polar;

	if(*inicio != NULL) {
		(*inicio)->ant = vetor;
	}
	vetor->ant = NULL;
	vetor->prox = *inicio;
	*inicio = vetor;
}

void remove_vetor(Vetor *vetor, Vetor **inicio)
{
    if(vetor == NULL || *inicio == NULL) {
        return;
    }

    if(vetor == *inicio) {
        *inicio = vetor->prox;
    }
    if(vetor->ant != NULL) {
        vetor->ant->prox = vetor->prox;
    }
    if(vetor->prox != NULL) {
        vetor->prox->ant = vetor->ant;
    }
    free(vetor);
}

Vetor* acha_vetor(char *nome, Vetor const *inicio)
{
	for (Vetor const* vetor = inicio; vetor != NULL; vetor = vetor->prox) {
		if (strcmp(vetor->nome, nome) == 0) {
			return (Vetor *)vetor;
		}
	}
	return NULL;
}

void limpa_vetores(Vetor **inicio)
{
    Vetor *atual = *inicio;
    while (atual != NULL) {
        Vetor *proximo = atual->prox;
        free(atual);
        atual = proximo;
    }
    *inicio = NULL;
}

Cartesiano calcula_resultante(Vetor const *inicio)
{
	Cartesiano resultante = { 0 };
	for (Vetor const *vetor = inicio; vetor != NULL; vetor = vetor->prox) {
		resultante.x += vetor->valor.x;
		resultante.y += vetor->valor.y;
	}

	return resultante;
}
