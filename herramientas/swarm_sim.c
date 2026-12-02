/*
 * swarm_sim - herramienta de desarrollo: juega muchas partidas de swarm sin ventana,
 * con un bot, y resume cuánto duran. Sirve para ajustar la curva de dificultad
 * (ideas/swarm.md). No forma parte del widget: la compila y corre simular.ps1.
 *
 * Incluye swarm.c tal cual (la misma lógica que el widget) y reemplaza su main.
 * Tres bots (ver bot()); el jugador y el que huye eligen las tarjetas al azar, el que
 * arrastra al grupo prefiere velocidad y vida (la build de esquivar).
 *
 * Uso: swarm_sim.exe [partidas por ataque inicial] [semilla] [ms de reacción del bot]
 *                    [minuto de inicio, como SWARM_START] [bot: 0 todos, 1, 2 o 3]
 *                    [esquivar la embestida: 1 sí (por defecto), 0 no]
 */
#define main swarm_main
#include "../widgets/swarm/swarm.c"
#undef main

#include <stdio.h>
#include <stdlib.h>

#define DT (1.0f / FPS_MOVE)
#define MAX_T 1800.0f   /* corta a los 30 min */
static int REACT = 8;   /* pasos entre decisiones del bot: 8 / 45 = ~175 ms, como una persona (calibrado) */

/* Bots: deciden qué teclas mantiene pulsadas en este paso.
 *   BOT_PLAYER: como una persona: esquiva lo cercano, va por las gemas y, si su ataque
 *               es de cerca, se acerca a los enemigos hasta tenerlos a tiro.
 *   BOT_RUNNER: solo huye (nunca se acerca a nada): mide si escapar sin pelear alcanza.
 *   BOT_KITER:  arrastra al grupo, como lo juega una persona con experiencia: gira
 *               alrededor del centro de la masa cercana a ~60–110 px, con la masa
 *               siempre a un costado, y recoge las gemas que le quedan cerca. */
enum { BOT_PLAYER, BOT_RUNNER, BOT_KITER, BOT_COUNT };
static int bot_mode;
static float wander;

static Enemy *nearest(float maxd) {
    Enemy *b = NULL; float bd = maxd * maxd;
    for (int i = 0; i < MAXE; i++) if (en[i].alive) {
        float dx = en[i].x - px, dy = en[i].y - py, d = dx * dx + dy * dy;
        if (d < bd) { bd = d; b = &en[i]; }
    }
    return b;
}

static float reach(void) {   /* hasta dónde llega su ataque de cerca (0 = solo disparo) */
    if (lvl[IT_SHOT]) return 0;
    float r = 0;
    if (lvl[IT_AURA]) r = AURA_R[lvl[IT_AURA] - 1] * area_mul();
    if (lvl[IT_ORBIT]) { float o = ORB_R[lvl[IT_ORBIT] - 1] * area_mul(); if (o > r) r = o; }
    if (lvl[IT_WAVE]) { float w = WAVE_R[lvl[IT_WAVE] - 1] * area_mul(); if (w > r) r = w; }
    return r;
}

/* esquivar la embestida: si estás en el camino que marca la línea de aviso (o el que
 * recorre el jefe embistiendo), sal hacia el costado más cercano. Lo hacen los tres
 * bots, como una persona que mira la línea; el tiempo de reacción es el de REACT.
 * Devuelve 1 si hay que esquivar (y la dirección en *ox, *oy). */
