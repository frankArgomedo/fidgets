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
 *                    [minuto de inicio, como SWARM_START] [bot: 0 todos, 1, 2, 3 o 4]
 *                    [esquivar la embestida: 1 sí (por defecto), 0 no]
 * Variables: SIM_HUMANO y SIM_ESTRATEGIA («clave=valor,…», ver HU y ST abajo),
 * SWARM_BOSS, SWARM_BUILD, SWARM_TRACE, SIM_JUMP_DELAY (de antes; = SIM_HUMANO jump),
 * SIM_SALTADOR_VIDA (vida relativa del saltador; en el juego 0.85), SIM_PASIVAS (las 4
 * pasivas que prefiere el bot, «speed,health,rate,dmg»), SIM_ATAQUES (los ataques que
 * junta), SIM_TODAS (elige entre todas las mejoras, no entre las 3 que salen) y
 * SIM_LISTA (una línea «FIN duración techo ataque» por partida), SIM_CONGELAR (no toma
 * más tarjetas: la build queda como empieza), SIM_INICIOS (solo esos ataques iniciales,
 * «shot,aura»), SIM_TARJETAS (los números de las tarjetas, ver set_cards) y SIM_REAPARECER
 * (segundos que tarda en reponerse un enemigo muerto) y SIM_CURVA (las curvas de dificultad).
 */
#define main swarm_main
#include "../widgets/swarm/swarm.c"
#undef main

#include <stdio.h>
#include <stdlib.h>

#define DT (1.0f / FPS_MOVE)
#define MAX_T 1800.0f   /* corta a los 30 min */
static int REACT = 8;   /* pasos entre decisiones del bot: 8 / 45 = ~175 ms, como una persona (calibrado) */

/* El bot tiene dos grupos de parámetros (ideas/swarm.md, «Con qué jugador se calibra»):
 * los límites de una persona (HU, variable SIM_HUMANO) y su forma de jugar (ST,
 * SIM_ESTRATEGIA). Las dos son listas «clave=valor,…»; lo que no se nombra queda como
 * está, y los valores por defecto reproducen a los bots de antes. */
static struct {
    float period;   /* ms entre decisiones (el argumento de reacción lo pisa) */
    float lag;      /* reacción simple, ms: lo que decide se aplica tanto después (ve el pasado) */
    float charge;   /* reacción con elección ante la línea de la embestida, ms (además de lag) */
    float jump;     /* ídem ante el círculo del salto (SIM_JUMP_DELAY; calibrado: 350) */
    float miss;     /* % de avisos del jefe que no ve (los ignora enteros) */
    float err;      /* % de decisiones equivocadas: una dirección al azar (o soltar todo) */
    float jitter;   /* imprecisión: gira la dirección elegida hasta ± tantos grados */
    float sat;      /* saturación: con 10 enemigos a menos de 80 px, decide y reacciona (1+sat) veces más lento */
    float lapse;    /* distracciones por minuto: deja de mirar y mantiene las teclas */
    float lapse_s;  /* duración media de cada distracción, s (entre 0,5 y 1,5 veces) */
} HU = { 175, 0, 0, 350, 0, 0, 0, 0, 0, 1 };
static struct {
    float scare;        /* jugador y el que huye: a cuánto hueco se apartan de un enemigo */
    float melee_scare;  /* jugador con ataque de cerca: ídem (deja que lo rodeen un poco) */
    float kite_scare;   /* el que arrastra al grupo: ídem (el 7.º argumento lo pisa) */
    float boss_w;       /* cuánto más se aparta de un jefe que de un enemigo */
    float gem_r;        /* a qué distancia va por una gema */
    float gem_w;        /* el que arrastra: cuánto pesan las gemas frente al giro */
    float orbit_in;     /* el que arrastra: más cerca del centro de la masa se aleja… */
    float orbit_out;    /* …y más lejos se acerca */
    float mass_r;       /* el que arrastra: radio en que cuenta la masa que lo sigue */
    float orbit_pick;   /* 1: elige hacia qué lado girar; 0: siempre el mismo (8.º argumento) */
    float cards;        /* tarjetas del que arrastra y el bot 4: 0, 1, 2 o 3 = al azar (ver pick_from; 9.º argumento) */
    float anticip;      /* ms: decide sobre dónde estarán las cosas (compensa HU.lag; ver bot) */
    float melee_reach;  /* jugador con ataque de cerca: se acerca hasta tener al enemigo a
                         * esta fracción de su alcance (0,8: casi tocándolo) */
    /* el bot que mira adelante (BOT_LOOK, ver bot_look); usa también boss_w, gem_r y mass_r */
    float l_horizon, l_safe, l_danger, l_hit, l_jump, l_gem, l_atk, l_orbit_d, l_orbit, l_tan, l_keep, l_still;
    /* tarjetas por pesos (c_pick = 1; para buscar builds, T4): de las que salen toma la de
     * más peso, c_<mejora> más c_owned si ya la tiene; por defecto, las reglas de pick_from */
    float c_pick, c_owned, c_w[IT_COUNT];
} ST = { 70, 22, 30, 3, 120, 1.2f, 60, 110, 170, 1, 2, 0, 0.8f,
         0.6f, 40, 1, 20, 300, 3, 0, 90, 0.5f, 0.5f, 0.3f, 0.2f };

typedef struct { const char *key; float *v; } Param;
static const Param HU_KEYS[] = {
    { "period", &HU.period }, { "lag", &HU.lag }, { "charge", &HU.charge }, { "jump", &HU.jump },
    { "miss", &HU.miss }, { "err", &HU.err }, { "jitter", &HU.jitter }, { "sat", &HU.sat },
    { "lapse", &HU.lapse }, { "lapse_s", &HU.lapse_s }, { NULL, NULL } };
static const Param ST_KEYS[] = {
    { "scare", &ST.scare }, { "melee_scare", &ST.melee_scare }, { "kite_scare", &ST.kite_scare },
    { "boss_w", &ST.boss_w }, { "gem_r", &ST.gem_r }, { "gem_w", &ST.gem_w }, { "orbit_in", &ST.orbit_in },
    { "orbit_out", &ST.orbit_out }, { "mass_r", &ST.mass_r }, { "orbit_pick", &ST.orbit_pick },
    { "cards", &ST.cards }, { "anticip", &ST.anticip }, { "melee_reach", &ST.melee_reach },
    { "l_horizon", &ST.l_horizon }, { "l_safe", &ST.l_safe }, { "l_danger", &ST.l_danger }, { "l_hit", &ST.l_hit }, { "l_jump", &ST.l_jump },
    { "l_gem", &ST.l_gem }, { "l_atk", &ST.l_atk }, { "l_orbit_d", &ST.l_orbit_d }, { "l_orbit", &ST.l_orbit },
    { "l_tan", &ST.l_tan }, { "l_keep", &ST.l_keep }, { "l_still", &ST.l_still },
    { "c_pick", &ST.c_pick }, { "c_owned", &ST.c_owned }, { "c_shot", &ST.c_w[IT_SHOT] }, { "c_aura", &ST.c_w[IT_AURA] },
    { "c_orbit", &ST.c_w[IT_ORBIT] }, { "c_wave", &ST.c_w[IT_WAVE] }, { "c_dmg", &ST.c_w[IT_DMG] }, { "c_rate", &ST.c_w[IT_RATE] },
    { "c_area", &ST.c_w[IT_AREA] }, { "c_speed", &ST.c_w[IT_SPEED] }, { "c_magnet", &ST.c_w[IT_MAGNET] },
    { "c_health", &ST.c_w[IT_HEALTH] }, { "c_armor", &ST.c_w[IT_ARMOR] }, { NULL, NULL } };

