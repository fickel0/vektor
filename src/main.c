/**
 * Universidade Federal de Pelotas
 * Trabalho de Programação de Computadores:
 * "Vektor", uma ferramenta para soma de vetores
 */

#include "vetor.h"
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER

#include <raylib.h>
#include <raymath.h>
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "vektor.h"
#include "opensans.h"
#include "ctx_compartilhado.h"

typedef struct {
    int largura, altura;
    // Pixels por unidade: programa suporta ppu_x diferente de ppu_y, mas por enquanto não há interface para isso
    float ppu_x, ppu_y;
} Tela;

typedef struct {
    Font* fonte;
    Color cor;

    Vector2 inicio_linha;
    Vector2 fim_linha;
    Vector2 triangulo[3];
    Rectangle caixa;
    Rectangle caixa_com_margem;
    Vector2 direcao;

    char nome[NOME_TAMANHO_MAX];
    char coords[STRING_NUM_REAL_TAMANHO * 2 + sizeof(CAIXA_COORDS_SEPARADOR)];
    Vector2 pos_nome;
    Vector2 pos_coords;

    bool mostrar_conector;
    Vector2 inicio_conector;
    float comprimento_conector;
    Vector2 direcao_conector;
} VetorGrafico;

typedef struct {
    VetorGrafico *vetores;
    size_t quantidade;
    size_t capacidade;
} VetoresGraficos;

static char const *const k_cor_chaves[] = {
    "red",
    "green",
    "blue",
    "yellow",
    "orange",
    "pink",
    "purple",
    "brown",
    "gray",
    "black"
};
static Color k_cor_valores[] = {
    COR_RED,
    COR_GREEN,
    COR_BLUE,
    COR_YELLOW,
    COR_ORANGE,
    COR_PINK,
    COR_PURPLE,
    COR_BROWN,
    COR_GRAY,
    COR_BLACK
};
static const size_t k_num_cores = sizeof(k_cor_valores)/sizeof(k_cor_valores[0]);

extern int thread_comando_main(void *caminho_load);
static Tela faz_caber_vetores(Tela tela, Vetor const *inicio_vetores);
static void finaliza_graficos(VetoresGraficos *vg, Font fonte);
static bool obtem_vetores_graficos(VetoresGraficos *destino, Tela tela, Vetor const *inicio_vetores, Font *fonte);
static float arredonda_1_2_5_10(float valor);
static void desenha_eixos_e_grade(Font *fonte, Tela tela);
static void desenha_conector_vetor(VetorGrafico const *vg);
static void desenha_seta_vetor(VetorGrafico const *vg);
static void desenha_texto_vetor(VetorGrafico const *vg);

