#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <allegro5/allegro.h>
#include <allegro5/allegro_primitives.h>
#include <allegro5/allegro_font.h>

#define LARGURA 1024
#define ALTURA  540
#define ARQUIVO_SAVE "save_memoria.bin"
#define PONTOS_ACERTO 10
#define PONTOS_ERRO 2

typedef struct {
    char simbolo;
    int estado; /* 0 = oculta, 1 = virada no turno, 2 = encontrada/removida */
} Carta;

typedef struct {
    int linhas;
    int colunas;
    int total_cartas;
    int pares_restantes;
    int pontuacao;
    Carta **tabuleiro;
} Jogo;

typedef enum {
    TELA_MENU,
    TELA_QTD_CARTAS,
    TELA_JOGO,
    TELA_FIM
} Tela;

Carta** alocar_matriz(int linhas, int colunas) {
    Carta **matriz = (Carta **)malloc((size_t)linhas * sizeof(Carta *));
    if (!matriz) exit(EXIT_FAILURE);
    for (int i = 0; i < linhas; i++) {
        matriz[i] = (Carta *)malloc((size_t)colunas * sizeof(Carta));
        if (!matriz[i]) exit(EXIT_FAILURE);
    }
    return matriz;
}

void liberar_matriz(Carta **matriz, int linhas) {
    if (!matriz) return;
    for (int i = 0; i < linhas; i++) free(matriz[i]);
    free(matriz);
}

int existe_jogo_salvo(void) {
    FILE *fp = fopen(ARQUIVO_SAVE, "rb");
    if (!fp) return 0;
    fclose(fp);
    return 1;
}

void salvar_jogo(const Jogo *jogo) {
    FILE *fp = fopen(ARQUIVO_SAVE, "wb");
    if (!fp) return;
    fwrite(&jogo->linhas, sizeof(int), 1, fp);
    fwrite(&jogo->colunas, sizeof(int), 1, fp);
    fwrite(&jogo->total_cartas, sizeof(int), 1, fp);
    fwrite(&jogo->pares_restantes, sizeof(int), 1, fp);
    fwrite(&jogo->pontuacao, sizeof(int), 1, fp);
    for (int i = 0; i < jogo->linhas; i++) {
        fwrite(jogo->tabuleiro[i], sizeof(Carta), jogo->colunas, fp);
    }
    fclose(fp);
}

int carregar_jogo(Jogo *jogo) {
    FILE *fp = fopen(ARQUIVO_SAVE, "rb");
    if (!fp) return 0;
    if (fread(&jogo->linhas, sizeof(int), 1, fp) != 1 ||
        fread(&jogo->colunas, sizeof(int), 1, fp) != 1 ||
        fread(&jogo->total_cartas, sizeof(int), 1, fp) != 1 ||
        fread(&jogo->pares_restantes, sizeof(int), 1, fp) != 1 ||
        fread(&jogo->pontuacao, sizeof(int), 1, fp) != 1) {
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
        for (int j = 0; j < jogo->colunas; j++) {
            if (jogo->tabuleiro[i][j].estado == 1) jogo->tabuleiro[i][j].estado = 0;
        }
    }
    fclose(fp);
    return 1;
}

void embaralhar_vetor(char *vetor, int tamanho) {
    for (int i = tamanho - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        char tmp = vetor[i];
        vetor[i] = vetor[j];
        vetor[j] = tmp;
    }
}

void inicializar_jogo(Jogo *jogo, int total_cartas) {
    jogo->linhas = 2;
    jogo->colunas = total_cartas / 2;
    jogo->total_cartas = total_cartas;
    jogo->pares_restantes = total_cartas / 2;
    jogo->pontuacao = 0;
    jogo->tabuleiro = alocar_matriz(jogo->linhas, jogo->colunas);

    char *simbolos = (char *)malloc((size_t)total_cartas * sizeof(char));
    if (!simbolos) exit(EXIT_FAILURE);

    for (int i = 0; i < total_cartas / 2; i++) {
        char letra = (char)('A' + i);
        simbolos[2 * i] = letra;
        simbolos[2 * i + 1] = letra;
    }
    embaralhar_vetor(simbolos, total_cartas);

    int k = 0;
    for (int i = 0; i < jogo->linhas; i++) {
        for (int j = 0; j < jogo->colunas; j++) {
            jogo->tabuleiro[i][j].simbolo = simbolos[k++];
            jogo->tabuleiro[i][j].estado = 0;
        }
    }
    free(simbolos);
}

static int clique_em_retangulo(int mx, int my, float x1, float y1, float x2, float y2) {
    return (mx >= x1 && mx <= x2 && my >= y1 && my <= y2);
}

