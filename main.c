/*
 * JOGO DA MEMORIA - Algoritmos II - UTFPR Dois Vizinhos
 * Linguagem C + Allegro 5 (interface grafica)
 *
 * Compilar (Linux):
 *   gcc memoria.c -o memoria $(pkg-config --cflags --libs allegro-5 \
 *       allegro_font-5 allegro_ttf-5 allegro_primitives-5 allegro_image-5) -lm
 *
 * Requisitos atendidos:
 *  - Matriz de cartas alocada dinamicamente (Carta **)
 *  - Menu inicial: Novo Jogo / Carregar Jogo (so aparece se existir save) / Sair
 *  - Quantidade de cartas par, de 18 a 22
 *  - Cartas posicionadas aleatoriamente, pontuacao inicial 0
 *  - Salvar/carregar em arquivo binario (pontuacao, posicao e estado das cartas)
 *  - Sair e voltar ao menu a qualquer momento
 *  - Tela final: pontuacao, jogar novamente, menu inicial, sair
 *
 * Regras de pontuacao: acerto = +10 pontos, erro = -2 pontos.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <allegro5/allegro.h>
#include <allegro5/allegro_font.h>
#include <allegro5/allegro_ttf.h>
#include <allegro5/allegro_image.h>
#include <allegro5/allegro_primitives.h>

/* ---------------------------- CONSTANTES ---------------------------- */
#define LARGURA      900
#define ALTURA       700
#define ARQUIVO_SAVE "memoria.sav" // arquivo para armazenar dados
#define MIN_CARTAS   18
#define MAX_CARTAS   22
#define PTS_ACERTO   10
#define PTS_ERRO     2
#define ATRASO_ERRO  0.9      /* segundos que as cartas erradas ficam viradas */
#define CARTA_W      100
#define CARTA_H      115
#define ESPACO       12
#define TOPO_GRADE   105

/* Estados de uma carta */
enum { OCULTA = 0, VIRADA = 1, ENCONTRADA = 2, VAZIO = 3 };

/* Telas do programa */
enum { TELA_MENU, TELA_CONFIG, TELA_JOGO, TELA_FIM, TELA_SAIR };

/* ---------------------------- REGISTROS ----------------------------- */
typedef struct {
    int id;      /* identificador do par (0 .. n/2-1) */
    int estado;  /* OCULTA, VIRADA, ENCONTRADA ou VAZIO (preenchimento) */
} Carta;

typedef struct {         /* cabecalho gravado no arquivo binario */
    int n_cartas;
    int linhas;
    int colunas;
    int pontos;
    int encontrados;     /* pares ja encontrados */
} CabecalhoSave;

typedef struct {
    Carta **matriz;      /* matriz dinamica linhas x colunas, guarda id e estado*/
    int n_cartas, linhas, colunas;
    int pontos, encontrados;
    int sel_i[2], sel_j[2];  /* cartas viradas no turno atual */
    int n_sel; // numero de cartas selecionadas
    double t_sel;            /* instante que a 2a carta foi virada */
} Jogo;

typedef struct {
    float x, y, w, h;
    const char *texto;
} Botao;

/* ---------------------------- GLOBAIS ------------------------------- */
static ALLEGRO_FONT *fonte_p = NULL, *fonte_m = NULL, *fonte_g = NULL;
static ALLEGRO_BITMAP *fundo = NULL;   /* imagem de fundo (fundo.png), NULL porque ainda nao ha nenhuma imagem carregada ainda */
static Jogo jogo;
static int jogo_alocado = 0;

/* Paleta: 11 cores para ate 11 pares */
static const unsigned char PALETA[11][3] = {
    {231, 76, 60}, {52, 152, 219}, {46, 204, 113}, {241, 196, 15},
    {155, 89, 182}, {230, 126, 34}, {26, 188, 156}, {236, 100, 160},
    {120, 144, 156}, {139, 195, 74}, {0, 150, 136}
};

/* Desenha o fundo preenchendo a janela (corta as sobras, sem distorcer) */
static void desenhar_fundo(void) {
    if (!fundo) { al_clear_to_color(al_map_rgb(24, 32, 56)); return; }
    float iw = al_get_bitmap_width(fundo), ih = al_get_bitmap_height(fundo);
    float proporcao = (float)LARGURA / ALTURA;
    float sw = ih * proporcao, sh = ih;      /* recorte central da imagem */
    if (sw > iw) { sw = iw; sh = iw / proporcao; }
    al_draw_scaled_bitmap(fundo, (iw - sw) / 2, (ih - sh) / 2, sw, sh,
                          0, 0, LARGURA, ALTURA, 0);
}