int main(int argc, char** argv)
{
    /* Para possibilitar imprimir UTF-8 no Windows */
    #ifdef _WIN32
        SetConsoleOutputCP(65001);
        SetConsoleCP(65001);
    #endif

    if(argc > 2) {
        fprintf(stderr, "Formato: %s {caminho}\n", argv[0]);
        return 1;
    }

    /* Inicialização do contexto compartilhado entre as duas threads */
    CtxCompart ctx = {
        .vetores = NULL,
        .cor_chaves = k_cor_chaves,
        .num_cores = k_num_cores,
        .caminho_load_inicial = argc == 2 ? argv[1] : NULL,
        .tela_largura = JANELA_LARGURA_PADRAO,
        .tela_altura = JANELA_ALTURA_PADRAO,
        .graficos_sujos = false,
        .mostrar_texto_vetores = true,
        .deve_encerrar = false,
    };
    mtx_init(&ctx.mutex, mtx_plain);
    cnd_init(&ctx.sinal_tela);

    /* Inicia thread secundária para leitura do stdin e execução de comandos */
    thrd_t handle_thrd_comando;
    thrd_create(&handle_thrd_comando, thread_comando_main, (void*)&ctx);

    /* Configuração do Raylib */
    SetTraceLogLevel(LOG_FATAL);
    SetConfigFlags(
        FLAG_VSYNC_HINT
        | FLAG_MSAA_4X_HINT
        | FLAG_WINDOW_RESIZABLE
    );

    /* Variáveis para gráficos */
    Tela tela = { 0 };
    VetoresGraficos vetores_graficos = { 0 };
    Font fonte = { 0 };
    bool janela_aberta = false;

    bool deve_encerrar;
    mtx_lock(&ctx.mutex);
        deve_encerrar = ctx.deve_encerrar;
    mtx_unlock(&ctx.mutex); 

    while(!deve_encerrar) {
        mtx_lock(&ctx.mutex);
            // Checa se as dimensões da tela devem ser atualizadas
            // Isso fica no topo do loop para permitir abertura da janela inicial
            if(ctx.tela_largura != tela.largura || ctx.tela_altura != tela.altura) {
                tela.largura = ctx.tela_largura;
                tela.altura = ctx.tela_altura;

                mtx_unlock(&ctx.mutex);
                    if(!janela_aberta) {
                        // Se a janela está fechada, abre uma nova
                        InitWindow(JANELA_LARGURA_PADRAO, JANELA_ALTURA_PADRAO, JANELA_TITULO);
                        SetWindowMinSize(JANELA_LARGURA_MIN, JANELA_ALTURA_MIN);
                        fonte = LoadFontFromMemory(".ttf", open_sans, open_sans_len, 32, NULL, 0);

                        SetTextureFilter(fonte.texture, TEXTURE_FILTER_BILINEAR);
                        janela_aberta = true;
                    }
                    // Limita as novas dimensões
                    int monitor = GetCurrentMonitor();
                    int largura_max = GetMonitorWidth(monitor);
                    int altura_max = GetMonitorHeight(monitor);
                    tela.largura = tela.largura > largura_max ? largura_max : tela.largura;
                    tela.altura = tela.altura > altura_max ? altura_max : tela.altura;
                    tela.largura = tela.largura < JANELA_LARGURA_MIN ? JANELA_LARGURA_MIN : tela.largura;
                    tela.altura = tela.altura < JANELA_ALTURA_MIN ? JANELA_ALTURA_MIN : tela.altura;
                    SetWindowSize(tela.largura, tela.altura);
                mtx_lock(&ctx.mutex);

                ctx.graficos_sujos = true;
            }

            if(!janela_aberta) {
                // Se a janela está fechada, aguarda por um sinal de abertura da segunda thread
                tela = (Tela) { 0 };
                cnd_wait(&ctx.sinal_tela, &ctx.mutex);
                mtx_unlock(&ctx.mutex);
                continue; // Retorna para o começo do loop para abrir a janela
            }

            /* A partir daqui, a janela está obrigatoriamente aberta */

            if (IsWindowResized()) {
                ctx.tela_largura = tela.largura = GetScreenWidth();
                ctx.tela_altura = tela.altura = GetScreenHeight();
                ctx.graficos_sujos = true;
            }

            // Os gráficos ficam sujos quando há mudança nos vetores ou nas dimensões da tela
            if(ctx.graficos_sujos == true) {
                static Vetor resultante = {
                    .nome = NOME_VETOR_RESULTANTE,
                    .cor_chave = "black"
                };
                resultante.valor = calcula_resultante(ctx.vetores);
                resultante.valor.x = limita_precisao(resultante.valor.x);
                resultante.valor.y = limita_precisao(resultante.valor.y);
                resultante.prox = ctx.vetores;

                tela = faz_caber_vetores(tela, &resultante);
                if(!obtem_vetores_graficos(&vetores_graficos, tela, &resultante, &fonte)) {
                    finaliza_graficos(&vetores_graficos, fonte);
                    CloseWindow();
                    janela_aberta = false;
                    continue;
                }
                ctx.graficos_sujos = false;
            }

        mtx_unlock(&ctx.mutex);

        /* Desenha na tela */
        BeginDrawing();
        ClearBackground((Color)COR_FUNDO);

        desenha_eixos_e_grade(&fonte, tela);

        bool mostrar_texto;
        mtx_lock(&ctx.mutex);
            mostrar_texto = ctx.mostrar_texto_vetores;
        mtx_unlock(&ctx.mutex);

        if(mostrar_texto) {
            for(int i = 0; i < vetores_graficos.quantidade; ++i) {
                desenha_conector_vetor(&vetores_graficos.vetores[i]);
            }
        }

        for(int i = 0; i < vetores_graficos.quantidade; ++i) {
            desenha_seta_vetor(&vetores_graficos.vetores[i]);
        }

        if(mostrar_texto) {
            for(int i = 0; i < vetores_graficos.quantidade; ++i) {
                desenha_texto_vetor(&vetores_graficos.vetores[i]);
            }
        }
        EndDrawing();

        if (WindowShouldClose()) {
            finaliza_graficos(&vetores_graficos, fonte);
            CloseWindow();
            janela_aberta = false;
        }

        mtx_lock(&ctx.mutex);
            deve_encerrar = ctx.deve_encerrar;
        mtx_unlock(&ctx.mutex); 
    }

    if(janela_aberta) {
        finaliza_graficos(&vetores_graficos, fonte);
        CloseWindow();
    }

    thrd_join(handle_thrd_comando, NULL);
    mtx_destroy(&ctx.mutex);
    cnd_destroy(&ctx.sinal_tela);
    limpa_vetores(&ctx.vetores);
    return 0;
}

