#include "vetor.h"
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER

#include <stdio.h>
#define _USE_MATH_DEFINES
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "ctx_compartilhado.h"

typedef void (*comando_func_t)(int argc, char **argv, int indice_cmd, CtxCompart* ctx);
typedef struct {
    char *nome;
    comando_func_t exec;
    char *help;
	char *formato;
} Comando;

int thread_comando_main(void *arg);
static bool trata_linha(FILE* stream, CtxCompart* ctx);
static void processa_arquivo(char* caminho, CtxCompart* ctx);

static void exec_set(int argc, char **argv, int indice_cmd, CtxCompart* ctx);
static void exec_del(int argc, char **argv, int indice_cmd, CtxCompart* ctx);
static void imprime_vetor(Vetor const *vetor);
static void exec_print(int argc, char **argv, int indice_cmd, CtxCompart* ctx);
static void exec_load(int argc, char **argv, int indice_cmd, CtxCompart* ctx);
static void exec_save(int argc, char **argv, int indice_cmd, CtxCompart* ctx);
static void exec_help(int argc, char **argv, int indice_cmd, CtxCompart* ctx);
static void exec_quit(int argc, char **argv, int indice_cmd, CtxCompart* ctx);
static void exec_meta_color(int argc, char **argv, int indice_cmd, CtxCompart* ctx);
static void exec_meta_window(int argc, char **argv, int indice_cmd, CtxCompart* ctx);
static void exec_meta_label(int argc, char **argv, int indice_cmd, CtxCompart* ctx);

static const Comando k_comandos[] = {
	{ "set", exec_set, "Cria ou atualiza um vetor", "set {nome} {x},{y} | set {nome} {magnitude}<{angulo}" },
	{ "del", exec_del, "Remove um vetor", "del {nome}|*" },
	{ "print", exec_print, "Imprime as informações de um vetor", "print {nome}|*" },
    { "load", exec_load, "Carrega um arquivo já existente", "load {caminho}" },
	{ "save", exec_save, "Salva suas mudanças em um arquivo", "save {caminho}" },
	{ "help", exec_help, "Exibe esta lista de comandos", "help" },
	{ "quit", exec_quit, "Encerra o programa", "quit" },
	{ "$color", exec_meta_color, "Define a cor do próximo vetor criado", "$color red|green|blue|yellow|orange|pink|purple|brown|gray" },
	{ "$window", exec_meta_window, "Ajusta o tamanho da janela ou a abre, caso esteja fechada", "$window {largura} {altura} | $window" },
	{ "$label", exec_meta_label, "Alterna a exibição dos rótulos dos vetores", "$label on|off" }
};
static const size_t k_num_comandos = (sizeof(k_comandos)/sizeof(Comando));
static int s_indice_cor_atual = 0;

int thread_comando_main(void *arg)
{
	CtxCompart *ctx = (CtxCompart*)arg;

	printf(INTRODUCAO);

	if(
		// Não precisa do mutex aqui porque ctx->caminho_load_inicial só é definido uma vez no começo da execução
		ctx->caminho_load_inicial != NULL
	) {
		processa_arquivo(ctx->caminho_load_inicial, ctx);
	}

	bool deve_encerrar;
	do {
		printf(SIMBOLO_ENTRADA);
		mtx_lock(&ctx->mutex);
			deve_encerrar = ctx->deve_encerrar;
		mtx_unlock(&ctx->mutex);
	} while(
		trata_linha(stdin, ctx) &&
		!deve_encerrar
	);

	return 0;
}