/* ============================ FONTES ================================ */
/* Tenta carregar uma fonte TTF; se nao achar, usa a fonte embutida */
static ALLEGRO_FONT *carregar_fonte(int tamanho) {
    const char *caminhos[] = {
        "fonte.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf",
        "/Library/Fonts/Arial.ttf",
        "C:/Windows/Fonts/arialbd.ttf",
        NULL
    };
    for (int k = 0; caminhos[k]; k++) {
        ALLEGRO_FONT *f = al_load_ttf_font(caminhos[k], tamanho, 0);
        if (f) return f;
    }
    return al_create_builtin_font();
}

/* ======================= GERENCIAMENTO DO JOGO ====================== */
/* Define o numero de colunas conforme a quantidade de cartas */
static void calcular_grade(int n, int *linhas, int *colunas) {
    *colunas = (n == 20) ? 5 : 6;
    *linhas = (n + *colunas - 1) / *colunas;
}

/* Aloca dinamicamente a matriz de cartas do jogo */
static void alocar_matriz(Jogo *j) {
    j->matriz = (Carta **)malloc(j->linhas * sizeof(Carta *)); // Aloca espaco para ponteiros do tipo Carta cada posição vai apontar para o início de uma linha do tabuleiro
    for (int i = 0; i < j->linhas; i++)
        j->matriz[i] = (Carta *)malloc(j->colunas * sizeof(Carta));
}

/* Libera a matriz */
static void liberar_jogo(Jogo *j) {
    if (!jogo_alocado) return; // evita tentar liberar memoria se a matriz ainda nao foi alocada
    for (int i = 0; i < j->linhas; i++) free(j->matriz[i]);
    free(j->matriz);
    j->matriz = NULL;
    jogo_alocado = 0;
}

/* Cria um novo jogo com n cartas embaralhadas */
static void novo_jogo(int n) {
    liberar_jogo(&jogo); // se existe uma matriz de cartas alocada, libera antes de criar uma nova partida
    jogo.n_cartas = n;
    calcular_grade(n, &jogo.linhas, &jogo.colunas);
    jogo.pontos = 0;
    jogo.encontrados = 0;
    jogo.n_sel = 0;
    alocar_matriz(&jogo);
    jogo_alocado = 1;

    /* vetor com os pares: 0,0,1,1,2,2,... */
    int *ids = (int *)malloc(n * sizeof(int)); // identificadores
    for (int k = 0; k < n; k++) ids[k] = k / 2;

    /* embaralhamento */
    for (int k = n - 1; k > 0; k--) {
        int r = rand() % (k + 1);
        int tmp = ids[k]; ids[k] = ids[r]; ids[r] = tmp;
    }

    /* preenche a matriz; posicoes sobrando ficam VAZIO */
    int p = 0;
    for (int i = 0; i < jogo.linhas; i++)
        for (int c = 0; c < jogo.colunas; c++) {
            if (p < n) {
                jogo.matriz[i][c].id = ids[p++];
                jogo.matriz[i][c].estado = OCULTA;
            } else {
                jogo.matriz[i][c].id = -1;
                jogo.matriz[i][c].estado = VAZIO;
            }
        }
    free(ids);
}