static void calcular_layout_carta(const Jogo *jogo, int l, int c,
                                  float *x1, float *y1, float *x2, float *y2) {
    float margem_x = 40.0f;
    float topo_y = 110.0f;
    float espaco = 10.0f;
    float largura_util = LARGURA - 2.0f * margem_x - (jogo->colunas - 1) * espaco;
    float cw = largura_util / jogo->colunas;
    float ch = 130.0f;

    *x1 = margem_x + c * (cw + espaco);
    *y1 = topo_y + l * (ch + espaco + 25.0f);
    *x2 = *x1 + cw;
    *y2 = *y1 + ch;
}

static void desenhar_botao(ALLEGRO_FONT *font, float x1, float y1, float x2, float y2, const char *texto) {
    al_draw_filled_rounded_rectangle(x1, y1, x2, y2, 8, 8, al_map_rgb(55, 65, 85));
    al_draw_rounded_rectangle(x1, y1, x2, y2, 8, 8, al_map_rgb(140, 170, 220), 2);
    al_draw_text(font, al_map_rgb(245, 245, 245), (x1 + x2) / 2.0f, (y1 + y2) / 2.0f - 4,
                 ALLEGRO_ALIGN_CENTRE, texto);
}

static void desenhar_jogo(ALLEGRO_FONT *font, const Jogo *jogo, const char *msg) {
    al_clear_to_color(al_map_rgb(24, 28, 36));

    al_draw_textf(font, al_map_rgb(255, 255, 255), 40, 25, ALLEGRO_ALIGN_LEFT,
                  "JOGO DA MEMORIA  |  PONTUACAO: %d  |  PARES RESTANTES: %d",
                  jogo->pontuacao, jogo->pares_restantes);

    desenhar_botao(font, LARGURA - 310, 18, LARGURA - 170, 52, "Menu");
    desenhar_botao(font, LARGURA - 155, 18, LARGURA - 40, 52, "Sair");

    for (int i = 0; i < jogo->linhas; i++) {
        for (int j = 0; j < jogo->colunas; j++) {
            float x1, y1, x2, y2;
            calcular_layout_carta(jogo, i, j, &x1, &y1, &x2, &y2);
            int est = jogo->tabuleiro[i][j].estado;

            if (est == 0) {
                al_draw_filled_rounded_rectangle(x1, y1, x2, y2, 8, 8, al_map_rgb(45, 85, 145));
                al_draw_rounded_rectangle(x1, y1, x2, y2, 8, 8, al_map_rgb(130, 180, 255), 2);
                al_draw_text(font, al_map_rgb(255, 255, 255), (x1 + x2) / 2.0f, (y1 + y2) / 2.0f - 4,
                             ALLEGRO_ALIGN_CENTRE, "?");
            } else if (est == 1) {
                al_draw_filled_rounded_rectangle(x1, y1, x2, y2, 8, 8, al_map_rgb(235, 240, 248));
                al_draw_rounded_rectangle(x1, y1, x2, y2, 8, 8, al_map_rgb(40, 160, 90), 3);
                char txt[2] = { jogo->tabuleiro[i][j].simbolo, '\0' };
                al_draw_text(font, al_map_rgb(20, 20, 20), (x1 + x2) / 2.0f, (y1 + y2) / 2.0f - 4,
                             ALLEGRO_ALIGN_CENTRE, txt);
            }
        }
    }

    al_draw_text(font, al_map_rgb(255, 220, 110), 40, ALTURA - 40, ALLEGRO_ALIGN_LEFT, msg);
    al_flip_display();
}