/* aplica «clave=valor,…» (s se modifica) sobre la tabla; una clave desconocida corta */
static void parse_params(char *s, const char *name, const Param *t) {
    for (char *p = s; *p;) {
        char *eq = strchr(p, '='), *end = strchr(p, ',');
        if (!end) end = p + strlen(p);
        if (!eq || eq > end) { printf("%s: falta '=' en '%s'\n", name, p); exit(1); }
        *eq = 0;
        const Param *q = t;
        while (q->key && strcmp(q->key, p)) q++;
        if (!q->key) { printf("%s: clave desconocida '%s'\n", name, p); exit(1); }
        *q->v = (float)atof(eq + 1);
        p = *end ? end + 1 : end;
    }
}
static void read_params(const char *env, const Param *t) {
    char s[512];
    DWORD n = GetEnvironmentVariableA(env, s, sizeof s);
    if (n && n < sizeof s) parse_params(s, env, t);
}
static void print_params(const char *name, const Param *t) {
    printf("%s:", name);
    for (; t->key; t++) printf(" %s=%g", t->key, *t->v);
    printf("\n");
}

/* azar propio del bot (lo humano), aparte del de la partida: con todo en 0 no se usa */
static unsigned bseed = 0x9E3779B9u;
static float brand(void) { bseed ^= bseed << 13; bseed ^= bseed >> 17; bseed ^= bseed << 5; return (bseed & 0xFFFFFF) / (float)0x1000000; }

/* avisos del jefe (la línea de la embestida, el círculo del salto), por casilla: cuándo
 * empezó el que está en curso, si lo vio y cuánto tarda en reaccionar a él */
static int warn_on[MAXE], warn_seen[MAXE], warn_steps[MAXE], warn_wait[MAXE];
static int crowd80(void) {   /* enemigos a menos de 80 px (para la saturación) */
    int c = 0;
    for (int i = 0; i < MAXE; i++) if (en[i].alive) {
        float dx = en[i].x - px, dy = en[i].y - py;
        if (dx * dx + dy * dy < 80 * 80) c++;
    }
    return c;
}
static float sat_mul(void) { return HU.sat > 0 ? 1 + HU.sat * crowd80() / 10.0f : 1; }
static void track_warnings(void) {
    for (int i = 0; i < MAXE; i++) {
        Enemy *e = &en[i];
        int on = e->alive && e->type == EN_BOSS &&
                 (e->kind == BK_JUMP ? airborne(e) : e->ch_ph == CH_AIM && !e->ch_far);
        if (on && !warn_on[i]) {   /* aviso nuevo */
            warn_steps[i] = 0;
            warn_seen[i] = !(HU.miss > 0 && brand() * 100 < HU.miss);
            float ms = e->kind == BK_JUMP ? HU.jump : HU.charge;
            warn_wait[i] = (int)(ms * sat_mul() * FPS_MOVE / 1000.0f + 0.5f);
        } else warn_steps[i]++;
        warn_on[i] = on;
    }
}
/* reacciona a este aviso: lo vio y ya pasó su tiempo de reacción con elección */
static int warn_ready(int i) { return warn_seen[i] && warn_steps[i] >= warn_wait[i]; }

/* Bots: deciden qué teclas mantiene pulsadas en este paso.
 *   BOT_PLAYER: como una persona: esquiva lo cercano, va por las gemas y, si su ataque
 *               es de cerca, se acerca a los enemigos hasta tenerlos a tiro.
 *   BOT_RUNNER: solo huye (nunca se acerca a nada): mide si escapar sin pelear alcanza.
 *   BOT_KITER:  arrastra al grupo, como lo juega una persona con experiencia: gira
 *               alrededor del centro de la masa cercana a ~60–110 px, con la masa
 *               siempre a un costado, y recoge las gemas que le quedan cerca.
 *   BOT_LOOK:   mira adelante (ver bot_look): la forma de decidir que aguanta la
 *               reacción de una persona; el estilo lo dan sus pesos. Tarjetas como el
 *               que arrastra. */
enum { BOT_PLAYER, BOT_RUNNER, BOT_KITER, BOT_LOOK, BOT_COUNT };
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
        if (!warn_ready(i)) continue;   /* no lo vio, o todavía no reaccionó */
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
/* Desde que aparece el círculo hasta que el bot empieza a salir: HU.jump (o
 * SIM_JUMP_DELAY), en ms. Calibrado con tus trazas (2026-12-02): con 350 ms queda fuera al
 * caer el 78 % sin velocidad (tú 77 %) y el 97 % con velocidad 5 (tú 100 %); sin demora,
 * 98–99 %. */