static int dodge = 1;
static int dodge_charge(float *ox, float *oy) {
    for (int i = 0; i < MAXE; i++) {
        Enemy *e = &en[i];
        if (!e->alive || e->type != EN_BOSS || e->ch_far || (e->ch_ph != CH_AIM && e->ch_ph != CH_DASH)) continue;
        float rx = px - e->x, ry = py - e->y;
        float along = rx * e->ch_dx + ry * e->ch_dy;            /* cuánto adelante del jefe */
        float side = -rx * e->ch_dy + ry * e->ch_dx;            /* a qué lado de la línea */
        float half = EN_SIZE[EN_BOSS] / 2 + 6 + 8;              /* lo que toca, más un margen */
        if (along < -half || along > e->ch_len + half || fabsf(side) > half) continue;
        /* hacia el costado al que ya ibas (no invierte el rumbo); si ibas de frente o
         * quieto, al más cercano */
        float s = side >= 0 ? 1.0f : -1.0f;
        float go = -*ox * e->ch_dy + *oy * e->ch_dx;   /* *ox, *oy traen hacia dónde ibas */
        if (fabsf(go) > 0.3f) s = go > 0 ? 1.0f : -1.0f;
        *ox = -e->ch_dy * s; *oy = e->ch_dx * s;
        return 1;
    }
    return 0;
}

/* salto: si estás dentro del círculo (o cerca del borde), sal por el lado con menos
 * enemigos a la salida, prefiriendo seguir hacia donde ibas (como una persona que mira
 * el círculo y la masa). Devuelve 1 si hay que esquivar. */
/* s desde que aparece el círculo hasta que el bot empieza a salir (SIM_JUMP_DELAY en ms).
 * Calibrado con tus trazas (2026-12-02): con 350 ms queda fuera al caer el 78 % sin
 * velocidad (tú 77 %) y el 97 % con velocidad 5 (tú 100 %); sin demora, 98–99 %. */
static float jump_delay = 0.35f;
static int dodge_jump(float *ox, float *oy) {
    for (int i = 0; i < MAXE; i++) {
        Enemy *e = &en[i];
        if (!e->alive || !airborne(e)) continue;
        if (e->ch_len - e->ch_t < jump_delay) continue;   /* todavía no reaccionó al círculo */
        float rx = px - e->jx1, ry = py - e->jy1;
        if (rx * rx + ry * ry > (JP_R + 10) * (JP_R + 10)) continue;
        float best = 1e9f, bx = *ox, by = *oy;
        for (int k = 0; k < 8; k++) {
            float a = k * PI / 4, dx = cosf(a), dy = sinf(a);
            float qx = e->jx1 + dx * (JP_R + 14), qy = e->jy1 + dy * (JP_R + 14);
            float score = 0;
            for (int j = 0; j < MAXE; j++) if (en[j].alive && &en[j] != e) {
                float ex = en[j].x - qx, ey = en[j].y - qy;
                if (ex * ex + ey * ey < 28 * 28) score += 1;
            }
            float rest = (qx - px) * (qx - px) + (qy - py) * (qy - py);   /* lo que falta recorrer */
            score += sqrtf(rest) / 30 - (dx * *ox + dy * *oy) * 0.5f;
            if (score < best) { best = score; bx = dx; by = dy; }
        }
        *ox = bx; *oy = by;
        return 1;
    }
    return 0;
}

static float kiter_scare = 30;   /* a cuánto hueco empieza a apartarse el que arrastra al grupo */
static int orbit_pick = 1, orbit_dir = 1;   /* elige el sentido del giro (0: siempre antihorario, como antes) */
/* tarjetas del que arrastra: 0 como antes, 1 tres ataques pronto, 2 además daño en vez
 * de imán (como tus trazas del 2026-12-01: con 2 reproduce tus partidas) */