static void finaliza_graficos(VetoresGraficos *vg, Font fonte)
{
    UnloadFont(fonte);
    free(vg->vetores);
    vg->quantidade = 0;
    vg->capacidade = 0;
}

static Tela faz_caber_vetores(Tela tela, Vetor const *inicio_vetores)
{
    double maior_x = 0.0;
    double maior_y = 0.0;
    for (Vetor const *v = inicio_vetores; v != NULL; v = v->prox) {
        maior_x = fmax(maior_x, fabs(v->valor.x));
        maior_y = fmax(maior_y, fabs(v->valor.y));
    }
    maior_x *= TELA_MARGEM_FATOR;
    maior_y *= TELA_MARGEM_FATOR;

    maior_x = fmax(maior_x, TELA_UNIDADES_MIN);
    maior_y = fmax(maior_y, TELA_UNIDADES_MIN);

    // Escolhe o menor ppu para garantir que tudo caiba na tela
    float ppu = fminf(
        (float)tela.largura * 0.5f / maior_x,
        (float)tela.altura  * 0.5f / maior_y
    );

    tela.ppu_x = ppu;
    tela.ppu_y = ppu;

    return tela;
}

// Empilha as caixas verticalmente
static Rectangle resolve_colisao_caixa(VetorGrafico *vg, VetorGrafico *outros, int quantidade)
{
    Rectangle caixa = vg->caixa;

    // Se o vetor aponta pra cima, empilha pra cima
    bool empilhar_para_cima = vg->direcao.y < 0.0f;

    bool colisao;
    int loops = 0;
    do {
        colisao = false;
        loops++;

        for (int i = 0; i < quantidade; ++i) {
            if (CheckCollisionRecs(caixa, outros[i].caixa_com_margem)) {
                colisao = true;

                if (empilhar_para_cima) {
                    caixa.y = outros[i].caixa_com_margem.y - caixa.height;
                } else {
                    caixa.y = outros[i].caixa_com_margem.y + outros[i].caixa_com_margem.height;
                }

                break;
            }
        }
    } while (colisao && loops < 5); // Limite para evitar travamento

    return caixa;
}

