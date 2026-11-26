#ifndef VEKTOR_H
#define VEKTOR_H

#define INTRODUCAO \
" _______________________________________________________ \n"\
"|                                                       |\n"\
"|                    dP         dP                      |\n"\
"|                    88         88                      |\n"\
"|  dP   .dP .d8888b. 88  .dP  d8888P .d8888b. 88d888b.  |\n"\
"|  88   d8' 88ooood8 88888'     88   88'  `88 88'  `88  |\n"\
"|  88 .88'  88.  ... 88  `8b.   88   88.  .88 88        |\n"\
"|  8888P'   `88888P' dP   `YP   dP   `88888P' dP        |\n"\
"|_______________________________________________________|\n"\
"\nDigite \"help\" para obter ajuda\n\n"

#define SIMBOLO_ENTRADA                 "? "
#define EPSILON_VEKTOR                  1e-12 // O menor valor possível
#define COMANDO_TAMANHO_MAX             256
#define COMANDO_TOKENS_MAX              3 // Simplifica as coisas
#define NOME_TAMANHO_MAX                64
#define NOME_VETOR_RESULTANTE           "Resultante"
#define STRING_PRINT_FORMATO            "%-24s %7.3G,%7.3G\n"
#define STRING_NUM_REAL_FORMATO         "%.3G"
#define STRING_NUM_REAL_TAMANHO         16

static inline double limita_precisao(double valor) {
    return (valor < 0.0 ? -valor : valor) < EPSILON_VEKTOR ? 0.0 : valor;
}

/* Interface gráfica */

#define JANELA_TITULO 				    "Vektor"
#define JANELA_LARGURA_PADRAO 		    800
#define JANELA_ALTURA_PADRAO		    600
#define JANELA_LARGURA_MIN              600
#define JANELA_ALTURA_MIN               600

#define TELA_MARGEM_FATOR               1.5f
#define TELA_UNIDADES_MIN               4.0f

#define FONTE_TAMANHO_NORMAL            20
#define FONTE_TAMANHO_PEQUENO           16

#define EIXO_GROSSURA_PX			    2
#define EIXO_DIVISAO_MINIMA_PX          48
#define EIXO_NUMEROS_MARGEM_ESQUERDA_PX 4

#define VG_CAPACIDADE_INICIAL           8
#define VETOR_LINHA_GROSSURA_PX		    4
#define VETOR_TRIANGULO_BASE_PX		    15
#define VETOR_TRIANGULO_ALTURA_PX	    15

#define CAIXA_LARGURA_MIN_PX            40
#define CAIXA_ARREDONDAMENTO            0.35f
#define CAIXA_BORDA_PX                  1.5f
#define CAIXA_MARGEM_HORIZONTAL_PX      10
#define CAIXA_DISTANCIA_PX              10
#define CAIXA_COORDS_SEPARADOR          ", "

#define CONECTOR_TRACO_PX               6
#define CONECTOR_ESPACO_PX              4

#define COR_ESCURA_PRIMARIA	            { 0,   0,   0,   255 }
#define COR_ESCURA_SECUNDARIA	        { 127, 127, 127, 255 }
#define COR_FUNDO                       { 242, 242, 242, 255 }
#define COR_RED                         { 211, 47,  47,  255 }
#define COR_GREEN                       { 102, 187, 106, 255 }
#define COR_BLUE                        { 66,  165, 245, 255 }
#define COR_YELLOW                      { 255, 241, 118, 255 }
#define COR_ORANGE                      { 255, 152, 0,   255 }
#define COR_PINK                        { 244, 143, 177, 255 }
#define COR_PURPLE                      { 171, 71,  188, 255 }
#define COR_BROWN                       { 141, 110, 99,  255 }
#define COR_GRAY                        { 120, 144, 156, 255 }
#define COR_BLACK                       {   0,   0,   0, 255 }

#endif // VEKTOR_H