static int card_mode = 2;
static void bot(void) {
    float vx = 0, vy = 0;
    /* el jugador con ataque de cerca deja que lo rodeen un poco: solo le asusta lo que
     * está por tocarlo; el que solo huye y el del disparo se alejan desde 70 px */
    float scare = bot_mode == BOT_KITER ? kiter_scare : (bot_mode == BOT_PLAYER && reach() > 0) ? 22 : 70;
    for (int i = 0; i < MAXE; i++) if (en[i].alive) {
        float dx = px - en[i].x, dy = py - en[i].y, d = sqrtf(dx * dx + dy * dy) + 0.01f;
        float gap = d - EN_SIZE[en[i].type] / 2 - 6;
        if (gap > scare) continue;
        if (gap < 3) gap = 3;
        float w = (en[i].type == EN_BOSS ? 3.0f : 1.0f) / (gap * gap);
        vx += dx / d * w * 300; vy += dy / d * w * 300;
    }
    if (bot_mode == BOT_PLAYER) {
        float bd = 1e9f, gx = 0, gy = 0;
        for (int i = 0; i < MAXG; i++) if (gm[i].alive) {
            float dx = gm[i].x - px, dy = gm[i].y - py, d = dx * dx + dy * dy;
            if (d < bd) { bd = d; gx = dx; gy = dy; }
        }
        float r = reach();
        if (bd < 120 * 120) { float d = sqrtf(bd) + 0.01f; vx += gx / d; vy += gy / d; }
        else if (r > 0) {   /* ataque de cerca: acercarse al enemigo más cercano */
            Enemy *e = nearest(200);
            if (e) {
                float dx = e->x - px, dy = e->y - py, d = sqrtf(dx * dx + dy * dy) + 0.01f;
                if (d > r * 0.8f) { vx += dx / d; vy += dy / d; }
            }
        }
    }
    if (bot_mode == BOT_KITER) {
        /* centro de la masa que lo sigue (sin filas ni jefes: esos se esquivan arriba) */
        float cx = 0, cy = 0; int m = 0;
        for (int i = 0; i < MAXE; i++) if (en[i].alive && !en[i].straight && en[i].type != EN_BOSS) {
            float dx = en[i].x - px, dy = en[i].y - py;
            if (dx * dx + dy * dy < 170 * 170) { cx += en[i].x; cy += en[i].y; m++; }
        }
        if (m) {
            cx /= m; cy /= m;
            float dx = px - cx, dy = py - cy, d = sqrtf(dx * dx + dy * dy) + 0.01f;
            float radial = d < 60 ? 1.0f : d > 110 ? -0.6f : 0;   /* ni encima ni lejos */
            /* hacia qué lado girar: el que tenga menos enemigos en el camino de adelante
             * (como en tus trazas: giras a los dos lados por igual); solo cambia si el otro
             * lado está claramente más libre, para no dudar a cada paso */
            if (orbit_pick) {
                float crowd[2] = { 0, 0 };
                for (int s = 0; s < 2; s++) {
                    float sg = s ? -1.0f : 1.0f, tx = -dy / d * sg, ty = dx / d * sg;
                    for (float k = 25; k <= 75; k += 25) {
                        float qx = px + tx * k, qy = py + ty * k;
                        for (int i = 0; i < MAXE; i++) if (en[i].alive) {
                            float ex = en[i].x - qx, ey = en[i].y - qy;
                            if (ex * ex + ey * ey < 30 * 30) crowd[s] += 1;
                        }
                    }
                }
                int cur = orbit_dir > 0 ? 0 : 1;
                if (crowd[1 - cur] < crowd[cur] * 0.6f - 1) orbit_dir = -orbit_dir;
            }
            float tx = -dy / d * orbit_dir, ty = dx / d * orbit_dir;
            vx += tx + dx / d * radial; vy += ty + dy / d * radial;   /* gira a su alrededor */
        }
        float bd = 1e9f, gx = 0, gy = 0;   /* va por las gemas cercanas */
        for (int i = 0; i < MAXG; i++) if (gm[i].alive) {
            float dx = gm[i].x - px, dy = gm[i].y - py, d = dx * dx + dy * dy;
            if (d < bd) { bd = d; gx = dx; gy = dy; }
        }
        if (bd < 120 * 120) { float d = sqrtf(bd) + 0.01f; vx += gx / d * 1.2f; vy += gy / d * 1.2f; }
    }
    if (vx * vx + vy * vy < 0.04f) { wander += 0.01f; vx += cosf(wander) * 0.5f; vy += sinf(wander) * 0.5f; }
    /* esquivar pesa más que lo demás, pero se suma: no te tira encima del grupo */
    float n0 = sqrtf(vx * vx + vy * vy) + 0.01f, ox = vx / n0, oy = vy / n0;
    if (dodge && (dodge_charge(&ox, &oy) || dodge_jump(&ox, &oy))) { vx = vx / n0 + ox * 2; vy = vy / n0 + oy * 2; }
    float n = sqrtf(vx * vx + vy * vy);
    for (int k = 0; k < 4; k++) held[k] = 0;
    if (n < 1e-6f) return;
    vx /= n; vy /= n;
    held[3] = vx > 0.38f; held[2] = vx < -0.38f;   /* 8 direcciones */
    held[1] = vy > 0.38f; held[0] = vy < -0.38f;
}