static bool obtem_vetores_graficos(VetoresGraficos *destino, Tela tela, Vetor const *inicio_vetores, Font *fonte)
{
    assert(fonte != NULL);
    assert(destino != NULL);

    // Alocamento lazy
    if(destino->capacidade == 0) {
        destino->capacidade = VG_CAPACIDADE_INICIAL;
        destino->vetores = (VetorGrafico *)malloc(destino->capacidade * sizeof(VetorGrafico));
        if (!destino->vetores) {
            perror("Erro ao alocar memória para vetores gráficos");
            return false;
        }
    }
    destino->quantidade = 0;

    const Vector2 ppu = { tela.ppu_x, -tela.ppu_y };
    const Vector2 centro_tela = { (float)tela.largura * 0.5f, (float)tela.altura * 0.5f };

    for (Vetor const *vetor = inicio_vetores; vetor != NULL; vetor = vetor->prox) {
        // Se vai passar da capacidade, dobra
        if(destino->quantidade == destino->capacidade) {
            destino->capacidade *= 2;
            destino->vetores = (VetorGrafico *)realloc(
                destino->vetores,
                destino->capacidade * sizeof(VetorGrafico)
            );
            if (!destino->vetores) {
                perror("Erro ao alocar memória para vetores gráficos");
                return false;
            }
        }

        VetorGrafico *vg = &destino->vetores[destino->quantidade];

        const Vector2 valor_px = Vector2Multiply((Vector2) { vetor->valor.x, vetor->valor.y }, ppu);
        /* Calcula formas geométricas */
        {
            // Todos os cálculos são feitos em pixels
            const Vector2 versor = Vector2Normalize(valor_px);
            const float magnitude = Vector2Length(valor_px);
            const float angulo = atan2f(valor_px.y, valor_px.x);
            float comeco_triangulo = magnitude - VETOR_TRIANGULO_ALTURA_PX;

            vg->triangulo[0] = Vector2Rotate((Vector2) { comeco_triangulo, -VETOR_TRIANGULO_BASE_PX * 0.5f }, angulo);
            vg->triangulo[1] = Vector2Rotate((Vector2) { comeco_triangulo,  VETOR_TRIANGULO_BASE_PX * 0.5f }, angulo);
            vg->triangulo[2] = Vector2Rotate((Vector2) { magnitude,         0.0f                            }, angulo);
            vg->inicio_linha = (Vector2) { 0, 0 };
            vg->fim_linha = Vector2Scale(versor, magnitude - VETOR_TRIANGULO_ALTURA_PX * 0.5f);

            /* Posiciona no centro da tela */
            vg->triangulo[0] = Vector2Add(vg->triangulo[0], centro_tela);
            vg->triangulo[1] = Vector2Add(vg->triangulo[1], centro_tela);
            vg->triangulo[2] = Vector2Add(vg->triangulo[2], centro_tela);
            vg->inicio_linha = Vector2Add(vg->inicio_linha, centro_tela);
            vg->fim_linha =    Vector2Add(vg->fim_linha,    centro_tela);

            if (versor.x == 0.0f && versor.y == 0.0f) {
                vg->direcao = (Vector2){ 0.0f, -1.0f }; // Se a direção for nula, usa 90° como padrão
            } else {
                vg->direcao = versor;
            }
        }

        /* Acha cor */
        for (int i = 0; i < k_num_cores; ++i) {
            if (strcmp(vetor->cor_chave, k_cor_chaves[i]) == 0) {
                vg->cor = k_cor_valores[i];
                break;
            }
        }

        memcpy(vg->nome, vetor->nome, NOME_TAMANHO_MAX);

        /* Formata string de coordenadas */
        {
            snprintf(
                vg->coords,
                sizeof(vg->coords),
                STRING_NUM_REAL_FORMATO CAIXA_COORDS_SEPARADOR STRING_NUM_REAL_FORMATO,
                vetor->valor.x,
                vetor->valor.y
            );
        }

        /* Define caixa do rótulo */
        const Vector2 tam_nome = MeasureTextEx(*fonte, vg->nome, FONTE_TAMANHO_PEQUENO, 1.0f);
        const Vector2 tam_coords = MeasureTextEx(*fonte, vg->coords, FONTE_TAMANHO_NORMAL, 1.0f);
        {
            // Dimensões da caixa baseadas no tamanho do texto
            vg->caixa.width = fmaxf(tam_nome.x, tam_coords.x);
            vg->caixa.width = fmaxf(vg->caixa.width, CAIXA_LARGURA_MIN_PX);
            vg->caixa.width += CAIXA_MARGEM_HORIZONTAL_PX;
            vg->caixa.height = tam_nome.y + tam_coords.y;

            const Vector2 metade_caixa = { vg->caixa.width / 2.0f, vg->caixa.height / 2.0f };

            // Acha a distância entre a borda da caixa e o seu centro, seguindo a direção do vetor
            const Vector2 direcao_abs = { fabsf(vg->direcao.x), fabsf(vg->direcao.y) };
            const float dist_centro_borda = 
                fminf((vg->caixa.width  / 2.0f) / (direcao_abs.x < EPSILON_VEKTOR ? EPSILON_VEKTOR : direcao_abs.x),
                      (vg->caixa.height / 2.0f) / (direcao_abs.y < EPSILON_VEKTOR ? EPSILON_VEKTOR : direcao_abs.y));
            // Assim, faz o vetor "apontar" para o rótulo
            Vector2 centro_caixa_base =
                Vector2Add(centro_tela,
                    Vector2Add(valor_px,
                        Vector2Scale(vg->direcao, dist_centro_borda + CAIXA_DISTANCIA_PX)));
            vg->caixa.x = centro_caixa_base.x - metade_caixa.x;
            vg->caixa.y = centro_caixa_base.y - metade_caixa.y;

            vg->caixa = resolve_colisao_caixa(vg, destino->vetores, destino->quantidade);

            vg->caixa_com_margem.x = vg->caixa.x - CAIXA_DISTANCIA_PX;
            vg->caixa_com_margem.y = vg->caixa.y - CAIXA_DISTANCIA_PX;
            vg->caixa_com_margem.width = vg->caixa.width + CAIXA_DISTANCIA_PX * 2.0f;
            vg->caixa_com_margem.height = vg->caixa.height + CAIXA_DISTANCIA_PX * 2.0f;
            vg->pos_nome.x = vg->caixa.x + (vg->caixa.width - tam_nome.x) * 0.5f; // Centraliza
            vg->pos_nome.y = vg->caixa.y;
            vg->pos_coords.x = vg->caixa.x + (vg->caixa.width - tam_coords.x) * 0.5f;
            vg->pos_coords.y = vg->pos_nome.y + tam_nome.y;

            Vector2 centro_caixa_final = {
                vg->caixa.x + metade_caixa.x,
                vg->caixa.y + metade_caixa.y
            };
            if (Vector2Distance(centro_caixa_base, centro_caixa_final) > 0.5f) {
                vg->mostrar_conector = true;
                vg->inicio_conector = Vector2Add(centro_tela, valor_px);
                vg->direcao_conector = Vector2Normalize(Vector2Subtract(centro_caixa_final, vg->inicio_conector));
                vg->comprimento_conector = Vector2Distance(centro_caixa_final, vg->inicio_conector);
            } else {
                vg->mostrar_conector = false;
            }

            vg->fonte = fonte;
        }

        ++destino->quantidade;
    }

    return true;
}