static bool trata_linha(FILE* arquivo, CtxCompart* ctx)
{
	static char linha[COMANDO_TAMANHO_MAX];

	// Lê uma linha do arquivo
	if (!fgets(linha, sizeof(linha), arquivo)) return false;
	size_t linha_tam = strlen(linha);
	if (linha_tam > 0 && linha[linha_tam - 1] != '\n' && !feof(arquivo)) {
		printf("Comando muito longo. Máximo de %d caracteres\n", COMANDO_TAMANHO_MAX - 2);
		int c;
		while ((c = fgetc(arquivo)) != '\n' && c != EOF);
		return true;
	}

	// Ignora comentários após o #
	char *inicio_comentario;
	if((inicio_comentario = strchr(linha, '#')) != NULL) {
  		*inicio_comentario = '\0';
   	} else {
        linha[strcspn(linha, "\r\n")] = '\0';
    }

	// Separa os tokens
	char *tokens[COMANDO_TOKENS_MAX];
	int tokens_num = 0;
	char *tok = strtok(linha, " "); // Não é thread safe, então só usar nesta thread
	while (tok && tokens_num < COMANDO_TOKENS_MAX) {
		tokens[tokens_num] = tok;
		++tokens_num;
		tok = strtok(NULL, " ");
	}
	if(tok != NULL) {
		printf("Símbolo inesperado: \"%s\"\n", tok);
	}
	if(tokens_num == 0) {
		return true;
	}

	// Procura comando pelo nome e executa
	for(int i = 0; i < k_num_comandos; ++i) {
		const Comando* comando = &k_comandos[i];
		if(strcmp(tokens[0], comando->nome) == 0) {
			comando->exec(tokens_num, tokens, i, ctx);
			return true;
		}
	}

	printf("Comando desconhecido: \"%s\". Digite \"help\" para obter ajuda\n", tokens[0]);

	return true;
}

static void processa_arquivo(char* caminho, CtxCompart* ctx)
{
	FILE* arq = fopen(caminho, "r");
	if (arq == NULL) {
        printf("Erro ao abrir arquivo\n");
        return;
	}
	while(trata_linha(arq, ctx) && !ctx->deve_encerrar); // Trata todas as linhas do arquivo
	fclose(arq);
}

static inline void print_formato(int indice_cmd)
{
	fputs("Formato: ", stdout);
	fputs(k_comandos[indice_cmd].formato, stdout);
	fputs("\n", stdout);
}

static void exec_set(int argc, char **argv, int indice_cmd, CtxCompart* ctx)
{
	if(argc != 3) {
		print_formato(indice_cmd);
		return;
	}

	char *nome_vetor = argv[1];
	if(strcmp(nome_vetor, "*") == 0) {
		printf("Nome inválido\n"); // Reservado para deletar/printar todos os vetores
		return;
	}
	char *coords = argv[2];
	Cartesiano valor = { 0 };
	bool criado_como_polar = false;

	{
		double primeiro_double, segundo_double;
		int indice_fim_leitura = 0;
		if (
			// Tenta ler {x},{y}
			sscanf(coords, "%lg,%lg%n", &primeiro_double, &segundo_double, &indice_fim_leitura) == 2
			// Verifica se toda a string foi consumida, para evitar casos como "3,4abc"
			&& coords[indice_fim_leitura] == '\0'
		) {
			valor.x = primeiro_double;
			valor.y = segundo_double;
		} else if(
			// Tenta ler {magnitude}<{ângulo}
			sscanf(coords, "%lg<%lg%n", &primeiro_double, &segundo_double, &indice_fim_leitura) == 2
			&& coords[indice_fim_leitura] == '\0'
		) {
			// Calcula componentes x e y a partir de magnitude e ângulo
			valor.x = primeiro_double * cos(segundo_double / 180.0 * M_PI);
			valor.y = primeiro_double * sin(segundo_double / 180.0 * M_PI);
			criado_como_polar = true;
		} else {
			print_formato(indice_cmd);
			return;
		}
	}
	valor.x = limita_precisao(valor.x);
	valor.y = limita_precisao(valor.y);

	mtx_lock(&ctx->mutex);
		Vetor* vetor = acha_vetor(nome_vetor, ctx->vetores);
		if(vetor == NULL) { // Se não existe vetor com esse nome, cria
			insere_vetor_frente(
				nome_vetor,
				valor,
				ctx->cor_chaves[s_indice_cor_atual],
				criado_como_polar,
				&ctx->vetores
			);
			++s_indice_cor_atual;
			s_indice_cor_atual %= ctx->num_cores - 1; // -1 para excluir o "black", que é a cor do resultante
		} else { // Se já existe, atualiza
			vetor->valor = valor;
		}
		ctx->graficos_sujos = true;
	mtx_unlock(&ctx->mutex);
}