typedef struct { float end, t2, t5, t15, tcap; int level; } Run;

/* segundo de cada subida de nivel (todas las partidas del bot jugador), para ver el
 * ritmo de las tarjetas */
#define LV_N 40
static float lv_t[LV_N][4000];
static int lv_runs;

/* tarjeta que elige: al azar, o (el que arrastra al grupo) la build de esquivar */
static int pick_card(void) {
    /* como tus partidas: tres ataques (sin órbita) y al máximo; de pasivas velocidad,
     * vida, cadencia y daño (o imán con card_mode 0); nada de área */
    static const int PREF[] = { IT_SPEED, IT_HEALTH, IT_RATE, IT_MAGNET };
    static const int PREF_DMG[] = { IT_SPEED, IT_HEALTH, IT_RATE, IT_DMG };
    const int *pref = card_mode == 2 ? PREF_DMG : PREF;
    if (build_set) {   /* SWARM_BUILD (simular.ps1 -Build): primero las de la lista, en su orden */
        for (int it = 0; it < IT_COUNT; it++) if (lvl[it] < build_lvl[it])
            for (int i = 0; i < card_n; i++) if (card_item[i] == it) return i;
    }
    if (bot_mode == BOT_KITER) {
        for (int i = 0; i < card_n; i++) if (card_item[i] < N_ATTACKS && lvl[card_item[i]]) return i;   /* subir un ataque que ya tiene */
        if (card_mode) {   /* como tus trazas: junta tres ataques pronto (disparo, aura, onda) */
            int na = 0;
            for (int a = 0; a < N_ATTACKS; a++) na += lvl[a] > 0;
            if (na < 3) for (int i = 0; i < card_n; i++) if (card_item[i] < N_ATTACKS && card_item[i] != IT_ORBIT) return i;
        }
        for (int p = 0; p < 4; p++) for (int i = 0; i < card_n; i++) if (card_item[i] == pref[p]) return i;
        for (int i = 0; i < card_n; i++) if (card_item[i] < N_ATTACKS) return i;   /* un ataque nuevo */
    }
    return (int)(rnd() % (unsigned)card_n);
}

/* golpes del jefe (por bot): cuántas veces te toca por minuto con jefe en juego y qué
 * parte del daño recibido es suya */
static float boss_time[BK_COUNT], dmg_all, dmg_boss[BK_COUNT];
static int boss_hits[BK_COUNT];
/* jefes por tipo: cuántos salieron, cuántos murieron y en cuánto (desde que salen), y
 * cuántas partidas terminaron con un golpe suyo; muertes por lo demás */
static int boss_born[BK_COUNT], boss_dead[BK_COUNT], kill_by[BK_COUNT + 1];
static float boss_life[BK_COUNT];