/*
 * Retorna valor arredondado para 1, 2, 5 ou 10 (o que for imediatamente >=), preservando a ordem de grandeza
 * Usar para as divisões de um gráfico torna ele mais amigável
 */
static float arredonda_1_2_5_10(float valor)
{
    float magnitude = powf(10.0f, floorf(log10f(valor)));
    float mantissa = valor / magnitude;

    if      (mantissa > 5.0f) mantissa = 10.0f;
    else if (mantissa > 2.0f) mantissa = 5.0f;
    else if (mantissa > 1.0f) mantissa = 2.0f;
    else                      mantissa = 1.0f;

    return magnitude * mantissa;
}

static void desenha_eixos_e_grade(Font *fonte, Tela tela)
{
    assert(tela.ppu_x > 0.0f && tela.ppu_y > 0.0f);

    /* O número mínimo de unidades entre cada divisão do eixo x */
    const float passo_min_x_un = EIXO_DIVISAO_MINIMA_PX / tela.ppu_x;
    const float passo_min_y_un = EIXO_DIVISAO_MINIMA_PX / tela.ppu_y; // Eixo y

    const float passo_x_un = arredonda_1_2_5_10(passo_min_x_un);
    const float passo_y_un = arredonda_1_2_5_10(passo_min_y_un);
    const float passo_x_px = passo_x_un * tela.ppu_x;
    const float passo_y_px = passo_y_un * tela.ppu_y;

    /* Desenha linhas verticais e números do eixo x */
    for (int i = 1; i < (tela.largura * 0.5f) / passo_x_px; ++i) {
        const float desvio_px = i * passo_x_px;
        const float desvio_un = i * passo_x_un;
        const float pos_esq_px = (tela.largura * 0.5f) - desvio_px;
        const float pos_dir_px = (tela.largura * 0.5f) + desvio_px;

        /* Linha da esquerda */
        DrawLineV(
            (Vector2) { pos_esq_px, 0 },
            (Vector2) { pos_esq_px, tela.altura },
            (Color)COR_ESCURA_SECUNDARIA
        );
        DrawTextEx(
            *fonte,
            TextFormat(STRING_NUM_REAL_FORMATO, -desvio_un),
            (Vector2) { EIXO_NUMEROS_MARGEM_ESQUERDA_PX + pos_esq_px, (tela.altura * 0.5f) },
            FONTE_TAMANHO_NORMAL, 1.0f, (Color)COR_ESCURA_SECUNDARIA
        );

        /* Linha da direita */
        DrawLineV(
            (Vector2) { pos_dir_px, 0 },
            (Vector2) { pos_dir_px, tela.altura },
            (Color)COR_ESCURA_SECUNDARIA
        );
        DrawTextEx(
            *fonte,
            TextFormat(STRING_NUM_REAL_FORMATO,  desvio_un),
            (Vector2) { EIXO_NUMEROS_MARGEM_ESQUERDA_PX + pos_dir_px, (tela.altura * 0.5f) },
            FONTE_TAMANHO_NORMAL, 1.0f, (Color)COR_ESCURA_SECUNDARIA);
    }

    /* Desenha linhas horizontais e números do eixo y */
    for (int i = 1; i < (tela.altura * 0.5f) / passo_y_px; ++i) {
        const float desvio_px = i * passo_y_px;
        const float desvio_un = i * passo_y_un;
        const float pos_sup_px = (tela.altura * 0.5f) - desvio_px;
        const float pos_inf_px = (tela.altura * 0.5f) + desvio_px;

        /* Linha superior */
        DrawLineV(
            (Vector2) { 0,               pos_sup_px },
            (Vector2) { tela.largura, pos_sup_px },
            (Color)COR_ESCURA_SECUNDARIA
        );
        DrawTextEx(
            *fonte,
            TextFormat(STRING_NUM_REAL_FORMATO, desvio_un),
            (Vector2) { EIXO_NUMEROS_MARGEM_ESQUERDA_PX + (tela.largura * 0.5f), pos_sup_px },
            FONTE_TAMANHO_NORMAL, 1.0f, (Color)COR_ESCURA_SECUNDARIA);

        /* Linha inferior */
        DrawLineV(
            (Vector2) { 0,               pos_inf_px },
            (Vector2) { tela.largura, pos_inf_px },
            (Color)COR_ESCURA_SECUNDARIA
        );
        DrawTextEx(
            *fonte,
            TextFormat(STRING_NUM_REAL_FORMATO, -desvio_un),
            (Vector2) { EIXO_NUMEROS_MARGEM_ESQUERDA_PX + (tela.largura * 0.5f), pos_inf_px },
            FONTE_TAMANHO_NORMAL, 1.0f, (Color)COR_ESCURA_SECUNDARIA);
    }

    /* Desenha eixo x */
    DrawLineEx(
        (Vector2) { 0,  (tela.altura * 0.5f) },
        (Vector2) { tela.largura, (tela.altura * 0.5f) },
        EIXO_GROSSURA_PX, (Color)COR_ESCURA_PRIMARIA);

    /* Desenha eixo y */
    DrawLineEx(
        (Vector2) { (tela.largura * 0.5f), 0 },
        (Vector2) { (tela.largura * 0.5f), tela.altura },
        EIXO_GROSSURA_PX, (Color)COR_ESCURA_PRIMARIA);

    /* Desenha o zero */
    DrawTextEx(
        *fonte,
        "0",
        (Vector2) { EIXO_NUMEROS_MARGEM_ESQUERDA_PX + (tela.largura * 0.5f), (tela.altura * 0.5f) },
        FONTE_TAMANHO_NORMAL, 1.0f, (Color)COR_ESCURA_PRIMARIA);
}

