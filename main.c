#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define ARQUIVO_SAVE "save_memoria.bin"
#define PONTOS_ACERTO 10
#define PONTOS_ERRO 2

/* =========================================================================
 * ESTRUTURAS DE DADOS (REGISTROS)
 * ========================================================================= */

/**
 * Representa uma única carta do tabuleiro.
 * - simbolo: caractere exibido na face da carta (ex: 'A', 'B', 'C'...).
 * - estado:  0 = oculta (virada para baixo)
 *            1 = temporariamente virada para cima na jogada atual
 *            2 = par já encontrado (removida do jogo)
 */
typedef struct {
    char simbolo;
    int estado;
} Carta;

/**
 * Representa o estado completo de uma partida.
 * - linhas / colunas: dimensões da matriz alocada dinamicamente.
 * - total_cartas:     quantidade total de cartas (18, 20 ou 22).
 * - pares_restantes:  contador para verificar condição de vitória.
 * - pontuacao:        pontuação atual do jogador.
 * - tabuleiro:        ponteiro duplo para a matriz dinâmica de cartas.
 */
typedef struct {
    int linhas;
    int colunas;
    int total_cartas;
    int pares_restantes;
    int pontuacao;
    Carta **tabuleiro;
} Jogo;

/* =========================================================================
 * PROTÓTIPOS DAS FUNÇÕES
 * ========================================================================= */
void limpar_buffer(void);
void limpar_tela(void);
void pausar(void);

Carta** alocar_matriz(int linhas, int colunas);
void liberar_matriz(Carta **matriz, int linhas);

int existe_jogo_salvo(void);
int salvar_jogo(const Jogo *jogo);
int carregar_jogo(Jogo *jogo);
void remover_jogo_salvo(void);

void inicializar_novo_jogo(Jogo *jogo, int total_cartas);
void embaralhar_vetor(char *vetor, int tamanho);
void exibir_tabuleiro(const Jogo *jogo);
int ler_coordenada(const Jogo *jogo, int *linha, int *coluna, const char *ordem);
int executar_partida(Jogo *jogo);

/* =========================================================================
 * FUNÇÃO PRINCIPAL (MENU INICIAL)
 * ========================================================================= */
int main(void) {
    srand((unsigned int)time(NULL));
    int opcao;
    int executando = 1;

    while (executando) {
        int tem_save = existe_jogo_salvo();
        limpar_tela();

        printf("=========================================\n");
        printf("       JOGO DA MEMORIA - ALGORITMOS II   \n");
        printf("=========================================\n");
        printf("1. Novo Jogo\n");
        if (tem_save) {
            printf("2. Carregar Jogo\n");
            printf("3. Sair\n");
        } else {
            /* Conforme requisito: não exibe "Carregar jogo" se não houver save */
            printf("2. Sair\n");
        }
        printf("-----------------------------------------\n");
        printf("Escolha uma opcao: ");
        fflush(stdout);

        if (scanf("%d", &opcao) != 1) {
            limpar_buffer();
            continue;
        }
        limpar_buffer();

        /* Normaliza a opção de saída caso "Carregar Jogo" não esteja visível */
        if (!tem_save && opcao == 2) {
            opcao = 3;
        } else if (!tem_save && opcao == 3) {
            opcao = -1;
        }

        switch (opcao) {
            case 1: {
                int qtd_cartas = 0;
                int jogar_novamente = 1;

                while (jogar_novamente) {
                    do {
                        limpar_tela();
                        printf("=== CONFIGURACAO DE NOVO JOGO ===\n");
                        printf("Informe a quantidade de cartas (numero par entre 18 e 22): ");
                        fflush(stdout);
                        if (scanf("%d", &qtd_cartas) != 1) {
                            limpar_buffer();
                            qtd_cartas = 0;
                        } else {
                            limpar_buffer();
                        }
                    } while (qtd_cartas < 18 || qtd_cartas > 22 || qtd_cartas % 2 != 0);

                    Jogo jogo;
                    inicializar_novo_jogo(&jogo, qtd_cartas);
                    salvar_jogo(&jogo);

                    /* Retorno de executar_partida:
                     * 1 = Jogar novamente | 2 = Voltar ao menu | 0 = Sair do programa */
                    int resultado = executar_partida(&jogo);
                    liberar_matriz(jogo.tabuleiro, jogo.linhas);

                    if (resultado == 1) {
                        jogar_novamente = 1;
                    } else if (resultado == 2) {
                        jogar_novamente = 0;
                    } else {
                        jogar_novamente = 0;
                        executando = 0;
                    }
                }
                break;
            }

            case 2: {
                Jogo jogo;
                if (carregar_jogo(&jogo)) {
                    int resultado = executar_partida(&jogo);
                    liberar_matriz(jogo.tabuleiro, jogo.linhas);

                    if (resultado == 1) {
                        int qtd = jogo.total_cartas;
                        int jogar_novamente = 1;
                        while (jogar_novamente) {
                            inicializar_novo_jogo(&jogo, qtd);
                            salvar_jogo(&jogo);
                            resultado = executar_partida(&jogo);
                            liberar_matriz(jogo.tabuleiro, jogo.linhas);

                            if (resultado == 1) {
                                jogar_novamente = 1;
                            } else if (resultado == 2) {
                                jogar_novamente = 0;
                            } else {
                                jogar_novamente = 0;
                                executando = 0;
                            }
                        }
                    } else if (resultado == 0) {
                        executando = 0;
                    }
                } else {
                    printf("Erro ao ler o arquivo de jogo salvo.\n");
                    pausar();
                }
                break;
            }

            case 3:
                executando = 0;
                break;

            default:
                printf("Opcao invalida! Tente novamente.\n");
                pausar();
                break;
        }
    }

    printf("\nEncerrando o programa. Ate mais!\n");
    fflush(stdout);
    return 0;
}