/* ========================= ARQUIVO BINARIO ========================== */
// verifica se tem save
static int existe_save(void) {
    FILE *f = fopen(ARQUIVO_SAVE, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static void apagar_save(void) { remove(ARQUIVO_SAVE); }

/* Cartas viradas pendentes voltam a ficar ocultas antes de salvar */
static void desvirar_pendentes(Jogo *j) {
    for (int i = 0; i < j->linhas; i++)
        for (int c = 0; c < j->colunas; c++)
            if (j->matriz[i][c].estado == VIRADA)
                j->matriz[i][c].estado = OCULTA;
    j->n_sel = 0;
}

static int salvar_jogo(Jogo *j) {
    if (!jogo_alocado) return 0;
    desvirar_pendentes(j);
    FILE *f = fopen(ARQUIVO_SAVE, "wb");
    if (!f) return 0;
    CabecalhoSave h = { j->n_cartas, j->linhas, j->colunas, j->pontos, j->encontrados };
    fwrite(&h, sizeof(h), 1, f);
    for (int i = 0; i < j->linhas; i++)
        fwrite(j->matriz[i], sizeof(Carta), j->colunas, f);
    fclose(f);
    return 1;
}

static int carregar_jogo(void) {
    FILE *f = fopen(ARQUIVO_SAVE, "rb");
    if (!f) return 0;
    CabecalhoSave h;
    if (fread(&h, sizeof(h), 1, f) != 1 || h.n_cartas < MIN_CARTAS ||
        h.n_cartas > MAX_CARTAS || h.n_cartas % 2 != 0 ||
        h.linhas <= 0 || h.colunas <= 0 || h.linhas > 10 || h.colunas > 10) {
        fclose(f);
        return 0;
    }
    liberar_jogo(&jogo);
    jogo.n_cartas = h.n_cartas;
    jogo.linhas = h.linhas;
    jogo.colunas = h.colunas;
    jogo.pontos = h.pontos;
    jogo.encontrados = h.encontrados;
    jogo.n_sel = 0;
    alocar_matriz(&jogo);
    jogo_alocado = 1;
    for (int i = 0; i < jogo.linhas; i++)
        if (fread(jogo.matriz[i], sizeof(Carta), jogo.colunas, f) != (size_t)jogo.colunas) {
            fclose(f);
            liberar_jogo(&jogo);
            return 0;
        }
    fclose(f);
    return 1;
}

/* ============================ DESENHO =============================== */
static int dentro(Botao *b, float x, float y) {
    return x >= b->x && x <= b->x + b->w && y >= b->y && y <= b->y + b->h;
}

static void desenhar_botao(Botao *b, float mx, float my) {
    int hover = dentro(b, mx, my);
    ALLEGRO_COLOR fundo = hover ? al_map_rgb(79, 134, 247) : al_map_rgb(52, 101, 207);
    al_draw_filled_rounded_rectangle(b->x, b->y, b->x + b->w, b->y + b->h, 10, 10, fundo);
    al_draw_rounded_rectangle(b->x, b->y, b->x + b->w, b->y + b->h, 10, 10,
                              al_map_rgb(255, 255, 255), 2);
    al_draw_text(fonte_m, al_map_rgb(255, 255, 255), b->x + b->w / 2,
                 b->y + b->h / 2 - al_get_font_line_height(fonte_m) / 2,
                 ALLEGRO_ALIGN_CENTER, b->texto);
}

/* Desenha o simbolo (forma + cor + numero) de um par */
static void desenhar_simbolo(int id, float cx, float cy) {
    ALLEGRO_COLOR cor = al_map_rgb(PALETA[id % 11][0], PALETA[id % 11][1], PALETA[id % 11][2]);
    float r = 30;
    switch (id % 4) {
        case 0: al_draw_filled_circle(cx, cy - 8, r, cor); break;
        case 1: al_draw_filled_rectangle(cx - r, cy - 8 - r, cx + r, cy - 8 + r, cor); break;
        case 2: al_draw_filled_triangle(cx, cy - 8 - r, cx - r, cy - 8 + r, cx + r, cy - 8 + r, cor); break;
        default:
            al_draw_filled_triangle(cx, cy - 8 - r, cx - r, cy - 8, cx + r, cy - 8, cor);
            al_draw_filled_triangle(cx, cy - 8 + r, cx - r, cy - 8, cx + r, cy - 8, cor);
    }
    char num[8];
    sprintf(num, "%d", id + 1);
    al_draw_text(fonte_p, al_map_rgb(40, 40, 40), cx,
                 cy + 38 - al_get_font_line_height(fonte_p) / 2, ALLEGRO_ALIGN_CENTER, num);
}

/* Posicao (canto superior esquerdo) da carta [i][c] na tela */
static void posicao_carta(int i, int c, float *x, float *y) {
    float largura_total = jogo.colunas * CARTA_W + (jogo.colunas - 1) * ESPACO;
    float x0 = (LARGURA - largura_total) / 2.0f;
    *x = x0 + c * (CARTA_W + ESPACO);
    *y = TOPO_GRADE + i * (CARTA_H + ESPACO);
}

static void desenhar_jogo(float mx, float my, Botao *bs, int nb) {
    desenhar_fundo();
    char txt[64];
    sprintf(txt, "Pontuação: %d", jogo.pontos);
    al_draw_text(fonte_g, al_map_rgb(255, 255, 255), LARGURA / 2, 25, ALLEGRO_ALIGN_CENTER, txt);
    sprintf(txt, "Pares: %d / %d", jogo.encontrados, jogo.n_cartas / 2);
    al_draw_text(fonte_p, al_map_rgb(180, 200, 255), LARGURA / 2, 78, ALLEGRO_ALIGN_CENTER, txt);

    for (int i = 0; i < jogo.linhas; i++)
        for (int c = 0; c < jogo.colunas; c++) {
            Carta *ct = &jogo.matriz[i][c];
            if (ct->estado == VAZIO) continue;
            float x, y;
            posicao_carta(i, c, &x, &y);
            if (ct->estado == OCULTA) {
                int hover = mx >= x && mx <= x + CARTA_W && my >= y && my <= y + CARTA_H;
                al_draw_filled_rounded_rectangle(x, y, x + CARTA_W, y + CARTA_H, 12, 12,
                    hover ? al_map_rgb(100, 120, 200) : al_map_rgb(70, 90, 170));
                al_draw_rounded_rectangle(x + 8, y + 8, x + CARTA_W - 8, y + CARTA_H - 8, 8, 8,
                    al_map_rgb(200, 210, 255), 2);
                al_draw_text(fonte_g, al_map_rgb(200, 210, 255), x + CARTA_W / 2,
                    y + CARTA_H / 2 - al_get_font_line_height(fonte_g) / 2,
                    ALLEGRO_ALIGN_CENTER, "?");
            } else {  /* VIRADA ou ENCONTRADA */
                ALLEGRO_COLOR fundo = (ct->estado == ENCONTRADA) ? al_map_rgb(200, 235, 200)
                                                                 : al_map_rgb(250, 250, 250);
                al_draw_filled_rounded_rectangle(x, y, x + CARTA_W, y + CARTA_H, 12, 12, fundo);
                if (ct->estado == ENCONTRADA)
                    al_draw_rounded_rectangle(x, y, x + CARTA_W, y + CARTA_H, 12, 12,
                                              al_map_rgb(46, 160, 67), 3);
                desenhar_simbolo(ct->id, x + CARTA_W / 2, y + CARTA_H / 2 - 5);
            }
        }
    for (int k = 0; k < nb; k++) desenhar_botao(&bs[k], mx, my);
    al_flip_display();
}

static void desenhar_titulo(const char *t) {
    desenhar_fundo();
    al_draw_text(fonte_g, al_map_rgb(255, 255, 255), LARGURA / 2, 100, ALLEGRO_ALIGN_CENTER, t);
}

/* ============================ LOGICA ================================ */
/* Retorna a carta clicada em (*pi,*pj); 1 se achou */
static int carta_em(float mx, float my, int *pi, int *pj) {
    for (int i = 0; i < jogo.linhas; i++)
        for (int c = 0; c < jogo.colunas; c++) {
            float x, y;
            posicao_carta(i, c, &x, &y);
            if (mx >= x && mx <= x + CARTA_W && my >= y && my <= y + CARTA_H) {
                *pi = i; *pj = c;
                return 1;
            }
        }
    return 0;
}

/* Trata o clique em uma carta oculta */
static void clicar_carta(int i, int c) {
    if (jogo.n_sel >= 2) return;                     /* aguardando resolver */
    if (jogo.matriz[i][c].estado != OCULTA) return;  /* so cartas ocultas */
    jogo.matriz[i][c].estado = VIRADA;
    jogo.sel_i[jogo.n_sel] = i;
    jogo.sel_j[jogo.n_sel] = c;
    jogo.n_sel++;
    if (jogo.n_sel == 2) jogo.t_sel = al_get_time();
}

/* Verifica o par escolhido (chamada depois do atraso) */
static void resolver_turno(void) {
    Carta *a = &jogo.matriz[jogo.sel_i[0]][jogo.sel_j[0]];
    Carta *b = &jogo.matriz[jogo.sel_i[1]][jogo.sel_j[1]];
    if (a->id == b->id) {            /* par igual: pontua e remove (marca encontrada) */
        a->estado = b->estado = ENCONTRADA;
        jogo.pontos += PTS_ACERTO;
        jogo.encontrados++;
    } else {                         /* diferente: vira para baixo e perde pontos */
        a->estado = b->estado = OCULTA;
        jogo.pontos -= PTS_ERRO;
    }
    jogo.n_sel = 0;
}

/* ============================== MAIN ================================ */
int main(void) {
    srand((unsigned)time(NULL));

    if (!al_init() || !al_init_primitives_addon() || !al_install_mouse() ||
        !al_install_keyboard() || !al_init_font_addon() || !al_init_ttf_addon() || !al_init_image_addon()) {
        fprintf(stderr, "Falha ao iniciar o Allegro 5.\n");
        return 1;
    }
    ALLEGRO_DISPLAY *disp = al_create_display(LARGURA, ALTURA);
    ALLEGRO_TIMER *timer = al_create_timer(1.0 / 60.0);
    ALLEGRO_EVENT_QUEUE *fila = al_create_event_queue();
    if (!disp || !timer || !fila) {
        fprintf(stderr, "Falha ao criar display/timer/fila.\n");
        return 1;
    }
    al_set_window_title(disp, "Jogo da Memória - UTFPR");
    al_register_event_source(fila, al_get_display_event_source(disp));
    al_register_event_source(fila, al_get_mouse_event_source());
    al_register_event_source(fila, al_get_keyboard_event_source());
    al_register_event_source(fila, al_get_timer_event_source(timer));

    /* suaviza a imagem ao reduzir (precisa ser definido antes de carregar) */
    al_set_new_bitmap_flags(ALLEGRO_MIN_LINEAR | ALLEGRO_MAG_LINEAR);
    fundo = al_load_bitmap("fundo.png");
    if (!fundo) fprintf(stderr, "Aviso: fundo.png nao encontrado, usando cor solida.\n");

    fonte_p = carregar_fonte(20);
    fonte_m = carregar_fonte(26);
    fonte_g = carregar_fonte(44);

    int tela = TELA_MENU;
    int n_config = MIN_CARTAS;     /* quantidade escolhida na tela de configuracao */
    float mx = 0, my = 0;
    int redesenhar = 1;
    al_start_timer(timer);

    while (tela != TELA_SAIR) {
        ALLEGRO_EVENT ev;
        al_wait_for_event(fila, &ev);
        int clique = 0;

        if (ev.type == ALLEGRO_EVENT_DISPLAY_CLOSE) {
            /* fechar a janela: salva se estiver no meio de uma partida */
            if (tela == TELA_JOGO) salvar_jogo(&jogo);
            tela = TELA_SAIR;
            break;
        } else if (ev.type == ALLEGRO_EVENT_MOUSE_AXES) {
            mx = ev.mouse.x; my = ev.mouse.y;
        } else if (ev.type == ALLEGRO_EVENT_MOUSE_BUTTON_DOWN && ev.mouse.button == 1) {
            mx = ev.mouse.x; my = ev.mouse.y;
            clique = 1;
        } else if (ev.type == ALLEGRO_EVENT_KEY_DOWN && ev.keyboard.keycode == ALLEGRO_KEY_ESCAPE) {
            if (tela == TELA_JOGO) { salvar_jogo(&jogo); tela = TELA_MENU; }
            else if (tela == TELA_CONFIG || tela == TELA_FIM) tela = TELA_MENU;
            else if (tela == TELA_MENU) tela = TELA_SAIR;
        } else if (ev.type == ALLEGRO_EVENT_TIMER) {
            redesenhar = 1;
            /* resolve o turno apos o atraso */
            if (tela == TELA_JOGO && jogo.n_sel == 2 &&
                al_get_time() - jogo.t_sel >= ATRASO_ERRO) {
                resolver_turno();
                if (jogo.encontrados == jogo.n_cartas / 2) {  /* fim de jogo */
                    apagar_save();
                    tela = TELA_FIM;
                }
            }
        }

        /* ---------------------------- MENU ---------------------------- */
        if (tela == TELA_MENU) {
            int tem_save = existe_save();
            Botao bs[3]; int nb = 0;
            float y = 250;
            bs[nb++] = (Botao){LARGURA / 2 - 150, y, 300, 60, "Novo Jogo"}; y += 85;
            if (tem_save) { bs[nb++] = (Botao){LARGURA / 2 - 150, y, 300, 60, "Carregar Jogo"}; y += 85; }
            bs[nb++] = (Botao){LARGURA / 2 - 150, y, 300, 60, "Sair"};

            if (clique) {
                int k = 0;
                if (dentro(&bs[k++], mx, my)) tela = TELA_CONFIG;
                else if (tem_save && dentro(&bs[k++], mx, my)) {
                    if (carregar_jogo()) tela = TELA_JOGO;
                    else apagar_save();           /* arquivo invalido */
                } else if (dentro(&bs[k], mx, my)) tela = TELA_SAIR;
                continue;
            }
            if (redesenhar && al_is_event_queue_empty(fila)) {
                desenhar_titulo("Jogo da Memória");
                for (int k = 0; k < nb; k++) desenhar_botao(&bs[k], mx, my);
                al_flip_display();
                redesenhar = 0;
            }
        }
        /* ------------------------ CONFIGURACAO ------------------------ */
        else if (tela == TELA_CONFIG) {
            Botao menos = {LARGURA / 2 - 190, 300, 70, 60, "-"};
            Botao mais  = {LARGURA / 2 + 120, 300, 70, 60, "+"};
            Botao ini   = {LARGURA / 2 - 150, 430, 300, 60, "Iniciar"};
            Botao volt  = {LARGURA / 2 - 150, 510, 300, 60, "Voltar"};
            if (clique) {
                if (dentro(&menos, mx, my) && n_config > MIN_CARTAS) n_config -= 2;
                else if (dentro(&mais, mx, my) && n_config < MAX_CARTAS) n_config += 2;
                else if (dentro(&ini, mx, my)) { novo_jogo(n_config); tela = TELA_JOGO; }
                else if (dentro(&volt, mx, my)) tela = TELA_MENU;
                continue;
            }
            if (redesenhar && al_is_event_queue_empty(fila)) {
                desenhar_titulo("Novo Jogo");
                al_draw_text(fonte_m, al_map_rgb(180, 200, 255), LARGURA / 2, 240,
                             ALLEGRO_ALIGN_CENTER, "Quantidade de cartas (18 a 22, par)");
                char t[16]; sprintf(t, "%d", n_config);
                al_draw_text(fonte_g, al_map_rgb(255, 255, 255), LARGURA / 2, 305,
                             ALLEGRO_ALIGN_CENTER, t);
                desenhar_botao(&menos, mx, my); desenhar_botao(&mais, mx, my);
                desenhar_botao(&ini, mx, my);   desenhar_botao(&volt, mx, my);
                al_flip_display();
                redesenhar = 0;
            }
        }
        /* ------------------------------ JOGO ------------------------------ */
        else if (tela == TELA_JOGO) {
            Botao bs[3] = {
                {40,  625, 200, 50, "Menu inicial"},
                {350, 625, 200, 50, "Salvar"},
                {660, 625, 200, 50, "Sair"}
            };
            if (clique) {
                int i, c;
                if (dentro(&bs[0], mx, my)) { salvar_jogo(&jogo); tela = TELA_MENU; }
                else if (dentro(&bs[1], mx, my)) salvar_jogo(&jogo);
                else if (dentro(&bs[2], mx, my)) { salvar_jogo(&jogo); tela = TELA_SAIR; }
                else if (carta_em(mx, my, &i, &c)) clicar_carta(i, c);
                continue;
            }
            if (redesenhar && al_is_event_queue_empty(fila)) {
                desenhar_jogo(mx, my, bs, 3);
                redesenhar = 0;
            }
        }
        /* ------------------------------ FIM ------------------------------ */
        else if (tela == TELA_FIM) {
            Botao bs[3] = {
                {LARGURA / 2 - 150, 330, 300, 60, "Jogar novamente"},
                {LARGURA / 2 - 150, 410, 300, 60, "Menu inicial"},
                {LARGURA / 2 - 150, 490, 300, 60, "Sair"}
            };
            if (clique) {
                if (dentro(&bs[0], mx, my)) { novo_jogo(jogo.n_cartas); tela = TELA_JOGO; }
                else if (dentro(&bs[1], mx, my)) tela = TELA_MENU;
                else if (dentro(&bs[2], mx, my)) tela = TELA_SAIR;
                continue;
            }
            if (redesenhar && al_is_event_queue_empty(fila)) {
                desenhar_titulo("Fim de Jogo!");
                char t[64]; sprintf(t, "Pontuação final: %d", jogo.pontos);
                al_draw_text(fonte_m, al_map_rgb(255, 230, 120), LARGURA / 2, 220,
                             ALLEGRO_ALIGN_CENTER, t);
                for (int k = 0; k < 3; k++) desenhar_botao(&bs[k], mx, my);
                al_flip_display();
                redesenhar = 0;
            }
        }
    }

    /* libera recursos */
    liberar_jogo(&jogo);
    if (fundo) al_destroy_bitmap(fundo);
    al_destroy_font(fonte_p); al_destroy_font(fonte_m); al_destroy_font(fonte_g);
    al_destroy_timer(timer);
    al_destroy_event_queue(fila);
    al_destroy_display(disp);
    return 0;
}