static void desenha_conector_vetor(const VetorGrafico *vg)
{
    if(!vg->mostrar_conector) {
        return;
    }
    float comprimento_traco = CONECTOR_TRACO_PX;

    // Linha pontilhada
    for (float compr = 0.0f; compr < vg->comprimento_conector; compr += comprimento_traco + CONECTOR_ESPACO_PX)
    {
        if (compr + CONECTOR_TRACO_PX > vg->comprimento_conector) {
            comprimento_traco = vg->comprimento_conector - compr;
        }

        DrawLineEx(
            Vector2Add(vg->inicio_conector, Vector2Scale(vg->direcao_conector, compr)),
            Vector2Add(vg->inicio_conector, Vector2Scale(vg->direcao_conector, compr+comprimento_traco)),
            CAIXA_BORDA_PX,
            vg->cor
        );
    }
}

static void desenha_seta_vetor(VetorGrafico const *vg)
{
    DrawLineEx(
        vg->inicio_linha,
        vg->fim_linha,
        (float)VETOR_LINHA_GROSSURA_PX,
        vg->cor
    );
	DrawTriangleStrip(
		vg->triangulo,
        3,
		vg->cor
	);
}

static void desenha_texto_vetor(VetorGrafico const *vg)
{
    DrawRectangleRounded(vg->caixa, CAIXA_ARREDONDAMENTO, 8, (Color)COR_FUNDO);
    DrawRectangleRoundedLinesEx(vg->caixa, CAIXA_ARREDONDAMENTO, 8, CAIXA_BORDA_PX, vg->cor);

    DrawTextEx(
        *vg->fonte,
        vg->nome,
        vg->pos_nome,
        FONTE_TAMANHO_PEQUENO,
        1.0f,
        (Color)COR_ESCURA_PRIMARIA
    );
    DrawTextEx(
        *vg->fonte,
        vg->coords,
        vg->pos_coords,
        FONTE_TAMANHO_NORMAL,
        1.0f,
        (Color)COR_ESCURA_SECUNDARIA
    );
}