static void exec_del(int argc, char **argv, int indice_cmd, CtxCompart* ctx)
{
	if(argc != 2) {
		print_formato(indice_cmd);
		return;
	}

	char *nome_vetor = argv[1];
	if(strcmp(nome_vetor, "*") == 0) { // Deleta todos os vetores
		mtx_lock(&ctx->mutex);
			limpa_vetores(&ctx->vetores);
			ctx->graficos_sujos = true;
		mtx_unlock(&ctx->mutex);
		return;
	}

	mtx_lock(&ctx->mutex);
		Vetor* vetor = acha_vetor(nome_vetor, ctx->vetores);
		if(vetor == NULL) {
			printf("Vetor \"%s\" não encontrado\n", nome_vetor);
			mtx_unlock(&ctx->mutex);
			return;
		}
		remove_vetor(vetor, &ctx->vetores);
	ctx->graficos_sujos = true;
	mtx_unlock(&ctx->mutex);
}

static void imprime_vetor(Vetor const *vetor)
{
	printf(STRING_PRINT_FORMATO, vetor->nome, vetor->valor.x, vetor->valor.y);
}

static void exec_print(int argc, char **argv, int indice_cmd, CtxCompart* ctx)
{
	if(argc != 2) {
		print_formato(indice_cmd);
		return;
	}

	char *nome_vetor = argv[1];
	if(strcmp(nome_vetor, "*") == 0) { // Printa todos os vetores
		mtx_lock(&ctx->mutex);
			int num_vetores = 0;
			for (Vetor *vetor = ctx->vetores; vetor != NULL; vetor = vetor->prox) {
				imprime_vetor(vetor);
				num_vetores++;
			}
			printf("Num. de vetores: %d\n", num_vetores);
			Vetor resultante = { .nome = NOME_VETOR_RESULTANTE, .valor = calcula_resultante(ctx->vetores) };
			resultante.valor.x = limita_precisao(resultante.valor.x);
            resultante.valor.y = limita_precisao(resultante.valor.y);
			imprime_vetor(&resultante);
		mtx_unlock(&ctx->mutex);
		return;
	} else {
		mtx_lock(&ctx->mutex);
			Vetor *vetor = acha_vetor(argv[1], ctx->vetores);
			if(vetor == NULL) {
				printf("Vetor \"%s\" não encontrado\n", nome_vetor);
				mtx_unlock(&ctx->mutex);
				return;
			}
			imprime_vetor(vetor);
		mtx_unlock(&ctx->mutex);
	}
}

static void exec_load(int argc, char** argv, int indice_cmd, CtxCompart* ctx)
{
	if(argc != 2) {
		print_formato(indice_cmd);
		return;
	}
	mtx_lock(&ctx->mutex);
        limpa_vetores(&ctx->vetores);
	mtx_unlock(&ctx->mutex);
	processa_arquivo(argv[1], ctx);
}

static void exec_save(int argc, char** argv, int indice_cmd, CtxCompart* ctx)
{
	if(argc != 2) {
		print_formato(indice_cmd);
		return;
	}

	char* caminho = argv[1];
	FILE *arq = fopen(caminho, "r");
    if (arq != NULL) {
        fclose(arq);
		printf("Arquivo \"%s\" já existe. Deseja sobrescrevê-lo? (s/N): ", caminho);
		char resposta = getchar();
		if (resposta != '\n') {
            while (getchar() != '\n'); // Limpa o buffer até o fim da linha
        }
		if (resposta != 's' && resposta != 'S') {
			return;
		}
    }

	arq = fopen(caminho, "w");
	if (arq == NULL) {
        printf("Erro ao abrir arquivo\n");
        return;
	}

	mtx_lock(&ctx->mutex);
    	Vetor *ultimo = ctx->vetores;
        if (ultimo != NULL) {
            while (ultimo->prox != NULL) {
                ultimo = ultimo->prox;
            }
        }

		for (Vetor *vetor = ultimo; vetor != NULL; vetor = vetor->ant) {
			fprintf(arq, "$color %s\n", vetor->cor_chave);

			if (vetor->salvar_polar == true) {
				double magnitude = hypot(vetor->valor.x, vetor->valor.y);
				double angulo = atan2(vetor->valor.y, vetor->valor.x) / M_PI * 180.0;
				if (angulo < 0.0) {
					angulo += 360.0;
				}
				fprintf(arq, "set %s "STRING_NUM_REAL_FORMATO"<"STRING_NUM_REAL_FORMATO"\n", vetor->nome, magnitude, angulo);
			} else {
				fprintf(arq, "set %s "STRING_NUM_REAL_FORMATO","STRING_NUM_REAL_FORMATO"\n", vetor->nome ,vetor->valor.x, vetor->valor.y);
			}
		}
	mtx_unlock(&ctx->mutex);

	fclose(arq);
}