static Run play(int attack) {
    Run r = { 0, -1, -1, -1, -1, 0 };
    best = 1 << 30;   /* nunca hay récord nuevo: la simulación no escribe el .ini */
    wander = frand() * 6.28f;
    begin(attack);
    int think = 0, was[MAXE] = { 0 }, kind_of[MAXE] = { 0 }, last_src = BK_COUNT;
    float born[MAXE] = { 0 };
    while (state != RESULT && game_t < MAX_T) {
        if (state == CARDS) { choose(pick_card()); continue; }
        if (--think <= 0) { bot(); think = REACT; }   /* decide cada ~0,2 s, como una persona */
        float hp0 = hp; int boss[BK_COUNT] = { 0 }, touch = -1;
        for (int i = 0; i < MAXE; i++) if (en[i].alive && en[i].type == EN_BOSS) {
            Enemy *e = &en[i];
            boss[e->kind] = 1;
            float dx = e->x - px, dy = e->y - py;
            if (!airborne(e) && sqrtf(dx * dx + dy * dy) < EN_SIZE[EN_BOSS] / 2 + 6 + 4) touch = e->kind;
            float lx = e->jx1 - px, ly = e->jy1 - py;   /* el saltador cae en este paso */
            if (airborne(e) && e->ch_t <= DT * 1.5f && lx * lx + ly * ly < (JP_R + 2) * (JP_R + 2)) touch = e->kind;
        }
        tick(DT);
        for (int k = 0; k < BK_COUNT; k++) if (boss[k]) boss_time[k] += DT;
        if (hp < hp0) { dmg_all += hp0 - hp; if (touch >= 0) { dmg_boss[touch] += hp0 - hp; boss_hits[touch]++; } }
        if (hp < hp0) last_src = touch >= 0 ? touch : BK_COUNT;
        for (int i = 0; i < MAXE; i++) {
            int now = en[i].alive && en[i].type == EN_BOSS;
            if (now && !was[i]) { born[i] = game_t; kind_of[i] = en[i].kind; boss_born[en[i].kind]++; }
            if (!now && was[i] && state != RESULT) { boss_dead[kind_of[i]]++; boss_life[kind_of[i]] += game_t - born[i]; }
            was[i] = now;
        }
        if (level >= 2 && r.t2 < 0) r.t2 = game_t;
        if (level >= 5 && r.t5 < 0) r.t5 = game_t;
        if (level >= 15 && r.t15 < 0) r.t15 = game_t;
    }
    if (state == RESULT) kill_by[last_src]++;
    r.tcap = ceil_t;   /* el techo real: todo al máximo (deal_cards lo marca) */
    r.end = game_t;
    r.level = level;
    if (bot_mode == BOT_PLAYER && lv_runs < 4000) {
        for (int l = 2; l < LV_N; l++) lv_t[l][lv_runs] = l <= level ? level_t[l] : -1;
        lv_runs++;
    }
    return r;
}

static int cmpf(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }

/* percentil de los valores >= 0 (los que llegaron); -1 si ninguno */
static float pct(float *v, int n, float p, int *got) {
    float t[4096]; int m = 0;
    for (int i = 0; i < n; i++) if (v[i] >= 0) t[m++] = v[i];
    *got = m;
    if (!m) return -1;
    qsort(t, (size_t)m, sizeof *t, cmpf);
    return t[(int)(p * (m - 1) + 0.5f)];
}

static void mmss(char *b, float s) {
    if (s < 0) { sprintf(b, "  -  "); return; }
    sprintf(b, "%2d:%02d", (int)s / 60, (int)s % 60);
}