/* =========================================================================
 * GERENCIAMENTO DE MEMÓRIA DINÂMICA
 * ========================================================================= */

/**
 * Aloca dinamicamente uma matriz de estruturas Carta (linhas x colunas).
 */
Carta** alocar_matriz(int linhas, int colunas) {
    Carta **matriz = (Carta **)malloc((size_t)linhas * sizeof(Carta *));
    if (matriz == NULL) {
        fprintf(stderr, "Erro fatal: falha na alocacao de memoria (linhas).\n");
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < linhas; i++) {
        matriz[i] = (Carta *)malloc((size_t)colunas * sizeof(Carta));
        if (matriz[i] == NULL) {
            fprintf(stderr, "Erro fatal: falha na alocacao de memoria (colunas).\n");
            for (int j = 0; j < i; j++) {
                free(matriz[j]);
            }
            free(matriz);
            exit(EXIT_FAILURE);
        }
    }
    return matriz;
}

/**
 * Libera toda a memória alocada dinamicamente para a matriz do tabuleiro.
 */
void liberar_matriz(Carta **matriz, int linhas) {
    if (matriz == NULL) return;
    for (int i = 0; i < linhas; i++) {
        free(matriz[i]);
    }
    free(matriz);
}

/* =========================================================================
 * PERSISTÊNCIA EM ARQUIVO BINÁRIO
 * ========================================================================= */

/**
 * Verifica se o arquivo binário de save existe e pode ser aberto.
 */
int existe_jogo_salvo(void) {
    FILE *fp = fopen(ARQUIVO_SAVE, "rb");
    if (fp != NULL) {
        fclose(fp);
        return 1;
    }
    return 0;
}

/**
 * Grava os metadados da partida e cada célula da matriz no arquivo binário.
 */
int salvar_jogo(const Jogo *jogo) {
    FILE *fp = fopen(ARQUIVO_SAVE, "wb");
    if (fp == NULL) return 0;

    fwrite(&jogo->linhas, sizeof(int), 1, fp);
    fwrite(&jogo->colunas, sizeof(int), 1, fp);
    fwrite(&jogo->total_cartas, sizeof(int), 1, fp);
    fwrite(&jogo->pares_restantes, sizeof(int), 1, fp);
    fwrite(&jogo->pontuacao, sizeof(int), 1, fp);

    for (int i = 0; i < jogo->linhas; i++) {
        fwrite(jogo->tabuleiro[i], sizeof(Carta), jogo->colunas, fp);
    }

    fclose(fp);
    return 1;
}

/**
 * Lê os metadados do arquivo binário, aloca a matriz dinamicamente e restaura
 * o estado de todas as cartas e a pontuação.
 */