static void exec_help(int argc, char **argv, int indice_cmd, CtxCompart* ctx)
{
	(void)ctx;

	if (argc != 1) {
		print_formato(indice_cmd);
		return;
	}

    for (int i = 0; i < k_num_comandos; ++i) {
        printf("%s\n  %s\n  ", k_comandos[i].nome, k_comandos[i].help);
		print_formato(i);
		printf("\n");
    }
}

static void exec_quit(int argc, char **argv, int indice_cmd, CtxCompart* ctx) {
	if(argc != 1) {
		print_formato(indice_cmd);
		return;
	}
	mtx_lock(&ctx->mutex);
		ctx->deve_encerrar = true;
		cnd_signal(&ctx->sinal_tela);
	mtx_unlock(&ctx->mutex);
}

static void exec_meta_color(int argc, char **argv, int indice_cmd, CtxCompart* ctx)
{
    if (argc != 2) {
		print_formato(indice_cmd);
		return;
	}

	for (int i = 0; i < ctx->num_cores; ++i) {
        if (strcmp(argv[1], ctx->cor_chaves[i]) == 0) {
            s_indice_cor_atual = i;
		    return;
        }
    }
	// Não encontrou a cor
	print_formato(indice_cmd);
}

static void exec_meta_window(int argc, char **argv, int indice_cmd, CtxCompart* ctx)
{
    if(argc == 1) {
        mtx_lock(&ctx->mutex);
			ctx->tela_largura = JANELA_LARGURA_PADRAO;
			ctx->tela_altura = JANELA_ALTURA_PADRAO;
			ctx->graficos_sujos = true;
			cnd_signal(&ctx->sinal_tela);
        mtx_unlock(&ctx->mutex);
        return;
    }

    if(argc == 3) {
        char *endptr;

        int largura = (int)strtol(argv[1], &endptr, 10);
        if (*endptr != '\0' || endptr == argv[1]) {
            print_formato(indice_cmd);
            return;
        }

        int altura = (int)strtol(argv[2], &endptr, 10);
        if (*endptr != '\0' || endptr == argv[2]) {
            print_formato(indice_cmd);
            return;
        }

        if(largura < 1) {
            largura = 1;
        }
        if(altura < 1) {
            altura = 1;
        }

        mtx_lock(&ctx->mutex);
        	ctx->tela_largura = largura;
			ctx->tela_altura = altura;
			ctx->graficos_sujos = true;
			cnd_signal(&ctx->sinal_tela);
        mtx_unlock(&ctx->mutex);
        return;
    }

    print_formato(indice_cmd);
}

static void exec_meta_label(int argc, char **argv, int indice_cmd, CtxCompart* ctx) {
	if(argc != 2) {
		print_formato(indice_cmd);
		return;
	}

	if(strcmp(argv[1], "on") == 0) {
		mtx_lock(&ctx->mutex);
		ctx->mostrar_texto_vetores = true;
		mtx_unlock(&ctx->mutex);
		return;
	}

	if(strcmp(argv[1], "off") == 0) {
		mtx_lock(&ctx->mutex);
		ctx->mostrar_texto_vetores = false;
		mtx_unlock(&ctx->mutex);
		return;
	}

	print_formato(indice_cmd);
}