int main(int argc, char **argv) {
    int n = argc > 1 ? atoi(argv[1]) : 100;
    if (n < 1) n = 1;
    if (n > 1000) n = 1000;
    if (argc > 2) for (int i = 0, s = atoi(argv[2]); i < s; i++) rnd();
    if (argc > 3 && atoi(argv[3]) > 0) { REACT = (int)(atoi(argv[3]) * FPS_MOVE / 1000.0f + 0.5f); if (REACT < 1) REACT = 1; }
    if (argc > 4) { start_min = atoi(argv[4]); if (start_min < 0) start_min = 0; if (start_min > 30) start_min = 30; }
    int only = argc > 5 ? atoi(argv[5]) : 0;
    if (argc > 6) dodge = atoi(argv[6]) != 0;
    if (argc > 7 && atoi(argv[7]) > 0) kiter_scare = (float)atoi(argv[7]);
    if (argc > 8) orbit_pick = atoi(argv[8]) != 0;
    if (argc > 9) card_mode = atoi(argv[9]);
    /* SWARM_TRACE: la misma traza que el widget, para comparar al bot con tus partidas
     * (herramientas\comparar_traza.py) */
    if (GetEnvironmentVariableW(L"SWARM_TRACE", trace_path, MAX_PATH) >= MAX_PATH) trace_path[0] = 0;
    {   /* SWARM_BOSS: todos los jefes de un tipo, como en el widget (simular.ps1 -Jefe) */
        wchar_t v[8];
        if (GetEnvironmentVariableW(L"SIM_JUMP_DELAY", v, 8) > 0) jump_delay = (float)_wtoi(v) / 1000;
        if (GetEnvironmentVariableW(L"SWARM_BOSS", v, 8) > 0 && v[0] >= L'0' && v[0] < L'0' + BK_COUNT) force_kind = v[0] - L'0';
        if (force_kind >= 0) printf("todos los jefes: tipo %d\n", force_kind);
        static wchar_t b[128];
        if (GetEnvironmentVariableW(L"SWARM_BUILD", b, 128) > 0 && b[127] == 0) {
            build_parse(b);
            printf("build:");
            for (int i = 0; i < IT_COUNT; i++) {
                if (build_avoid[i]) printf(" -%s", ITEM_ID[i]);
                else if (build_lvl[i]) printf(" %s%d", ITEM_ID[i], build_lvl[i]);
            }
            printf("\n");
        }
    }
    trace_init();
    if (!dodge) printf("los bots NO esquivan la linea de la embestida\n");
    printf("reaccion del bot: %d ms\n", (int)(REACT * 1000.0f / FPS_MOVE + 0.5f));
    if (start_min) printf("empieza en el min %d (como SWARM_START)\n", start_min);
    static const char *NAMES[N_ATTACKS] = { "disparo", "aura", "orbita", "onda" };
    static const char *BOTS[BOT_COUNT] = { "jugador (pelea y recoge gemas)", "que solo huye",
                                           "que arrastra al grupo (build de velocidad y vida)" };
    static float all_end[4 * 1000];
    for (bot_mode = 0; bot_mode < BOT_COUNT; bot_mode++) {
        if (only && only != bot_mode + 1) continue;
        int na = 0, g;
        printf("\n== bot %s ==\n", BOTS[bot_mode]);
        printf("%-8s %6s %6s %6s %6s %6s | %6s %6s %6s %6s %6s\n", "inicio", "p10", "p25", "mediana", "p75", "p90",
               "niv2", "niv5", "niv15", "techo", "niv.fin");
        for (int a = 0; a < N_ATTACKS; a++) {
            static float end[1000], t2[1000], t5[1000], t15[1000], tc[1000], lv[1000], after[1000];
            for (int i = 0; i < n; i++) {
                Run r = play(a);
                end[i] = r.end; t2[i] = r.t2; t5[i] = r.t5; t15[i] = r.t15; tc[i] = r.tcap; lv[i] = (float)r.level;
                after[i] = r.tcap >= 0 && r.end < MAX_T ? r.end - r.tcap : -1;   /* cuánto dura tras el techo */
                all_end[na++] = r.end;
            }
            char b[5][8], m2[8], m5[8], m15[8], mc[8], ma[8];
            int g2, g5, g15, gc;
            static const float P[5] = { 0.10f, 0.25f, 0.50f, 0.75f, 0.90f };
            for (int k = 0; k < 5; k++) mmss(b[k], pct(end, n, P[k], &g));
            mmss(m2, pct(t2, n, 0.5f, &g2)); mmss(m5, pct(t5, n, 0.5f, &g5));
            mmss(m15, pct(t15, n, 0.5f, &g15)); mmss(mc, pct(tc, n, 0.5f, &gc));
            int ga; mmss(ma, pct(after, n, 0.5f, &ga));
            printf("%-8s %6s %6s %6s %6s %6s | %6s %6s %6s %6s %6.0f   (llegan: niv15 %d%%, techo %d%%; tras el techo %s)\n",
                   NAMES[a], b[0], b[1], b[2], b[3], b[4], m2, m5, m15, mc, pct(lv, n, 0.5f, &g),
                   g15 * 100 / n, gc * 100 / n, ma);
        }
        char m[8];
        mmss(m, pct(all_end, na, 0.5f, &g));
        printf("mediana total: %s   (%d partidas; corte a los %d min)\n", m, na, (int)MAX_T / 60);
        printf("RES bot=%d p10=%.0f p25=%.0f med=%.0f p75=%.0f p90=%.0f\n", bot_mode + 1, pct(all_end, na, 0.1f, &g),
               pct(all_end, na, 0.25f, &g), pct(all_end, na, 0.5f, &g), pct(all_end, na, 0.75f, &g), pct(all_end, na, 0.9f, &g));
        static const char *const KN[BK_COUNT] = { "embestida", "salto" };
        int deaths = 0;
        for (int k = 0; k <= BK_COUNT; k++) deaths += kill_by[k];
        for (int k = 0; k < BK_COUNT; k++) {
            if (boss_time[k] <= 0) continue;
            printf("jefe %-9s: %.1f golpes por minuto con el en juego (%.0f min en total); %.0f%% del dano recibido\n",
                   KN[k], boss_hits[k] * 60 / boss_time[k], boss_time[k] / 60, dmg_all > 0 ? 100 * dmg_boss[k] / dmg_all : 0);
            printf("    salieron %d, muertos %d (%.0f%%) en %.0f s de media; el golpe final fue suyo en %.0f%% de las muertes\n",
                   boss_born[k], boss_dead[k], boss_born[k] ? 100.0f * boss_dead[k] / boss_born[k] : 0,
                   boss_dead[k] ? boss_life[k] / boss_dead[k] : 0, deaths ? 100.0f * kill_by[k] / deaths : 0);
            printf("RESJEFE bot=%d tipo=%d golpes_min=%.2f dano=%.1f salieron=%d muertos=%d vida=%.1f final=%.1f\n", bot_mode + 1, k,
                   boss_hits[k] * 60 / boss_time[k], dmg_all > 0 ? 100 * dmg_boss[k] / dmg_all : 0, boss_born[k], boss_dead[k],
                   boss_dead[k] ? boss_life[k] / boss_dead[k] : 0, deaths ? 100.0f * kill_by[k] / deaths : 0);
            boss_time[k] = dmg_boss[k] = boss_life[k] = 0; boss_hits[k] = boss_born[k] = boss_dead[k] = 0;
        }
        for (int k = 0; k <= BK_COUNT; k++) kill_by[k] = 0;
        dmg_all = 0;
        if (bot_mode == BOT_PLAYER) {   /* ritmo de las tarjetas */
            printf("\ntarjetas (bot jugador, todos los inicios): segundo en que sale (mediana) y espera desde la anterior\n");
            float prev = 0;
            for (int l = 2; l < LV_N; l++) {
                int got; float t = pct(lv_t[l], lv_runs, 0.5f, &got);
                if (got * 2 < lv_runs) break;   /* menos de la mitad llega */
                if (l <= 6 || l % 4 == 0 || l == 35) printf("  niv%-3d %5.0f s  (+%3.0f s)\n", l, t, t - prev);
                prev = t;
            }
        }
    }
    return 0;
}