int carregar_jogo(Jogo *jogo) {
    FILE *fp = fopen(ARQUIVO_SAVE, "rb");
    if (fp == NULL) return 0;

    if (fread(&jogo->linhas, sizeof(int), 1, fp) != 1 ||
        fread(&jogo->colunas, sizeof(int), 1, fp) != 1 ||
        fread(&jogo->total_cartas, sizeof(int), 1, fp) != 1 ||
        fread(&jogo->pares_restantes, sizeof(int), 1, fp) != 1 ||
        fread(&jogo->pontuacao, sizeof(int), 1, fp) != 1) {
        fclose(fp);
        return 0;
    }

    if (jogo->linhas <= 0 || jogo->colunas <= 0) {
        fclose(fp);
        return 0;
    }

    jogo->tabuleiro = alocar_matriz(jogo->linhas, jogo->colunas);

    for (int i = 0; i < jogo->linhas; i++) {
        if (fread(jogo->tabuleiro[i], sizeof(Carta), jogo->colunas, fp) != (size_t)jogo->colunas) {
            liberar_matriz(jogo->tabuleiro, jogo->linhas);
            fclose(fp);
            return 0;
        }
        /* Garante que nenhuma carta fique presa no estado temporário (1) */
        for (int j = 0; j < jogo->colunas; j++) {
            if (jogo->tabuleiro[i][j].estado == 1) {
                jogo->tabuleiro[i][j].estado = 0;
            }
        }
    }

    fclose(fp);
    return 1;
}

/**
 * Remove o arquivo binário quando uma partida é concluída até o fim.
 */
void remover_jogo_salvo(void) {
    remove(ARQUIVO_SAVE);
}

/* =========================================================================
 * LÓGICA DO JOGO DA MEMÓRIA
 * ========================================================================= */

/**
 * Aplica o algoritmo de Fisher-Yates para embaralhar os pares de símbolos.
 */
void embaralhar_vetor(char *vetor, int tamanho) {
    for (int i = tamanho - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        char temp = vetor[i];
        vetor[i] = vetor[j];
        vetor[j] = temp;
    }
}

/**
 * Configura uma nova partida: define dimensões, gera pares aleatórios,
 * aloca a matriz e zera a pontuação.
 */
void inicializar_novo_jogo(Jogo *jogo, int total_cartas) {
    jogo->linhas = 2;
    jogo->colunas = total_cartas / 2;
    jogo->total_cartas = total_cartas;
    jogo->pares_restantes = total_cartas / 2;
    jogo->pontuacao = 0;

    char *simbolos = (char *)malloc((size_t)total_cartas * sizeof(char));
    if (simbolos == NULL) {
        fprintf(stderr, "Erro fatal: falha ao alocar vetor auxiliar.\n");
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < total_cartas / 2; i++) {
        char letra = (char)('A' + i);
        simbolos[2 * i] = letra;
        simbolos[2 * i + 1] = letra;
    }

    embaralhar_vetor(simbolos, total_cartas);

    jogo->tabuleiro = alocar_matriz(jogo->linhas, jogo->colunas);

    int k = 0;
    for (int i = 0; i < jogo->linhas; i++) {
        for (int j = 0; j < jogo->colunas; j++) {
            jogo->tabuleiro[i][j].simbolo = simbolos[k++];
            jogo->tabuleiro[i][j].estado = 0;
        }
    }

    free(simbolos);
}

/**
 * Renderiza o tabuleiro atual e a pontuação na tela.
 * - '?' representa carta oculta (verso).
 * - '[X]' representa carta revelada no turno.
 * - '   ' (espaço vazio) representa carta já encontrada e removida.
 */
void exibir_tabuleiro(const Jogo *jogo) {
    printf("\n=========================================================\n");
    printf(" PONTUACAO: %d  |  PARES RESTANTES: %d\n", jogo->pontuacao, jogo->pares_restantes);
    printf("=========================================================\n\n");

    printf("     ");
    for (int j = 0; j < jogo->colunas; j++) {
        printf(" C%-2d", j + 1);
    }
    printf("\n    +");
    for (int j = 0; j < jogo->colunas; j++) {
        printf("----");
    }
    printf("\n");

    for (int i = 0; i < jogo->linhas; i++) {
        printf(" L%d |", i + 1);
        for (int j = 0; j < jogo->colunas; j++) {
            int estado = jogo->tabuleiro[i][j].estado;
            if (estado == 0) {
                printf(" [?]");
            } else if (estado == 1) {
                printf(" [%c]", jogo->tabuleiro[i][j].simbolo);
            } else {
                printf("    ");
            }
        }
        printf("\n");
    }
    printf("\nComandos rapidos: digite -1 para Menu Inicial | -2 para Sair do Jogo\n");
    printf("---------------------------------------------------------\n");
    fflush(stdout);
}

/**
 * Lê e valida a coordenada (linha e coluna) escolhida pelo jogador,
 * permitindo também a saída ou retorno ao menu a qualquer momento.
 */