static int dodge_jump(float *ox, float *oy) {
    for (int i = 0; i < MAXE; i++) {
        Enemy *e = &en[i];
        if (!e->alive || !airborne(e)) continue;
        if (!warn_ready(i)) continue;   /* no vio el círculo, o todavía no reaccionó */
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

static int orbit_dir = 1;   /* sentido del giro del que arrastra al grupo */
/* tarjetas del que arrastra (ST.cards): 0 como antes, 1 tres ataques pronto, 2 además
 * daño en vez de imán (como tus trazas del 2026-12-01: con 2 reproduce tus partidas) */
static int want[4];   /* lo que decidió el bot (se aplica a held tras HU.lag) */
static void set_want(float vx, float vy);
static void bot_think(void) {
    float vx = 0, vy = 0;
    /* el jugador con ataque de cerca deja que lo rodeen un poco: solo le asusta lo que
     * está por tocarlo; el que solo huye y el del disparo se alejan desde 70 px */
    float scare = bot_mode == BOT_KITER ? ST.kite_scare : (bot_mode == BOT_PLAYER && reach() > 0) ? ST.melee_scare : ST.scare;
    for (int i = 0; i < MAXE; i++) if (en[i].alive) {
        float dx = px - en[i].x, dy = py - en[i].y, d = sqrtf(dx * dx + dy * dy) + 0.01f;
        float gap = d - EN_SIZE[en[i].type] / 2 - 6;
        if (gap > scare) continue;
        if (gap < 3) gap = 3;
        float w = (en[i].type == EN_BOSS ? ST.boss_w : 1.0f) / (gap * gap);
        vx += dx / d * w * 300; vy += dy / d * w * 300;
    }
    if (bot_mode == BOT_PLAYER) {
        float bd = 1e9f, gx = 0, gy = 0;
        for (int i = 0; i < MAXG; i++) if (gm[i].alive) {
            float dx = gm[i].x - px, dy = gm[i].y - py, d = dx * dx + dy * dy;
            if (d < bd) { bd = d; gx = dx; gy = dy; }
        }
        float r = reach();
        if (bd < ST.gem_r * ST.gem_r) { float d = sqrtf(bd) + 0.01f; vx += gx / d; vy += gy / d; }
        else if (r > 0) {   /* ataque de cerca: acercarse al enemigo más cercano */
            Enemy *e = nearest(200);
            if (e) {
                float dx = e->x - px, dy = e->y - py, d = sqrtf(dx * dx + dy * dy) + 0.01f;
                if (d > r * ST.melee_reach) { vx += dx / d; vy += dy / d; }
            }
        }
    }
    if (bot_mode == BOT_KITER) {
        /* centro de la masa que lo sigue (sin filas ni jefes: esos se esquivan arriba) */
        float cx = 0, cy = 0; int m = 0;
        for (int i = 0; i < MAXE; i++) if (en[i].alive && !en[i].straight && en[i].type != EN_BOSS) {
            float dx = en[i].x - px, dy = en[i].y - py;
            if (dx * dx + dy * dy < ST.mass_r * ST.mass_r) { cx += en[i].x; cy += en[i].y; m++; }
        }
        if (m) {
            cx /= m; cy /= m;
            float dx = px - cx, dy = py - cy, d = sqrtf(dx * dx + dy * dy) + 0.01f;
            float radial = d < ST.orbit_in ? 1.0f : d > ST.orbit_out ? -0.6f : 0;   /* ni encima ni lejos */
            /* hacia qué lado girar: el que tenga menos enemigos en el camino de adelante
             * (como en tus trazas: giras a los dos lados por igual); solo cambia si el otro
             * lado está claramente más libre, para no dudar a cada paso */
            if (ST.orbit_pick != 0) {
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
        if (bd < ST.gem_r * ST.gem_r) { float d = sqrtf(bd) + 0.01f; vx += gx / d * ST.gem_w; vy += gy / d * ST.gem_w; }
    }
    if (vx * vx + vy * vy < 0.04f) { wander += 0.01f; vx += cosf(wander) * 0.5f; vy += sinf(wander) * 0.5f; }
    /* esquivar pesa más que lo demás, pero se suma: no te tira encima del grupo */
    float n0 = sqrtf(vx * vx + vy * vy) + 0.01f, ox = vx / n0, oy = vy / n0;
    if (dodge && (dodge_charge(&ox, &oy) || dodge_jump(&ox, &oy))) { vx = vx / n0 + ox * 2; vy = vy / n0 + oy * 2; }
    set_want(vx, vy);
}

/* convierte la dirección elegida en teclas (8 direcciones), con los errores humanos */
static void set_want(float vx, float vy) {
    for (int k = 0; k < 4; k++) want[k] = 0;
    if (HU.err > 0 && brand() * 100 < HU.err) {   /* se equivoca: una de las 8 direcciones o nada */
        int k = (int)(brand() * 9);
        if (k == 8) return;
        vx = cosf(k * PI / 4); vy = sinf(k * PI / 4);
    } else if (HU.jitter > 0) {   /* imprecisión: gira un poco lo que quería */
        float a = (brand() * 2 - 1) * HU.jitter * PI / 180, c = cosf(a), s = sinf(a), x = vx;
        vx = x * c - vy * s; vy = x * s + vy * c;
    }
    float n = sqrtf(vx * vx + vy * vy);
    if (n < 1e-6f) return;
    vx /= n; vy /= n;
    want[3] = vx > 0.38f; want[2] = vx < -0.38f;   /* 8 direcciones */
    want[1] = vy > 0.38f; want[0] = vy < -0.38f;
}

/* BOT_LOOK: mira adelante. En cada decisión prueba las 8 direcciones y quedarse quieto;
 * para cada una imagina los próximos HU.lag + ST.l_horizon segundos (primero sigue con
 * lo último que ordenó, porque lo que decide llega tarde; después, esa dirección) con los
 * enemigos persiguiéndolo, las filas derecho y los jefes según sus avisos (solo los que
 * vio y a los que ya reaccionó), y elige la de menor costo:
 *   peligro: por cada paso y enemigo a menos de l_safe px de hueco, ((l_safe - hueco) /
 *            l_safe)² × l_danger (×boss_w si es un jefe); tocarlo, l_hit; caer dentro
 *            del círculo del salto, l_jump
 *   gemas:   − l_gem × lo que se acerca a la gema más cercana (de las que están a menos
 *            de gem_r), en proporción a lo que puede recorrer
 *   ataque de cerca: − l_atk × enemigos dentro de su alcance al final (hasta 5, /5)
 *   grupo:   l_orbit × lo lejos que queda de l_orbit_d px del centro de la masa (radio
 *            mass_r), y − l_tan × lo que gira a su alrededor (a cualquier lado)
 *   inercia: − l_keep × lo parecida que es a la dirección anterior; quieto, + l_still
 * Sus pesos son la estrategia: arrastrar al grupo (l_tan, l_orbit), pelear de cerca
 * (l_atk) o huir (solo peligro) son la misma forma de decidir con otros números. */
#define LK_DT 0.1f
static float lk_dx, lk_dy;   /* la dirección anterior (inercia) */
static void bot_look(void) {
    static int idx[MAXE];
    static float ex[MAXE], ey[MAXE];
    int ne = 0;
    float m = game_t / 60, spd = speed(), lagT = HU.lag / 1000, T = lagT + ST.l_horizon;
    int steps = (int)(T / LK_DT + 0.5f), lag_steps = (int)(lagT / LK_DT + 0.5f);
    if (steps < 1) steps = 1;
    for (int i = 0; i < MAXE; i++) if (en[i].alive) {   /* solo lo que puede alcanzarlo */
        float dx = en[i].x - px, dy = en[i].y - py;
        if (dx * dx + dy * dy < 260 * 260) idx[ne++] = i;
    }
    /* durante su retraso sigue con lo último que ordenó (que puede no haber llegado a las
     * teclas todavía): sabe lo que acaba de decidir */
    float hx = (float)(want[3] - want[2]), hy = (float)(want[1] - want[0]);
    if (hx || hy) { float n = sqrtf(hx * hx + hy * hy); hx /= n; hy /= n; }
    /* masa que lo sigue (como el que arrastra) */
    float cx = 0, cy = 0; int mn = 0;
    for (int k = 0; k < ne; k++) {
        Enemy *e = &en[idx[k]];
        if (e->straight || e->type == EN_BOSS) continue;
        float dx = e->x - px, dy = e->y - py;
        if (dx * dx + dy * dy < ST.mass_r * ST.mass_r) { cx += e->x; cy += e->y; mn++; }
    }
    if (mn) { cx /= mn; cy /= mn; }
    float r = reach();
    float best = 1e30f, bx = 0, by = 0;
    for (int c = 0; c < 9; c++) {
        float dx = c < 8 ? cosf(c * PI / 4) : 0, dy = c < 8 ? sinf(c * PI / 4) : 0;
        float qx = px, qy = py, cost = c == 8 ? ST.l_still : 0;
        for (int k = 0; k < ne; k++) { ex[k] = en[idx[k]].x; ey[k] = en[idx[k]].y; }
        for (int s = 1; s <= steps; s++) {
            float t = s * LK_DT;
            if (s <= lag_steps) { qx += hx * spd * LK_DT; qy += hy * spd * LK_DT; }
            else { qx += dx * spd * LK_DT; qy += dy * spd * LK_DT; }
            for (int k = 0; k < ne; k++) {
                int i = idx[k];
                Enemy *e = &en[i];
                float rr = EN_SIZE[e->type] / 2 + 6, w = e->type == EN_BOSS ? ST.boss_w : 1;
                if (e->straight) { ex[k] += e->vx * LK_DT; ey[k] += e->vy * LK_DT; }
                else if (e->type == EN_BOSS && e->kind == BK_JUMP && e->ch_ph != CH_WALK) {
                    if (e->ch_ph == JP_AIR) {   /* en el aire no toca; al caer, el círculo */
                        if (warn_ready(i) && e->ch_t > t - LK_DT && e->ch_t <= t) {
                            float lx = qx - e->jx1, ly = qy - e->jy1;
                            if (lx * lx + ly * ly < (JP_R + 6) * (JP_R + 6)) cost += ST.l_jump;
                        }
                        if (e->ch_t > t) continue;
                        ex[k] = e->jx1; ey[k] = e->jy1;
                    }
                } else if (e->type == EN_BOSS && e->kind == BK_CHARGE && !e->ch_far && warn_ready(i)
                           && (e->ch_ph == CH_AIM || e->ch_ph == CH_DASH)) {
                    /* sigue la línea: quieto hasta que se lanza y luego derecho por ella */
                    float go = e->ch_ph == CH_AIM ? t - e->ch_t : t;
                    float left = e->ch_ph == CH_AIM ? e->ch_len : e->ch_t * ch_speed(m);
                    if (go > 0) {
                        float d = fminf(go * ch_speed(m), left);
                        ex[k] = e->x + e->ch_dx * d; ey[k] = e->y + e->ch_dy * d;
                    }
                } else {   /* lo persigue (o el jefe que no vio: como si caminara) */
                    float v = e->type == EN_BOSS && e->ch_far ? CH_FAR_SPD : en_speed(e->type, m);
                    float ux = qx - ex[k], uy = qy - ey[k], d = sqrtf(ux * ux + uy * uy) + 0.001f;
                    float go = fminf(v * LK_DT, fmaxf(d - rr * 0.5f, 0));
                    ex[k] += ux / d * go; ey[k] += uy / d * go;
                }
                float ux = qx - ex[k], uy = qy - ey[k], gap = sqrtf(ux * ux + uy * uy) - rr;
                if (gap < 0) cost += ST.l_hit * w;
                else if (gap < ST.l_safe) { float f = (ST.l_safe - gap) / ST.l_safe; cost += ST.l_danger * w * f * f; }
            }
        }
        /* el círculo que cae después del horizonte también cuenta (si no, sigue hacia el
         * centro hasta que es tarde): sigue en esa dirección hasta la caída */
        for (int k = 0; k < ne; k++) {
            Enemy *e = &en[idx[k]];
            if (!airborne(e) || e->ch_t <= steps * LK_DT || !warn_ready(idx[k])) continue;
            float go = (e->ch_t - steps * LK_DT) * spd;
            float lx = qx + dx * go - e->jx1, ly = qy + dy * go - e->jy1;
            if (lx * lx + ly * ly < (JP_R + 6) * (JP_R + 6)) cost += ST.l_jump;
        }
        /* gemas: lo que se acerca a la mejor de las cercanas */
        float gain = 0, reachT = spd * T + 1;
        for (int g = 0; g < MAXG; g++) if (gm[g].alive) {
            float sx = gm[g].x - px, sy = gm[g].y - py, d0 = sqrtf(sx * sx + sy * sy);
            if (d0 > ST.gem_r) continue;
            float fx = gm[g].x - qx, fy = gm[g].y - qy, d1 = sqrtf(fx * fx + fy * fy);
            float v = (d0 - fmaxf(d1 - magnet(), 0)) / reachT;
            if (v > gain) gain = v;
        }
        cost -= ST.l_gem * gain;
        if (r > 0 && ST.l_atk > 0) {   /* ataque de cerca: enemigos a tiro al final */
            int n = 0;
            for (int k = 0; k < ne && n < 5; k++) if (!en[idx[k]].straight) {
                float ux = ex[k] - qx, uy = ey[k] - qy;
                if (ux * ux + uy * uy < r * r) n++;
            }
            cost -= ST.l_atk * n / 5.0f;
        }
        if (mn && (ST.l_orbit > 0 || ST.l_tan > 0)) {   /* alrededor de la masa */
            float ux = qx - cx, uy = qy - cy, d = sqrtf(ux * ux + uy * uy) + 0.01f;
            cost += ST.l_orbit * fabsf(d - ST.l_orbit_d) / ST.l_orbit_d;
            float ox = px - cx, oy = py - cy, od = sqrtf(ox * ox + oy * oy) + 0.01f;
            cost -= ST.l_tan * fabsf(-oy / od * dx + ox / od * dy);
        }
        cost -= ST.l_keep * (dx * lk_dx + dy * lk_dy);
        if (cost < best) { best = cost; bx = dx; by = dy; }
    }
    lk_dx = bx; lk_dy = by;
    set_want(bx, by);
}

/* anticipar (ST.anticip, ms): decide sobre dónde estarán las cosas, no dónde están, como
 * quien compensa su propio retraso: él sigue con las teclas que tiene, los enemigos que
 * lo persiguen se le acercan y los de las filas siguen derecho (los jefes, quietos: sus
 * avisos ya marcan adónde van). Se mueven solo para pensar y vuelven a su lugar. */
static void bot(void) {
    if (bot_mode == BOT_LOOK) { bot_look(); return; }
    if (ST.anticip <= 0) { bot_think(); return; }
    static float sx[MAXE], sy[MAXE];
    float t = ST.anticip / 1000, m = game_t / 60, opx = px, opy = py;
    for (int i = 0; i < MAXE; i++) if (en[i].alive) {
        Enemy *e = &en[i];
        sx[i] = e->x; sy[i] = e->y;
        if (e->straight) { e->x += e->vx * t; e->y += e->vy * t; }
        else if (e->type != EN_BOSS) {
            float dx = opx - e->x, dy = opy - e->y, d = sqrtf(dx * dx + dy * dy) + 0.001f;
            float go = en_speed(e->type, m) * t;
            if (go > d) go = d;
            e->x += dx / d * go; e->y += dy / d * go;
        }
    }
    float mx = (float)(held[3] - held[2]), my = (float)(held[1] - held[0]);
    if (mx || my) { float n = sqrtf(mx * mx + my * my); px += mx / n * speed() * t; py += my / n * speed() * t; }
    bot_think();
    px = opx; py = opy;
    for (int i = 0; i < MAXE; i++) if (en[i].alive) { en[i].x = sx[i]; en[i].y = sy[i]; }
}

typedef struct { float end, t2, t5, t15, tcap; int level; } Run;

/* segundo de cada subida de nivel (todas las partidas del bot jugador), para ver el
 * ritmo de las tarjetas */
#define LV_N 40
static float lv_t[LV_N][4000];
static int lv_runs;

/* SIM_PASIVAS = «speed,health,rate,magnet»: las 4 pasivas que prefieren el que arrastra
 * y el bot 4, en ese orden (en vez de las de ST.cards); para comparar pasivas con la
 * misma cantidad de tarjetas */
static int pref_own[4], pref_set;
/* SIM_ATAQUES = «shot,aura,wave»: los ataques que junta (por defecto todos menos la
 * órbita, como tus trazas) */
static int atk_ok = ~(1 << IT_ORBIT), atk_set;
/* SIM_TODAS = 1: el bot elige entre todas las mejoras posibles, no entre las 3 que salen
 * (cuánto pesa la suerte de las tarjetas para quien tiene un plan) */
static int all_opts;
/* SIM_CONGELAR = 1: al subir de nivel no toma tarjetas (con SWARM_START y SWARM_BUILD
 * mide cuánto aguanta esa build tal cual); SIM_INICIOS: ataques iniciales que juega */
static int freeze, start_ok = (1 << N_ATTACKS) - 1;

/* SIM_TARJETAS = «tabla=v,v,v…;tabla=…»: cambia los números de las tarjetas sin
 * recompilar (las tablas de swarm.c: ataques con 5 valores, uno por nivel; pasivas con
 * 6, desde «sin ella»). Además «off=magnet,area» (no salen) y «on=armor» (salen).
 * Ejemplo: «aura_slow=0,0,0.2,0.25,0.3;armor=0,1,2,3,4,5;off=magnet;on=armor». */
typedef struct { const char *name; float *f; int *i; int n; } CardTab;
static const CardTab CARD_TABS[] = {
    { "shot_n", NULL, SHOT_N, 5 }, { "shot_dmg", SHOT_DMG, NULL, 5 }, { "shot_cd", SHOT_CD, NULL, 5 },
    { "shot_pierce", NULL, SHOT_PIERCE, 5 }, { "aura_r", AURA_R, NULL, 5 }, { "aura_dmg", AURA_DMG, NULL, 5 },
    { "aura_slow", AURA_SLOW, NULL, 5 }, { "orb_n", NULL, ORB_N, 5 }, { "orb_r", ORB_R, NULL, 5 },
    { "orb_t", ORB_T, NULL, 5 }, { "orb_dmg", ORB_DMG, NULL, 5 }, { "wave_cd", WAVE_CD, NULL, 5 },
    { "wave_r", WAVE_R, NULL, 5 }, { "wave_dmg", WAVE_DMG, NULL, 5 }, { "wave_push", WAVE_PUSH, NULL, 5 },
    { "dmg", P_DMG, NULL, 6 }, { "rate", P_RATE, NULL, 6 }, { "area", P_AREA, NULL, 6 },
    { "area_shot", P_AREA_SHOT, NULL, 6 }, { "speed", P_SPEED, NULL, 6 }, { "magnet", P_MAGNET, NULL, 6 },
    { "health", P_HP, NULL, 6 }, { "regen", P_REGEN, NULL, 6 }, { "armor", P_ARMOR, NULL, 6 },
    { "armor_pct", P_ARMOR_PCT, NULL, 6 },
    { NULL, NULL, NULL, 0 } };

static void set_cards(char *s) {
    for (char *part = strtok(s, ";"); part; part = strtok(NULL, ";")) {
        char *eq = strchr(part, '=');
        if (!eq) { fprintf(stderr, "SIM_TARJETAS: falta «=» en «%s»\n", part); exit(1); }
        *eq = 0;
        char *vals = eq + 1, *ctx;
        if (!strcmp(part, "off") || !strcmp(part, "on")) {
            for (char *t = strtok_s(vals, ",", &ctx); t; t = strtok_s(NULL, ",", &ctx)) {
                int found = -1;
                for (int i = 0; i < IT_COUNT; i++) if (!strcmp(t, ITEM_ID[i])) found = i;
                if (found < 0) { fprintf(stderr, "SIM_TARJETAS: no conozco «%s»\n", t); exit(1); }
                ITEM_OFF[found] = part[1] == 'f';
            }
            continue;
        }
        const CardTab *tab = NULL;
        for (const CardTab *c = CARD_TABS; c->name; c++) if (!strcmp(part, c->name)) tab = c;
        if (!tab) { fprintf(stderr, "SIM_TARJETAS: no conozco la tabla «%s»\n", part); exit(1); }
        int n = 0;
        for (char *t = strtok_s(vals, ",", &ctx); t; t = strtok_s(NULL, ",", &ctx), n++) {
            if (n >= tab->n) break;
            if (tab->f) tab->f[n] = (float)atof(t); else tab->i[n] = atoi(t);
        }
        if (n != tab->n) { fprintf(stderr, "SIM_TARJETAS: «%s» lleva %d valores\n", tab->name, tab->n); exit(1); }
    }
}

/* elige entre items[0..n): el índice */
static int pick_from(const int *items, int n) {
    /* como tus partidas: tres ataques (sin órbita) y al máximo; de pasivas velocidad,
     * vida, cadencia y daño (o imán con card_mode 0); nada de área */
    static const int PREF[] = { IT_SPEED, IT_HEALTH, IT_RATE, IT_MAGNET };
    static const int PREF_DMG[] = { IT_SPEED, IT_HEALTH, IT_RATE, IT_DMG };
    int card_mode = (int)ST.cards;
    const int *pref = pref_set ? pref_own : card_mode == 2 ? PREF_DMG : PREF;
    if (build_set) {   /* SWARM_BUILD (simular.ps1 -Build): primero las de la lista, en su orden */
        for (int it = 0; it < IT_COUNT; it++) if (lvl[it] < build_lvl[it])
            for (int i = 0; i < n; i++) if (items[i] == it) return i;
    }
    if (ST.c_pick > 0) {   /* por pesos (buscar builds) */
        int bi = 0; float bw = -1e30f;
        for (int i = 0; i < n; i++) {
            float w = ST.c_w[items[i]] + (lvl[items[i]] ? ST.c_owned : 0);
            if (w > bw) { bw = w; bi = i; }
        }
        return bi;
    }
    if ((bot_mode == BOT_KITER || bot_mode == BOT_LOOK) && card_mode == 3) {   /* al azar: sin plan */
        int i = (int)(brand() * n);
        return i < n ? i : n - 1;
    }
    if (bot_mode == BOT_KITER || bot_mode == BOT_LOOK) {
        for (int i = 0; i < n; i++) if (items[i] < N_ATTACKS && lvl[items[i]]) return i;   /* subir un ataque que ya tiene */
        if (card_mode) {   /* como tus trazas: junta tres ataques pronto (disparo, aura, onda) */
            int na = 0;
            for (int a = 0; a < N_ATTACKS; a++) na += lvl[a] > 0;
            if (na < 3) for (int i = 0; i < n; i++) if (items[i] < N_ATTACKS && (atk_ok >> items[i] & 1)) return i;
        }
        for (int p = 0; p < 4; p++) for (int i = 0; i < n; i++) if (items[i] == pref[p]) return i;
        for (int i = 0; i < n; i++) if (items[i] < N_ATTACKS && (!atk_set || (atk_ok >> items[i] & 1))) return i;   /* un ataque nuevo */
        if (atk_set) for (int i = 0; i < n; i++) if (items[i] >= N_ATTACKS || lvl[items[i]]) return i;   /* no un ataque que no junta */
    }
    return (int)(rnd() % (unsigned)n);
}

/* tarjeta que elige: al azar, o (el que arrastra al grupo y el bot 4) su build */
static int pick_card(void) {
    if (!all_opts) return pick_from(card_item, card_n);
    int cand[IT_COUNT], nc = 0;   /* lo mismo que deal_cards puede ofrecer */
    int atk = owned(0, N_ATTACKS), pas = owned(N_ATTACKS, IT_COUNT);
    for (int i = 0; i < IT_COUNT; i++) {
        if (lvl[i] >= MAX_LEVEL || build_avoid[i] || ITEM_OFF[i]) continue;
        if (!lvl[i] && (i < N_ATTACKS ? atk >= MAX_ATTACKS : pas >= MAX_PASSIVES)) continue;
        cand[nc++] = i;
    }
    if (nc == 0) return 0;
    card_item[0] = cand[pick_from(cand, nc)];
    return 0;
}

/* golpes del jefe (por bot): cuántas veces te toca por minuto con jefe en juego y qué
 * parte del daño recibido es suya */
static float boss_time[BK_COUNT], dmg_all, dmg_boss[BK_COUNT];
static int boss_hits[BK_COUNT];
/* jefes por tipo: cuántos salieron, cuántos murieron y en cuánto (desde que salen), y
 * cuántas partidas terminaron con un golpe suyo; muertes por lo demás */
static int boss_born[BK_COUNT], boss_dead[BK_COUNT], kill_by[BK_COUNT + 1];
static float boss_life[BK_COUNT];
/* por partida (FIN): qué parte del daño recibido llegó con un saltador en juego (sus
 * golpes y los de los demás) y si había uno al morir; lo mismo que se mide en tus trazas */
static float run_jump_dmg;
static int run_jump_death;

/* un paso del bot antes de cada paso del juego: avisos, distracciones, decidir cada
 * REACT pasos y la reacción simple (lo decidido espera HU.lag en una cola antes de
 * llegar a las teclas). Lo usan la simulación y el modo ver. */
enum { QN = 128 };
static int q_at[QN], q_keys[QN][4], qh, qt, q_step, q_lag, think;
static float lapse_end;
static void bot_reset(void) {
    for (int i = 0; i < MAXE; i++) warn_on[i] = 0;
    think = 0; qh = qt = q_step = 0; lapse_end = -1;
    q_lag = (int)(HU.lag * FPS_MOVE / 1000.0f + 0.5f);
    if (q_lag > QN / 2) q_lag = QN / 2;
}
static void bot_step(void) {
    track_warnings();
    q_step++;
    if (HU.lapse > 0 && game_t >= lapse_end && brand() < HU.lapse / 60 * DT)   /* deja de mirar */
        lapse_end = game_t + HU.lapse_s * (0.5f + brand());
    if (game_t >= lapse_end && --think <= 0) {   /* decide cada ~0,2 s, como una persona */
        bot();
        think = HU.sat > 0 ? (int)(REACT * sat_mul() + 0.5f) : REACT;
        if (!q_lag) for (int k = 0; k < 4; k++) held[k] = want[k];
        else if ((qt + 1) % QN != qh) { q_at[qt] = q_step + q_lag; for (int k = 0; k < 4; k++) q_keys[qt][k] = want[k]; qt = (qt + 1) % QN; }
    }
    while (qh != qt && q_at[qh] <= q_step) { for (int k = 0; k < 4; k++) held[k] = q_keys[qh][k]; qh = (qh + 1) % QN; }
}

static Run play(int attack) {
    Run r = { 0, -1, -1, -1, -1, 0 };
    best = 1 << 30;   /* nunca hay récord nuevo: la simulación no escribe el .ini */
    wander = frand() * 6.28f;
    begin(attack);
    int was[MAXE] = { 0 }, kind_of[MAXE] = { 0 }, last_src = BK_COUNT;
    float born[MAXE] = { 0 }, dmg_run = 0, dmg_jump = 0;
    int jump_now = 0, boss_n[BK_COUNT] = { 0 }, ord[MAXE] = { 0 };
    /* con SIM_LISTA, una línea por jefe: «JEFE tipo orden segundo_en_que_sale segundo_final
     * muerto» (tipo 0 embestidor, 1 saltador; muerto 0 = seguía al terminar la partida) */
    int list = GetEnvironmentVariableA("SIM_LISTA", NULL, 0) > 0;
    bot_reset();
    while (state != RESULT && game_t < MAX_T) {
        if (state == CARDS) {
            if (freeze) { pending = 0; state = PLAY; } else choose(pick_card());
            continue;
        }
        bot_step();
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
        jump_now = boss[BK_JUMP];
        if (hp < hp0) { dmg_run += hp0 - hp; if (jump_now) dmg_jump += hp0 - hp; }
        for (int i = 0; i < MAXE; i++) {
            int now = en[i].alive && en[i].type == EN_BOSS;
            if (now && !was[i]) { born[i] = game_t; kind_of[i] = en[i].kind; boss_born[en[i].kind]++; ord[i] = ++boss_n[en[i].kind]; }
            if (!now && was[i] && state != RESULT) {
                boss_dead[kind_of[i]]++; boss_life[kind_of[i]] += game_t - born[i];
                if (list) printf("JEFE %d %d %.0f %.0f 1\n", kind_of[i], ord[i], born[i], game_t);
            }
            was[i] = now;
        }
        if (level >= 2 && r.t2 < 0) r.t2 = game_t;
        if (level >= 5 && r.t5 < 0) r.t5 = game_t;
        if (level >= 15 && r.t15 < 0) r.t15 = game_t;
    }
    if (state == RESULT) kill_by[last_src]++;
    else trace_write();   /* cortada a los 30 min: game_over no la grabó */
    if (list) for (int i = 0; i < MAXE; i++) if (was[i]) printf("JEFE %d %d %.0f %.0f 0\n", kind_of[i], ord[i], born[i], game_t);
    run_jump_dmg = dmg_run > 0 ? dmg_jump / dmg_run : 0;
    run_jump_death = state == RESULT && jump_now;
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

/* modo ver (herramientas\ver_bot.ps1, SIM_VER=<bot>): abre el widget de verdad y lo
 * juega el bot, para mirarlo. Otro nombre (swarmbot): no toca tu partida guardada ni tu
 * récord. Elige el ataque inicial al azar (o SIM_VER_ATK, 0–3), las tarjetas solo (las
 * deja ver un momento) y empieza otra partida a los 5 s del resultado. SIM_VER_X: pasos
 * de juego por cuadro (2 = el doble de rápido). Esc o clic pausan como en el widget. */
static int watch_x = 1, watch_atk = -1;
static float watch_wait;
static void watch_tick(float dt) {
    if (!paused) for (int k = 0; k < watch_x; k++) {
        if (state == PLAY) { bot_step(); tick(dt); continue; }
        watch_wait += dt;
        if (state == START && watch_wait > 1.5f) {
            watch_wait = 0; bot_reset();
            choose(watch_atk >= 0 ? watch_atk : (int)(rnd() % N_ATTACKS));
        } else if (state == CARDS && watch_wait > (pending > 1 ? 0.05f : 0.6f)) { watch_wait = 0; choose(pick_card()); }
        else if (state == RESULT && watch_wait > 5) { watch_wait = 0; state = START; }
        break;
    }
    widget_set_fps(FPS_MOVE);   /* siempre: también en las tarjetas y el resultado */
    widget_redraw();
}
static void watch_focus(int f) { (void)f; focused = 1; widget_redraw(); }   /* sin teclado no se pausa */
static void watch_init(void) {
    init();
    best = 1 << 30;   /* sin récords */
    state = START; paused = 0; focused = 1;
}
static int watch(void) {
    WidgetDesc d = {
        .name = L"swarmbot", .w = W, .h = H, .fps = FPS_MOVE,
        .on_init = watch_init, .on_tick = watch_tick, .on_draw = draw,
        .on_key = key, .on_mouse = mouse, .on_hide = hide, .on_focus = watch_focus,
        .texts = { TXT_ES, TXT_EN }, .ntexts = T_COUNT, .help = HELP,
    };
    return widget_run(&d);
}

/* modo servidor (SIM_SERVIDOR, lo usa buscar_estrategia.py): en vez de lanzar un
 * proceso por evaluación, uno queda vivo y evalúa lo que le pidan. Lanzar miles de
 * procesos cortos costaba caro: con 14 a la vez, cada uno pasaba la mitad del tiempo
 * esperando al arrancar (medido el 2026-12-02: ~20 % de un núcleo cada uno, contra ~75 %
 * en procesos largos). Cada línea de entrada: «semilla partidas_por_ataque estrategia»
 * (estrategia «-» = la base) y, opcional, una ruta: agrega ahí la traza de cada partida
 * (como SWARM_TRACE; buscar_estrategia.py --objetivo parecido). Responde «OK mean=…
 * med=…». Da lo mismo que una ejecución normal con esa semilla y esas partidas (el azar
 * y lo que el bot recuerda se reinician). */
static void serve(void) {
    static char line[2048];
    static float end[4 * 1000];
    int traced = 0;
    __typeof__(ST) base = ST;
    /* el estado de la partida al arrancar (la misma lista que la partida guardada: incluye
     * lo que begin() no reinicia, como la bolsa de jefes) */
    static unsigned char init_state[SAVE_BYTES];
    { unsigned char *p = init_state; SAVE_VARS(SAVE_PUT) }
    while (fgets(line, sizeof line, stdin)) {
        int seed = 0, games = 0, off = 0;
        char *s = line;
        if (sscanf(line, "%d %d %n", &seed, &games, &off) < 2) { printf("ERR\n"); fflush(stdout); continue; }
        s += off;
        s[strcspn(s, "\r\n")] = 0;
        char *path = s + strcspn(s, " ");   /* lo que sigue a la estrategia: la ruta de la traza */
        if (*path) { *path++ = 0; path += strspn(path, " "); }
        trace_path[0] = 0;
        if (*path && MultiByteToWideChar(CP_UTF8, 0, path, -1, trace_path, MAX_PATH) > 0 && !traced) { trace_init(); traced = trace_path[0] != 0; }
        ST = base;
        if (*s && strcmp(s, "-")) parse_params(s, "estrategia", ST_KEYS);
        if (games < 1) games = 1;
        if (games > 1000) games = 1000;
        rnd_seed(2463534242u);   /* el estado inicial de la base: igual que un proceso nuevo */
        for (int i = 0; i < seed; i++) rnd();
        { const unsigned char *p = init_state; SAVE_VARS(SAVE_GET) }
        bseed = 0x9E3779B9u; orbit_dir = 1; lk_dx = lk_dy = 0;
        for (int k = 0; k < 4; k++) want[k] = held[k] = 0;
        int na = 0; double sum = 0;
        for (int a = 0; a < N_ATTACKS; a++) for (int i = 0; i < games; i++) { end[na] = play(a).end; sum += end[na++]; }
        int g;
        printf("OK mean=%.1f med=%.0f\n", sum / na, pct(end, na, 0.5f, &g));
        fflush(stdout);
    }
}

int main(int argc, char **argv) {
    int n = argc > 1 ? atoi(argv[1]) : 100;
    if (n < 1) n = 1;
    if (n > 1000) n = 1000;
    if (argc > 2) for (int i = 0, s = atoi(argv[2]); i < s; i++) rnd();
    {   /* SIM_JUMP_DELAY (ms), de antes; SIM_HUMANO y SIM_ESTRATEGIA lo pisan */
        wchar_t v[8];
        if (GetEnvironmentVariableW(L"SIM_JUMP_DELAY", v, 8) > 0) HU.jump = (float)_wtoi(v);
    }
    read_params("SIM_HUMANO", HU_KEYS);
    read_params("SIM_ESTRATEGIA", ST_KEYS);
    {   /* SIM_CURVA = «hp_a=…,hp_b=…»: las curvas de dificultad de swarm.c (vida, daño, velocidad) */
        static const Param CURVE_KEYS[] = { { "hp_a", &HP_A }, { "hp_b", &HP_B }, { "dmg_a", &DMG_A }, { "dmg_b", &DMG_B },
                                            { "spd_k", &SPD_K }, { "xp_step", &XP_STEP }, { "xp_cap", &XP_CAP },
                                            { "boss_a", &BOSS_A }, { "boss_b", &BOSS_B }, { NULL, NULL } };
        read_params("SIM_CURVA", CURVE_KEYS);
    }
    {   /* SIM_SALTADOR_VIDA (vida relativa del saltador, p.ej. 0.70) y SIM_PASIVAS (ver pick_card) */
        static char v[128];
        if (GetEnvironmentVariableA("SIM_SALTADOR_VIDA", v, sizeof v) > 0) {
            float h = (float)atof(v);
            if (h > 0.05f && h < 5) BK_HP[BK_JUMP] = h;
        }
        if (GetEnvironmentVariableA("SIM_PASIVAS", v, sizeof v) > 0 && v[sizeof v - 1] == 0) {
            int n = 0;
            for (char *t = strtok(v, ","); t && n < 4; t = strtok(NULL, ",")) {
                int found = -1;
                for (int i = N_ATTACKS; i < IT_COUNT; i++) if (!strcmp(t, ITEM_ID[i])) found = i;
                if (found < 0) { fprintf(stderr, "SIM_PASIVAS: no conozco «%s»\n", t); exit(1); }
                pref_own[n++] = found;
            }
            if (n != 4) { fprintf(stderr, "SIM_PASIVAS: hacen falta 4 pasivas\n"); exit(1); }
            pref_set = 1;
        }
        if (GetEnvironmentVariableA("SIM_ATAQUES", v, sizeof v) > 0 && v[sizeof v - 1] == 0) {
            atk_ok = 0;
            for (char *t = strtok(v, ","); t; t = strtok(NULL, ",")) {
                int found = -1;
                for (int i = 0; i < N_ATTACKS; i++) if (!strcmp(t, ITEM_ID[i])) found = i;
                if (found < 0) { fprintf(stderr, "SIM_ATAQUES: no conozco «%s»\n", t); exit(1); }
                atk_ok |= 1 << found;
            }
            atk_set = 1;
        }
        all_opts = GetEnvironmentVariableA("SIM_TODAS", NULL, 0) > 0;
        freeze = GetEnvironmentVariableA("SIM_CONGELAR", NULL, 0) > 0;
        if (GetEnvironmentVariableA("SIM_REAPARECER", v, sizeof v) > 0) RESPAWN_S = (float)atof(v);   /* s (ver swarm.c) */
        {
            static char t[2048];
            DWORD n = GetEnvironmentVariableA("SIM_TARJETAS", t, sizeof t);
            if (n >= sizeof t) { fprintf(stderr, "SIM_TARJETAS: demasiado largo\n"); exit(1); }
            if (n > 0) set_cards(t);
        }
        if (GetEnvironmentVariableA("SIM_INICIOS", v, sizeof v) > 0 && v[sizeof v - 1] == 0) {
            start_ok = 0;
            for (char *t = strtok(v, ","); t; t = strtok(NULL, ",")) {
                int found = -1;
                for (int i = 0; i < N_ATTACKS; i++) if (!strcmp(t, ITEM_ID[i])) found = i;
                if (found < 0) { fprintf(stderr, "SIM_INICIOS: no conozco «%s»\n", t); exit(1); }
                start_ok |= 1 << found;
            }
        }
    }
    if (argc > 3 && atoi(argv[3]) > 0) HU.period = (float)atoi(argv[3]);
    REACT = (int)(HU.period * FPS_MOVE / 1000.0f + 0.5f);
    if (REACT < 1) REACT = 1;
    if (argc > 4) { start_min = atoi(argv[4]); if (start_min < 0) start_min = 0; if (start_min > 30) start_min = 30; }
    int only = argc > 5 ? atoi(argv[5]) : 0;
    if (argc > 6) dodge = atoi(argv[6]) != 0;
    if (argc > 7 && atoi(argv[7]) > 0) ST.kite_scare = (float)atoi(argv[7]);
    if (argc > 8) ST.orbit_pick = (float)(atoi(argv[8]) != 0);
    if (argc > 9) ST.cards = (float)atoi(argv[9]);
    {
        wchar_t v[8];
        if (GetEnvironmentVariableW(L"SIM_VER", v, 8) > 0) {
            bot_mode = _wtoi(v) - 1;
            if (bot_mode < 0 || bot_mode >= BOT_COUNT) bot_mode = BOT_LOOK;
            if (GetEnvironmentVariableW(L"SIM_VER_X", v, 8) > 0) { watch_x = _wtoi(v); if (watch_x < 1) watch_x = 1; if (watch_x > 8) watch_x = 8; }
            if (GetEnvironmentVariableW(L"SIM_VER_ATK", v, 8) > 0) { watch_atk = _wtoi(v); if (watch_atk >= N_ATTACKS) watch_atk = -1; }
            return watch();   /* SWARM_BUILD, SWARM_BOSS y SWARM_START los lee init() del widget */
        }
        if (GetEnvironmentVariableW(L"SIM_SERVIDOR", v, 8) > 0) {
            bot_mode = BOT_LOOK;
            dodge = 1;
            serve();
            return 0;
        }
    }
    print_params("humano", HU_KEYS);
    print_params("estrategia", ST_KEYS);
    /* SWARM_TRACE: la misma traza que el widget, para comparar al bot con tus partidas
     * (herramientas\comparar_traza.py) */
    if (GetEnvironmentVariableW(L"SWARM_TRACE", trace_path, MAX_PATH) >= MAX_PATH) trace_path[0] = 0;
    {   /* SWARM_BOSS: todos los jefes de un tipo, como en el widget (simular.ps1 -Jefe) */
        wchar_t v[8];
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
                                           "que arrastra al grupo (build de velocidad y vida)",
                                           "que mira adelante (pesos l_*, tarjetas como el que arrastra)" };
    static float all_end[4 * 1000], all_cap[4 * 1000];
    static int all_atk[4 * 1000], all_jdeath[4 * 1000];
    static float all_jdmg[4 * 1000];
    for (bot_mode = 0; bot_mode < BOT_COUNT; bot_mode++) {
        if (only && only != bot_mode + 1) continue;
        int na = 0, g;
        printf("\n== bot %s ==\n", BOTS[bot_mode]);
        printf("%-8s %6s %6s %6s %6s %6s | %6s %6s %6s %6s %6s\n", "inicio", "p10", "p25", "mediana", "p75", "p90",
               "niv2", "niv5", "niv15", "techo", "niv.fin");
        for (int a = 0; a < N_ATTACKS; a++) {
            if (!(start_ok >> a & 1)) continue;
            static float end[1000], t2[1000], t5[1000], t15[1000], tc[1000], lv[1000], after[1000];
            for (int i = 0; i < n; i++) {
                Run r = play(a);
                end[i] = r.end; t2[i] = r.t2; t5[i] = r.t5; t15[i] = r.t15; tc[i] = r.tcap; lv[i] = (float)r.level;
                after[i] = r.tcap >= 0 && r.end < MAX_T ? r.end - r.tcap : -1;   /* cuánto dura tras el techo */
                all_cap[na] = r.tcap; all_atk[na] = a; all_jdmg[na] = run_jump_dmg; all_jdeath[na] = run_jump_death;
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
        double sum = 0;   /* promedio: menos ruido que la mediana para comparar estrategias (buscar_estrategia.py) */
        for (int i = 0; i < na; i++) sum += all_end[i];
        printf("RES bot=%d p10=%.0f p25=%.0f med=%.0f p75=%.0f p90=%.0f mean=%.1f\n", bot_mode + 1, pct(all_end, na, 0.1f, &g),
               pct(all_end, na, 0.25f, &g), pct(all_end, na, 0.5f, &g), pct(all_end, na, 0.75f, &g), pct(all_end, na, 0.9f, &g),
               na ? sum / na : 0);
        if (GetEnvironmentVariableA("SIM_LISTA", NULL, 0) > 0)   /* cada partida (pruebas_bots.py junta varios procesos) */
            for (int i = 0; i < na; i++) printf("FIN %.1f %.1f %d %.3f %d\n", all_end[i], all_cap[i], all_atk[i], all_jdmg[i], all_jdeath[i]);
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