int main(void) {
    srand((unsigned int)time(NULL));

    if (!al_init()) return -1;
    al_init_primitives_addon();
    al_init_font_addon();
    al_install_mouse();

    ALLEGRO_DISPLAY *disp = al_create_display(LARGURA, ALTURA);
    if (!disp) return -1;
    al_set_window_title(disp, "Jogo da Memoria - Allegro 5");

    ALLEGRO_FONT *font = al_create_builtin_font();
    ALLEGRO_EVENT_QUEUE *fila = al_create_event_queue();
    al_register_event_source(fila, al_get_display_event_source(disp));
    al_register_event_source(fila, al_get_mouse_event_source());

    Tela tela = TELA_MENU;
    Jogo jogo = {0};
    int tem_carta1 = 0, l1 = -1, c1 = -1;
    char mensagem[128] = "Clique na primeira carta.";
    int rodando = 1;

    while (rodando) {
        if (tela == TELA_MENU) {
            int tem_save = existe_jogo_salvo();
            al_clear_to_color(al_map_rgb(24, 28, 36));
            al_draw_text(font, al_map_rgb(255, 255, 255), LARGURA / 2.0f, 90,
                         ALLEGRO_ALIGN_CENTRE, "JOGO DA MEMORIA - ALLEGRO 5");

            desenhar_botao(font, 360, 170, 664, 220, "Novo Jogo");
            if (tem_save) {
                desenhar_botao(font, 360, 240, 664, 290, "Carregar Jogo");
                desenhar_botao(font, 360, 310, 664, 360, "Sair");
            } else {
                desenhar_botao(font, 360, 240, 664, 290, "Sair");
            }
            al_flip_display();

            ALLEGRO_EVENT ev;
            al_wait_for_event(fila, &ev);
            if (ev.type == ALLEGRO_EVENT_DISPLAY_CLOSE) {
                rodando = 0;
            } else if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) {
                int mx = ev.mouse.x, my = ev.mouse.y;
                if (clique_em_retangulo(mx, my, 360, 170, 664, 220)) {
                    tela = TELA_QTD_CARTAS;
                } else if (tem_save && clique_em_retangulo(mx, my, 360, 240, 664, 290)) {
                    if (carregar_jogo(&jogo)) {
                        tem_carta1 = 0;
                        snprintf(mensagem, sizeof(mensagem), "Jogo carregado! Clique na primeira carta.");
                        tela = TELA_JOGO;
                    }
                } else if ((tem_save && clique_em_retangulo(mx, my, 360, 310, 664, 360)) ||
                           (!tem_save && clique_em_retangulo(mx, my, 360, 240, 664, 290))) {
                    rodando = 0;
                }
            }
        } else if (tela == TELA_QTD_CARTAS) {
            al_clear_to_color(al_map_rgb(24, 28, 36));
            al_draw_text(font, al_map_rgb(255, 255, 255), LARGURA / 2.0f, 110,
                         ALLEGRO_ALIGN_CENTRE, "ESCOLHA A QUANTIDADE DE CARTAS (PAR: 18 A 22)");

            desenhar_botao(font, 182, 195, 382, 285, "18 Cartas");
            desenhar_botao(font, 412, 195, 612, 285, "20 Cartas");
            desenhar_botao(font, 642, 195, 842, 285, "22 Cartas");
            desenhar_botao(font, 412, 320, 612, 370, "Voltar");
            al_flip_display();

            ALLEGRO_EVENT ev;
            al_wait_for_event(fila, &ev);
            if (ev.type == ALLEGRO_EVENT_DISPLAY_CLOSE) {
                rodando = 0;
            } else if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) {
                int mx = ev.mouse.x, my = ev.mouse.y, qtd = 0;
                if (clique_em_retangulo(mx, my, 220, 210, 420, 270)) qtd = 18;
                else if (clique_em_retangulo(mx, my, 412, 210, 612, 270)) qtd = 20;
                else if (clique_em_retangulo(mx, my, 604, 210, 804, 270)) qtd = 22;
                else if (clique_em_retangulo(mx, my, 412, 310, 612, 360)) {
                    tela = TELA_MENU;
                    continue;
                }

                if (qtd != 0) {
                    inicializar_jogo(&jogo, qtd);
                    salvar_jogo(&jogo);
                    tem_carta1 = 0;
                    snprintf(mensagem, sizeof(mensagem), "Nova partida (%d cartas)! Clique na primeira carta.", qtd);
                    tela = TELA_JOGO;
                }
            }
        } else if (tela == TELA_JOGO) {
            desenhar_jogo(font, &jogo, mensagem);

            ALLEGRO_EVENT ev;
            al_wait_for_event(fila, &ev);
            if (ev.type == ALLEGRO_EVENT_DISPLAY_CLOSE) {
                salvar_jogo(&jogo);
                liberar_matriz(jogo.tabuleiro, jogo.linhas);
                rodando = 0;
            } else if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) {
                int mx = ev.mouse.x, my = ev.mouse.y;

                if (clique_em_retangulo(mx, my, LARGURA - 310, 18, LARGURA - 170, 52)) {
                    if (tem_carta1) jogo.tabuleiro[l1][c1].estado = 0;
                    salvar_jogo(&jogo);
                    liberar_matriz(jogo.tabuleiro, jogo.linhas);
                    jogo.tabuleiro = NULL;
                    tela = TELA_MENU;
                    continue;
                }
                if (clique_em_retangulo(mx, my, LARGURA - 155, 18, LARGURA - 40, 52)) {
                    if (tem_carta1) jogo.tabuleiro[l1][c1].estado = 0;
                    salvar_jogo(&jogo);
                    liberar_matriz(jogo.tabuleiro, jogo.linhas);
                    jogo.tabuleiro = NULL;
                    rodando = 0;
                    continue;
                }

                for (int i = 0; i < jogo.linhas; i++) {
                    for (int j = 0; j < jogo.colunas; j++) {
                        float x1, y1, x2, y2;
                        calcular_layout_carta(&jogo, i, j, &x1, &y1, &x2, &y2);
                        if (clique_em_retangulo(mx, my, x1, y1, x2, y2) && jogo.tabuleiro[i][j].estado == 0) {
                            jogo.tabuleiro[i][j].estado = 1;
                            if (!tem_carta1) {
                                l1 = i;
                                c1 = j;
                                tem_carta1 = 1;
                                snprintf(mensagem, sizeof(mensagem), "Carta 1 virada (%c). Escolha a segunda.",
                                         jogo.tabuleiro[i][j].simbolo);
                            } else {
                                desenhar_jogo(font, &jogo, "Verificando par...");
                                al_rest(0.8);

                                if (jogo.tabuleiro[l1][c1].simbolo == jogo.tabuleiro[i][j].simbolo) {
                                    jogo.tabuleiro[l1][c1].estado = 2;
                                    jogo.tabuleiro[i][j].estado = 2;
                                    jogo.pontuacao += PONTOS_ACERTO;
                                    jogo.pares_restantes--;
                                    snprintf(mensagem, sizeof(mensagem), "Par encontrado! +%d pontos.", PONTOS_ACERTO);
                                } else {
                                    jogo.tabuleiro[l1][c1].estado = 0;
                                    jogo.tabuleiro[i][j].estado = 0;
                                    jogo.pontuacao -= PONTOS_ERRO;
                                    snprintf(mensagem, sizeof(mensagem), "Cartas diferentes! -%d pontos.", PONTOS_ERRO);
                                }

                                tem_carta1 = 0;
                                salvar_jogo(&jogo);

                                if (jogo.pares_restantes == 0) {
                                    remove(ARQUIVO_SAVE);
                                    tela = TELA_FIM;
                                }
                            }
                        }
                    }
                }
            }
        } else if (tela == TELA_FIM) {
            al_clear_to_color(al_map_rgb(24, 28, 36));
            al_draw_text(font, al_map_rgb(120, 230, 150), LARGURA / 2.0f, 110,
                         ALLEGRO_ALIGN_CENTRE, "PARABENS! VOCE CONCLUIU O JOGO!");
            al_draw_textf(font, al_map_rgb(255, 255, 255), LARGURA / 2.0f, 155,
                          ALLEGRO_ALIGN_CENTRE, "Pontuacao final: %d", jogo.pontuacao);

            desenhar_botao(font, 360, 210, 664, 260, "Jogar Novamente");
            desenhar_botao(font, 360, 280, 664, 330, "Menu Inicial");
            desenhar_botao(font, 360, 350, 664, 400, "Sair");
            al_flip_display();

            ALLEGRO_EVENT ev;
            al_wait_for_event(fila, &ev);
            if (ev.type == ALLEGRO_EVENT_DISPLAY_CLOSE) {
                liberar_matriz(jogo.tabuleiro, jogo.linhas);
                jogo.tabuleiro = NULL;
                rodando = 0;
            } else if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) {
                int mx = ev.mouse.x, my = ev.mouse.y;
                if (clique_em_retangulo(mx, my, 360, 210, 664, 260)) {
                    int qtd = jogo.total_cartas;
                    liberar_matriz(jogo.tabuleiro, jogo.linhas);
                    inicializar_jogo(&jogo, qtd);
                    salvar_jogo(&jogo);
                    tem_carta1 = 0;
                    snprintf(mensagem, sizeof(mensagem), "Nova partida! Clique na primeira carta.");
                    tela = TELA_JOGO;
                } else if (clique_em_retangulo(mx, my, 360, 280, 664, 330)) {
                    liberar_matriz(jogo.tabuleiro, jogo.linhas);
                    jogo.tabuleiro = NULL;
                    tela = TELA_MENU;
                } else if (clique_em_retangulo(mx, my, 360, 350, 664, 400)) {
                    liberar_matriz(jogo.tabuleiro, jogo.linhas);
                    jogo.tabuleiro = NULL;
                    rodando = 0;
                }
            }
        }
    }

    if (jogo.tabuleiro) liberar_matriz(jogo.tabuleiro, jogo.linhas);
    al_destroy_event_queue(fila);
    al_destroy_font(font);
    al_destroy_display(disp);
    return 0;
}