int ler_coordenada(const Jogo *jogo, int *linha, int *coluna, const char *ordem) {
    int l, c;
    while (1) {
        printf("Selecione a %s carta (Linha [1-%d] e Coluna [1-%d]): ",
               ordem, jogo->linhas, jogo->colunas);
        fflush(stdout);

        if (scanf("%d", &l) != 1) {
            limpar_buffer();
            printf("Entrada invalida. Digite numeros.\n");
            continue;
        }

        if (l == -1) {
            limpar_buffer();
            return -1;
        }
        if (l == -2) {
            limpar_buffer();
            return -2;
        }

        if (scanf("%d", &c) != 1) {
            limpar_buffer();
            printf("Entrada invalida. Informe linha e coluna.\n");
            continue;
        }
        limpar_buffer();

        if (c == -1) return -1;
        if (c == -2) return -2;

        l--;
        c--;

        if (l < 0 || l >= jogo->linhas || c < 0 || c >= jogo->colunas) {
            printf("Coordenada fora dos limites do tabuleiro!\n");
            continue;
        }

        if (jogo->tabuleiro[l][c].estado == 2) {
            printf("Essa carta ja foi encontrada e removida! Escolha outra.\n");
            continue;
        }

        if (jogo->tabuleiro[l][c].estado == 1) {
            printf("Essa carta ja esta virada para cima! Escolha outra.\n");
            continue;
        }

        *linha = l;
        *coluna = c;
        return 1;
    }
}

/**
 * Loop principal de uma partida ativa.
 */
int executar_partida(Jogo *jogo) {
    int l1, c1, l2, c2;

    while (jogo->pares_restantes > 0) {
        limpar_tela();
        exibir_tabuleiro(jogo);

        int status1 = ler_coordenada(jogo, &l1, &c1, "PRIMEIRA");
        if (status1 == -1) {
            salvar_jogo(jogo);
            return 2;
        }
        if (status1 == -2) {
            salvar_jogo(jogo);
            return 0;
        }

        jogo->tabuleiro[l1][c1].estado = 1;

        limpar_tela();
        exibir_tabuleiro(jogo);

        int status2 = ler_coordenada(jogo, &l2, &c2, "SEGUNDA");
        if (status2 == -1) {
            jogo->tabuleiro[l1][c1].estado = 0;
            salvar_jogo(jogo);
            return 2;
        }
        if (status2 == -2) {
            jogo->tabuleiro[l1][c1].estado = 0;
            salvar_jogo(jogo);
            return 0;
        }

        jogo->tabuleiro[l2][c2].estado = 1;

        /* Exibe ambas as cartas viradas antes de alterar estados ou limpar a tela */
        exibir_tabuleiro(jogo);

        if (jogo->tabuleiro[l1][c1].simbolo == jogo->tabuleiro[l2][c2].simbolo) {
            printf(">>> PAR ENCONTRADO! (+%d pontos)\n", PONTOS_ACERTO);
            jogo->pontuacao += PONTOS_ACERTO;
            jogo->pares_restantes--;
            jogo->tabuleiro[l1][c1].estado = 2;
            jogo->tabuleiro[l2][c2].estado = 2;
        } else {
            printf(">>> Cartas diferentes! (-%d pontos)\n", PONTOS_ERRO);
            jogo->pontuacao -= PONTOS_ERRO;
            jogo->tabuleiro[l1][c1].estado = 0;
            jogo->tabuleiro[l2][c2].estado = 0;
        }

        salvar_jogo(jogo);
        pausar();
    }

    remover_jogo_salvo();

    int opcao_fim = 0;
    while (1) {
        limpar_tela();
        printf("=========================================\n");
        printf("       PARABENS! VOCE VENCEU O JOGO!     \n");
        printf("=========================================\n");
        printf(" Pontuacao Final: %d pontos\n", jogo->pontuacao);
        printf("-----------------------------------------\n");
        printf("1. Jogar novamente\n");
        printf("2. Retornar ao menu inicial\n");
        printf("3. Sair\n");
        printf("-----------------------------------------\n");
        printf("Escolha uma opcao: ");
        fflush(stdout);

        if (scanf("%d", &opcao_fim) != 1) {
            limpar_buffer();
            continue;
        }
        limpar_buffer();

        if (opcao_fim == 1) return 1;
        if (opcao_fim == 2) return 2;
        if (opcao_fim == 3) return 0;

        printf("Opcao invalida!\n");
        pausar();
    }
}

/* =========================================================================
 * FUNÇÕES UTILITÁRIAS DE TERMINAL
 * ========================================================================= */

void limpar_buffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

void limpar_tela(void) {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
    fflush(stdout);
}

void pausar(void) {
    printf("Pressione ENTER para continuar...");
    fflush(stdout);
    getchar();
}