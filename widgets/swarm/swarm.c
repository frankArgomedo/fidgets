/*
 * swarm - survivors-like de bolsillo: te mueves con WASD, atacas solo y sobrevives a
 * oleadas que crecen sin fin; al subir de nivel eliges una mejora.
 *
 * Ficha (ver CLAUDE.md):
 *   Tipo: juego.
 *   Requisitos: el jugador en el centro con ~1,5 s para reaccionar al enemigo más
 *     rápido (75 px/s) desde el borde, o sea ~110 px a cada lado; enemigos de 10–14 px
 *     (el jefe, 24) que se distinguen por la forma; 3 tarjetas de mejora a la vez con
 *     ícono, nombre y nivel; al empezar, los 4 ataques; marcador con tiempo, vida y
 *     experiencia.
 *   Estados persistentes: elegir ataque (con y sin teclado), jugando, en pausa (con
 *     «nueva partida» y su «¿seguro? clic otra vez»), tarjetas de mejora, resultado
 *     (con y sin récord nuevo). Transitorios: destello del enemigo golpeado (100 ms),
 *     anillo de la onda (300 ms), anillo al caer el saltador (250 ms); el parpadeo tras
 *     un golpe (0,5 s) solo cambia la opacidad del jugador, y el saltador se aplasta y se
 *     estira. Con animaciones desactivadas, ninguno se ve.
 *   Papeles: tiempo del marcador = principal (14 px); «elige tu ataque», la pausa,
 *     «Mejor», «¡nuevo récord!» y «nueva partida» = secundario (12 px); nombre de la
 *     tarjeta y número de su tecla = secundario (11 px); tiempo del resultado =
 *     destacado (40 px); jugador, enemigos, gemas, ataques y avisos = gráfico (detalles
 *     de 3–24 px); tarjetas (~72x66, las de inicio 111x76), botón de jugar (40 px) y
 *     «nueva partida» (20 px de alto) = zona para clicar.
 *   Celda: 240x240. Es la menor con ~110 px del borde al jugador; en 200 quedan ~94 px
 *     (1,25 s) y «Velocidad» no cabe en la tarjeta; en 280 sobra espacio al empezar y
 *     los enemigos se ven chicos. El área de juego ocupa toda el área útil (el mundo se
 *     recorta al margen con gfx_clip); se probó a 100 % y 25 % de opacidad, en fondo
 *     claro y oscuro.
 *   Al ocultar / sin foco / al cerrar: al ocultar o sin foco se pausa (Esc también) y
 *     sigue con un clic; al cerrar (clic central, Ctrl+Alt+Q, apagar la PC) se guarda la
 *     partida (dura minutos) y al reabrir queda en pausa, o en las mismas tarjetas. La
 *     partida guardada se borra al leerla.
 *   Aviso para empezar: «elige tu ataque» sobre las 4 tarjetas («clic: elige tu ataque»
 *     sin teclado); en el resultado, el botón de jugar.
 *   Controles: ver HELP.
 *   Récords: el tiempo sobrevivido más largo («best»); ningún ajuste lo separa. No
 *     cuentan una partida abandonada («nueva partida») ni una empezada con SWARM_START.
 *   Claves del .ini: best = mejor tiempo en segundos (0-1000000; 0 = sin récord). La
 *     partida a medias va aparte, en swarm.sav (widget_save).
 *   Mensajes: —
 *   Colores del juego: COL_PLAYER = tú; COL_ENEMY = los enemigos (los jefes, con el
 *     centro oscuro: el embestidor es un cuadrado y el saltador una cúpula); COL_GEM =
 *     gemas de experiencia y su barra; COL_ATTACK = tus ataques y los íconos de las
 *     tarjetas. Los avisos (línea de la embestida, círculo del salto, flechas del jefe y
 *     de las formaciones) van en theme->accent.
 *   Sonido: —
 *   Origen: mecánicas del género survivors-like (ataque automático, oleadas que crecen,
 *     elegir una mejora al subir de nivel); nombres, ataques y aspecto propios.
 *   Excepciones: —
 *
 * Sigue como PROTOTIPO (widgets/swarm/PROTOTIPO, no se publica): faltan los README, el
 * CHANGELOG y quitar las perillas de abajo. El diseño y su historia: ideas/swarm.md.
 *
 * Perillas solo del prototipo (variables de entorno; se quitan al sacarlo de prototipo,
 * y las fotos y la medición pasan a cargar una partida guardada):
 *   SWARM_FILL = 1     pantalla llena: enemigos al tope, todos los tipos, tres ataques
 *                      en nivel 3 y el jugador no muere
 *   SWARM_LOG = ruta   al morir, agrega una línea a ese archivo con el ataque inicial,
 *                      el tiempo, el nivel y las mejoras (para calibrar la simulación);
 *                      durante la partida, cada jefe, formación y tarjeta (las ofrecidas
 *                      y la elegida)
 *   SWARM_START = min  empieza en ese minuto (para probar): eliges de una vez las tarjetas
 *                      que tendrías a esa altura; no cuenta para el récord
 *   SWARM_BUILD = ...  «shot4,wave4,rate3,health3,-speed»: con SWARM_START empiezas con esa
 *                      build puesta; lo que lleva «-» no sale nunca en las tarjetas; no
 *                      cuenta para el récord
 *   SWARM_BOSS = n     todos los jefes de ese tipo (0 embestidor, 1 saltador), para probarlo
 *   SWARM_TRACE = ruta al morir, agrega la traza de la partida (5 veces por segundo: tu
 *                      posición, teclas, enemigos cerca, el grupo y el jefe; y cada golpe)
 *                      para calibrar el bot con tu forma de jugar
 */
#include "widget.h"
#include <windows.h>
#include <math.h>

#define W 240
#define H 240
#define N_CARDS 3   /* tarjetas al subir de nivel */
#define MAXE 128    /* enemigos en memoria: los ~54 visibles, los que vienen llegando y una formación (el muro, 61) */
#define MAXP 32     /* proyectiles */
#define MAXG 32     /* gemas */
#define PI 3.14159265f

/* Colores del juego (representan cosas del juego; nunca para texto ni avisos). */
#define COL_PLAYER RGBA(240, 242, 248, 240)
#define COL_ENEMY  RGBA(235, 85, 85, 235)
#define COL_GEM    RGBA(50, 195, 170, 235)
#define COL_ATTACK RGBA(140, 190, 255, 235)

enum { T_NONE, T_TITLE, T_BEST, T_NO_RECORD, T_NEW_RECORD, T_PICK, T_CLICK_PICK,
       T_SHOT, T_AURA, T_ORBIT, T_WAVE, T_DMG, T_RATE, T_AREA, T_SPEED, T_MAGNET, T_HEALTH, T_ARMOR,
       T_CLEAR, T_CLEAR_YES, T_NEW_GAME, T_SURE, T_H_MOVE, T_H_PICK, T_H_PAUSE, T_H_RESUME, T_COUNT };
static const wchar_t *const TXT_ES[T_COUNT] = {
    [T_TITLE] = L"Enjambre",
    [T_BEST] = L"Mejor: %s",
    [T_NO_RECORD] = L"—",
    [T_NEW_RECORD] = L"¡nuevo récord!",
    [T_PICK] = L"elige tu ataque",
    [T_CLICK_PICK] = L"clic: elige tu ataque",
    [T_SHOT] = L"Disparo", [T_AURA] = L"Aura", [T_ORBIT] = L"Órbita", [T_WAVE] = L"Onda",
    [T_DMG] = L"Daño", [T_RATE] = L"Cadencia", [T_AREA] = L"Alcance", [T_SPEED] = L"Velocidad",
    [T_MAGNET] = L"Imán", [T_HEALTH] = L"Vida", [T_ARMOR] = L"Armadura",
    [T_CLEAR] = L"Borrar récord", [T_CLEAR_YES] = L"Sí, borrarlo",
    [T_NEW_GAME] = L"nueva partida", [T_SURE] = L"¿seguro? clic otra vez",
    [T_H_MOVE] = L"WASD o flechas · moverte",
    [T_H_PICK] = L"Clic o 1–4 · elegir tarjeta",
    [T_H_PAUSE] = L"Esc · pausa",
    [T_H_RESUME] = L"Clic · seguir tras la pausa",
};
static const wchar_t *const TXT_EN[T_COUNT] = {
    [T_TITLE] = L"Swarm",
    [T_BEST] = L"Best: %s",
    [T_NEW_RECORD] = L"new record!",
    [T_PICK] = L"pick your attack",
    [T_CLICK_PICK] = L"click: pick your attack",
    [T_SHOT] = L"Shot", [T_AURA] = L"Aura", [T_ORBIT] = L"Orbit", [T_WAVE] = L"Wave",
    [T_DMG] = L"Damage", [T_RATE] = L"Fire rate", [T_AREA] = L"Area", [T_SPEED] = L"Speed",
    [T_MAGNET] = L"Magnet", [T_HEALTH] = L"Health", [T_ARMOR] = L"Armor",
    [T_CLEAR] = L"Clear record", [T_CLEAR_YES] = L"Yes, clear it",
    [T_NEW_GAME] = L"new game", [T_SURE] = L"sure? click again",
    [T_H_MOVE] = L"WASD or arrows · move",
    [T_H_PICK] = L"Click or 1–4 · pick a card",
    [T_H_PAUSE] = L"Esc · pause",
    [T_H_RESUME] = L"Click · resume after a pause",
};

/* ------------------------------------------------------------ mejoras */
enum { IT_SHOT, IT_AURA, IT_ORBIT, IT_WAVE, IT_DMG, IT_RATE, IT_AREA, IT_SPEED, IT_MAGNET, IT_HEALTH, IT_ARMOR, IT_COUNT };
#define N_ATTACKS 4
#define MAX_ATTACKS 3
#define MAX_PASSIVES 4
#define MAX_LEVEL 5
static int lvl[IT_COUNT];

/* Los números de las tarjetas (v9 de ideas/swarm.md, «Rehacer las tarjetas», T4). No son
 * const solo para que el simulador los cambie (SIM_TARJETAS, herramientas/swarm_sim.c);
 * el juego no los toca.
 * Ataques, por nivel (índice 0 = nivel 1): */
static int   SHOT_N[5]     = { 1, 2, 2, 3, 4 };
static float SHOT_DMG[5]   = { 10, 10, 13, 15, 18 };
static float SHOT_CD[5]    = { 1.0f, 0.95f, 0.9f, 0.85f, 0.7f };
static int   SHOT_PIERCE[5] = { 0, 0, 1, 1, 2 };   /* enemigos que atraviesa */
static float AURA_R[5]     = { 26, 30, 32, 36, 40 };
static float AURA_DMG[5]   = { 6, 7, 8, 10, 12 };
static float AURA_SLOW[5]  = { 0, 0, 0.15f, 0.25f, 0.4f };   /* cuánto frena lo que está dentro */
static int   ORB_N[5]      = { 2, 2, 3, 3, 4 };
static float ORB_R[5]      = { 34, 36, 38, 42, 48 };
static float ORB_T[5]      = { 2, 1.9f, 1.8f, 1.6f, 1.3f };
static float ORB_DMG[5]    = { 12, 12, 14, 18, 22 };
static float WAVE_CD[5]    = { 4, 3.7f, 3.4f, 3, 2.6f };
static float WAVE_R[5]     = { 60, 66, 72, 82, 96 };
static float WAVE_DMG[5]   = { 10, 10, 12, 16, 20 };
static float WAVE_PUSH[5]  = { 24, 28, 32, 38, 46 };
/* pasivas, por nivel (índice 0 = sin ella) */
static float P_DMG[6]   = { 1, 1.2f, 1.36f, 1.5f, 1.62f, 1.72f };   /* multiplica el daño de todos los ataques */
static float P_RATE[6]  = { 1, 0.9f, 0.82f, 0.75f, 0.69f, 0.64f };  /* multiplica la espera de todo lo que se repite */
static float P_AREA[6]  = { 1, 1.12f, 1.22f, 1.31f, 1.39f, 1.45f }; /* multiplica el radio del aura, la órbita y la onda */
static float P_AREA_SHOT[6] = { 1, 1.2f, 1.4f, 1.6f, 1.8f, 2 };     /* ídem, el tamaño del proyectil (se nota más) */
static float P_SPEED[6] = { 70, 77, 83, 88, 93, 98 };               /* px/s */
static float P_MAGNET[6] = { 28, 28, 28, 28, 28, 28 };              /* px (la tarjeta ya no sale) */
static float P_HP[6]    = { 100, 115, 130, 145, 160, 175 };         /* vida máxima; al tomarla cura lo que suma */
static float P_REGEN[6] = { 0, 0.1f, 0.2f, 0.3f, 0.4f, 0.5f };      /* vida por segundo */
static float P_ARMOR[6] = { 0, 0, 0, 0, 0, 0 };                     /* daño que se resta a cada golpe (mínimo 1) */
static float P_ARMOR_PCT[6] = { 0, 0.12f, 0.22f, 0.30f, 0.37f, 0.43f };   /* parte del golpe que se quita, salvo los del jefe */
/* tarjetas que no salen: el imán (quitado en T1; su código se va con las perillas de
 * prueba, porque el simulador todavía lo nombra) */
static int ITEM_OFF[IT_COUNT] = { [IT_MAGNET] = 1 };

static float dmg_mul(void)  { return P_DMG[lvl[IT_DMG]]; }
static float rate_mul(void) { return P_RATE[lvl[IT_RATE]]; }
static float area_mul(void) { return P_AREA[lvl[IT_AREA]]; }
static float shot_area(void) { return P_AREA_SHOT[lvl[IT_AREA]]; }
static float speed(void)    { return P_SPEED[lvl[IT_SPEED]]; }
static float magnet(void)   { return P_MAGNET[lvl[IT_MAGNET]]; }
static float hp_max(void)   { return P_HP[lvl[IT_HEALTH]]; }
static float hit_dmg(float d, int boss) {   /* lo que te quita un golpe, con la armadura */
    float a = P_ARMOR[lvl[IT_ARMOR]], p = boss ? 0 : P_ARMOR_PCT[lvl[IT_ARMOR]];
    if (p > 0) d *= 1 - p;
    if (a <= 0) return d;
    return d - a < 1 ? 1 : d - a;
}

/* ----------------------------------------------------------- entidades */
enum { EN_BASIC, EN_FAST, EN_SLOW, EN_BOSS, EN_TYPES };
static const float EN_SIZE[EN_TYPES] = { 12, 10, 14, 24 };
static const float EN_HP[EN_TYPES]   = { 10, 5, 40, 300 };
static const float EN_SPD[EN_TYPES]  = { 40, 75, 25, 35 };
static const float EN_DMG[EN_TYPES]  = { 10, 6, 15, 20 };
static const int   EN_XP[EN_TYPES]   = { 1, 1, 3, 0 };   /* el jefe deja la gema grande */

/* embestida del jefe: camina; cada CH_EVERY s, si se ve, se para CH_AIM_T s marcando la
 * dirección (hacia donde estabas) y se lanza en línea recta hasta CH_OVER px más allá
 * (CH_LEN como máximo: siempre termina a la vista, y la siguiente arranca a la vista); luego vuelve a
 * apuntarte CH_AIM2_T s y se lanza otra vez (CH_DASHES en total). La velocidad sigue la
 * curva de los enemigos (160 px/s en el min 4, ~1,6 veces tu velocidad base) para no
 * quedarse atrás cuando subes la tuya; el aviso es tiempo de reacción y no cambia. */
enum { CH_WALK, CH_AIM, CH_DASH };
#define CH_EVERY   4.0f
#define CH_AIM_T   0.55f
#define CH_AIM2_T  0.35f
#define CH_DASHES  2
#define CH_SPD     160.0f
#define CH_LEN     210.0f   /* largo máximo */
#define CH_OVER    90.0f    /* termina a lo más esto más allá de donde estabas: dentro de la vista (borde a 120) */
static float ch_speed(float m) { return CH_SPD * (1 + 0.045f * (m > 4 ? m - 4 : 0)); }   /* = SPD_K */
/* fuera de la vista no camina: encadena embestidas de CH_FAR_DASH_T s a CH_FAR_SPD con
 * CH_FAR_AIM_T de pausa (~95 px/s de media, casi tu velocidad máxima: solo escapas
 * huyendo en línea recta) */
#define CH_FAR_AIM_T  0.3f
#define CH_FAR_DASH_T 1.8f
#define CH_FAR_SPD    110.0f

/* straight = 1: va en línea recta (vx, vy) y desaparece al alejarse (estampida, muro);
 * ch_*: embestida (solo el jefe) */
/* tipos de jefe (ideas/swarm.md): todos son EN_BOSS (tamaño, daño, resistencias, gema
 * grande); cambia lo que hacen. Salen de una bolsa (next_kind). */
enum { BK_CHARGE, BK_JUMP, BK_COUNT };
/* vida relativa: pelear con el saltador es más peligroso por segundo (sus saltos te
 * llevan contra la masa), así que dura menos (6b de ideas/swarm.md). No es const solo
 * para que el simulador la cambie (SIM_SALTADOR_VIDA) */
static float BK_HP[BK_COUNT] = { 1.0f, 0.5f };
/* saltador: camina; cada JP_WALK_T s (si se ve) se aplasta JP_SQUASH_T s y salta: marca un
 * círculo de JP_R px donde vas a estar en JP_LEAD s si sigues igual (quieto: donde estás),
 * vuela JP_AIR_T s (no toca ni recibe daño) y cae en el
 * centro; si sigues dentro, te golpea, y aparta a los enemigos que haya en el círculo.
 * Rebota: tras JP_REST2_T s vuelve a saltar hacia donde estás ahora, más rápido
 * (JP_SQUASH2_T, JP_AIR2_T), JP_JUMPS saltos en total; después queda JP_REST_T s quieto.
 * Fuera de la vista no camina: salta hacia ti de a JP_FAR_LEN px con JP_FAR_REST_T s de
 * pausa (~97 px/s de media, como el embestidor). */
enum { JP_SQUASH = 3, JP_AIR, JP_REST };   /* sus fases (caminar = CH_WALK) */
#define JP_WALK_T     1.5f
#define JP_SQUASH_T   0.25f
#define JP_AIR_T      0.9f
#define JP_REST_T     1.0f
#define JP_JUMPS      2
#define JP_SQUASH2_T  0.15f
#define JP_AIR2_T     0.9f
#define JP_REST2_T    0.3f
#define JP_LEAD       0.5f    /* apunta a donde vas a estar en este tiempo si sigues igual */
#define JP_R          38.0f
#define JP_FAR_LEN    150.0f
#define JP_FAR_REST_T 0.3f
#define JP_RING_T     0.25f   /* anillo al caer (transitorio) */

typedef struct { float x, y, hp, orb_cd, flash, vx, vy, ch_t, ch_dx, ch_dy, ch_len, jx0, jy0, jx1, jy1, fx_t; int type, alive, wave_id, straight, ch_ph, ch_far, ch_n, kind; } Enemy;
/* el saltador en el aire: ni toca ni recibe daño, y nadie lo empuja */
static int airborne(const Enemy *e) { return e->type == EN_BOSS && e->kind == BK_JUMP && e->ch_ph == JP_AIR; }
typedef struct { float x, y, vx, vy, life, dmg; int pierce, alive, last; } Shot;
typedef struct { float x, y; int xp, big, alive; } Gem;
static Enemy en[MAXE];
static Shot  sh[MAXP];
static Gem   gm[MAXG];

/* ------------------------------------------------------------- estado */
enum { START, PLAY, CARDS, RESULT };
static int fill, start_attack, start_min;
static wchar_t log_path[MAX_PATH];
static int state = START, paused, focused, best, new_record;
static float px, py, hp, invuln, game_t, spawn_acc, next_boss, ceil_t = -1;
static float shot_cd, aura_cd, orb_ang, wave_cd, wave_t = -1;
/* eventos al azar dentro de ventanas (ver begin): llegada de tipos, jefe, formaciones, olas */
static float t_fast, t_slow, next_form, surge_end, calm_end, warn_t, warn_a;
static int last_form = -1;
static int wave_id, level, xp, pending, held[4];
static short level_t[64];   /* solo prototipo (SWARM_LOG): segundo de cada subida de nivel */
static int tr_n, tr_hits, tr_evs;   /* solo prototipo (SWARM_TRACE): ver trace_sample */
static float tr_acc;
static int card_item[4], card_n;
/* bolsa de tipos de jefe: mezclados, salen uno tras otro; al vaciarse se mezclan de nuevo
 * sin repetir el último. Así el primero puede ser cualquiera y una partida larga ve todos
 * antes de repetir. force_kind (SWARM_BOSS, prototipo) fija uno para probarlo. */
static int bag[BK_COUNT], bag_n, last_kind = -1, force_kind = -1;
static int armed;      /* «nueva partida» pulsado una vez: el segundo clic la empieza */
static int unranked;   /* empezó más adelante o con la build fijada (SWARM_START, SWARM_BUILD): no va a récord */
/* SWARM_BUILD (prototipo, para probar y analizar): «shot4,wave4,rate3,health3,-speed».
 * Cada nombre con nivel (sin número, 5) es una mejora que quieres; con «-», una que no
 * debe salir nunca en las tarjetas. Con SWARM_START empiezas con esa build puesta (sin
 * elegir tarjetas); sin él, solo cuenta lo que lleva «-». El simulador la usa también
 * para que el bot elija esas tarjetas primero. */
static const char *const ITEM_ID[IT_COUNT] = { "shot", "aura", "orbit", "wave", "dmg", "rate", "area", "speed", "magnet", "health", "armor" };
static int build_lvl[IT_COUNT], build_avoid[IT_COUNT], build_set, build_used;

static int owned(int first, int last);
static void build_parse(const wchar_t *s) {
    while (*s) {
        int avoid = 0, n = 0, l = 5;
        char name[12];
        while (*s == L',' || *s == L' ') s++;
        if (*s == L'-') { avoid = 1; s++; }
        while (*s && *s != L',' && !(*s >= L'0' && *s <= L'9') && n < 11) name[n++] = (char)*s++;
        name[n] = 0;
        if (*s >= L'0' && *s <= L'9') { l = *s++ - L'0'; if (l < 1) l = 1; if (l > MAX_LEVEL) l = MAX_LEVEL; }
        while (*s && *s != L',') s++;
        for (int i = 0; i < IT_COUNT; i++) if (n && lstrcmpA(name, ITEM_ID[i]) == 0) {
            if (avoid) build_avoid[i] = 1; else { build_lvl[i] = l; build_set = 1; }
            build_used = 1;
        }
    }
}

/* con SWARM_START: la build fijada, sin pasar del tope de ataques y pasivas */
static void build_apply(void) {
    for (int i = 0; i < IT_COUNT; i++) if (build_lvl[i] > lvl[i]) {
        if (!lvl[i] && (i < N_ATTACKS ? owned(0, N_ATTACKS) >= MAX_ATTACKS : owned(N_ATTACKS, IT_COUNT) >= MAX_PASSIVES)) continue;
        lvl[i] = build_lvl[i];
    }
}

static float view_r(void) { return sqrtf((float)(W * W + H * H)) / 2; }   /* centro -> esquina */
static int cap_visible(void) {   /* 15 % de cobertura con enemigos de 12 px: 54 */
    return (int)(0.15f * (W - 2 * MARGIN) * (H - 2 * MARGIN) / 144.0f);
}
static float frand(void) { return (rnd() & 0xFFFFFF) / (float)0x1000000; }
static float frange(float lo, float hi) { return lo + (hi - lo) * frand(); }
/* experiencia para subir: 5, 9, 13… hasta un tope, porque la que entra deja de crecer
 * hacia el min 5 (la aparición llega a su tope); sin él, las últimas tarjetas se
 * espaciaban hasta ~30 s */
static float XP_STEP = 4, XP_CAP = 60;   /* no son const solo para el simulador (SIM_CURVA) */
static int xp_need(void) { int n = 5 + (int)(XP_STEP * (level - 1)), c = (int)XP_CAP; return n < c ? n : c; }

/* curva de dificultad (ideas/swarm.md): una curva continua por variable, solo según el
 * minuto (igual para todos), sin tramos ni topes. Al principio tu build crece más rápido
 * que la dificultad; hacia el min 8–10 se cruzan y después la dificultad te pasa cada
 * vez más rápido: el cierre sale solo, sin depender de cuándo completas la build.
 * vida: igual hasta el min 2 (el arma inicial mata al básico de un golpe; si su vida
 * sube un poco, pide dos y el inicio se vuelve mucho más difícil); después
 * ln(x) = HP_A·t + HP_B·t² con t = m − 2: crece cada minuto un poco más que el anterior
 * (~x1,54 por minuto en el min 2, ~x2,1 en el min 12; T5 de ideas/swarm.md) */
/* no son const solo para que el simulador las cambie (SIM_CURVA) */
static float HP_A = 0.414f, HP_B = 0.0164f;
static float hp_curve(float m) { float t = m > 2 ? m - 2 : 0; return expf(HP_A * t + HP_B * t * t); }
/* los jefes, con su propia curva: la mitad de la de los demás, para que se puedan matar
 * también los que salen tarde (6b de ideas/swarm.md; negativo = la de los demás) */
static float BOSS_A = 0.207f, BOSS_B = 0.0082f;
static float boss_curve(float m) {
    if (BOSS_A < 0) return hp_curve(m);
    float t = m > 2 ? m - 2 : 0;
    return expf(BOSS_A * t + BOSS_B * t * t);
}
/* velocidad: +SPD_K por minuto desde el min 4, pareja y sin tope */
static float SPD_K = 0.045f;
static float en_speed(int type, float m) { return EN_SPD[type] * (1 + SPD_K * (m > 4 ? m - 4 : 0)); }
/* el lento y el jefe resisten el empuje y el frenado (les afecta la mitad; al jefe, el
 * empuje no le afecta) */
static float resist(int type) { return type == EN_SLOW || type == EN_BOSS ? 0.5f : 1; }
/* enemigos de la cola del grupo que reaparecen delante, por segundo: una recta desde el
 * inicio, TAIL_K por minuto de partida (0,36 en el min 3, 1,2 en el 10, sin tope) */
#define TAIL_K 0.12f
/* matar da un respiro: el lugar de un enemigo muerto queda ocupado RESPAWN_S segundos
 * antes de que aparezca otro (el simulador lo cambia, SIM_REAPARECER). Sin esto, con el
 * cupo lleno, cada muerto se repone al momento por cualquier lado, también por delante. */
static float RESPAWN_S = 8;
static float ghost_t[128];
static int ghost_n;
static float tail_acc;
/* daño: ln(x) = DMG_A·m + DMG_B·m², sin tope (con tope, la regeneración aguantaba los
 * roces de quien arrastra al grupo): ~x1,4 en el min 4, ~x3,6 en el 10, ~x12 en el 15.
 * El término cuadrático compensa que los jefes se maten (6b de ideas/swarm.md) */
static float DMG_A = 0.05f, DMG_B = 0.00768f;
static float dmg_curve(float m) { return expf(DMG_A * m + DMG_B * m * m); }

static int next_kind(void) {
    if (force_kind >= 0) return last_kind = force_kind;
    if (bag_n == 0) {
        for (int i = 0; i < BK_COUNT; i++) bag[i] = i;
        for (int i = BK_COUNT - 1; i > 0; i--) { int j = (int)(rnd() % (unsigned)(i + 1)); int t = bag[i]; bag[i] = bag[j]; bag[j] = t; }
        bag_n = BK_COUNT;
        if (bag[bag_n - 1] == last_kind) { int t = bag[0]; bag[0] = bag[bag_n - 1]; bag[bag_n - 1] = t; }
    }
    return last_kind = bag[--bag_n];
}

static void log_line(const char *b, int n);
static void spawn(int type, int on_screen) {
    for (int i = 0; i < MAXE; i++) if (!en[i].alive) {
        Enemy *e = &en[i];
        float a = frand() * 2 * PI, d;
        if (on_screen) d = 40 + frand() * (W / 2 - 46);          /* solo SWARM_FILL */
        else d = view_r() + EN_SIZE[type];
        e->x = px + cosf(a) * d; e->y = py + sinf(a) * d;
        e->type = type; e->alive = 1; e->flash = 0; e->orb_cd = 0; e->wave_id = -1; e->straight = 0;
        e->ch_ph = CH_WALK; e->ch_t = 2; e->ch_far = 0;   /* la primera embestida, ~2 s después de verse */
        e->kind = BK_CHARGE; e->fx_t = 0;
        e->hp = EN_HP[type] * hp_curve(game_t / 60);
        if (type == EN_BOSS) {
            e->kind = next_kind();
            e->hp = EN_HP[type] * boss_curve(game_t / 60) * BK_HP[e->kind];
            static const char *const KN[BK_COUNT] = { "embestida", "salto" };   /* registro (prototipo) */
            char b[64];
            log_line(b, wsprintfA(b, "  jefe=%s segundo=%d\r\n", KN[e->kind], (int)game_t));
        }
        return;
    }
}

static int pick_type(void) {   /* el rápido y el lento llegan en un momento al azar (begin) */
    float r = frand();
    if (!fill && game_t < t_fast) return EN_BASIC;
    if (!fill && game_t < t_slow) return r < 0.8f ? EN_BASIC : EN_FAST;
    return r < 0.6f ? EN_BASIC : r < 0.85f ? EN_FAST : EN_SLOW;
}

static void drop_gem(float x, float y, int xpv, int big) {
    int fi = -1; float fd = -1;
    for (int i = 0; i < MAXG; i++) {
        if (!gm[i].alive) { gm[i] = (Gem){ x, y, xpv, big, 1 }; return; }
        float d = (gm[i].x - px) * (gm[i].x - px) + (gm[i].y - py) * (gm[i].y - py);
        if (d > fd) { fd = d; fi = i; }
    }
    /* tope lleno: la más lejana (la que quedó atrás) se suma a la nueva, que cae cerca
     * del jugador; no se pierde experiencia y no queda lejos */
    gm[fi] = (Gem){ x, y, gm[fi].xp + xpv, gm[fi].big | big, 1 };
}

static void hurt(Enemy *e, float dmg) {
    if (airborne(e)) return;
    e->hp -= dmg;
    e->flash = widget_reduce_motion() ? 0 : 0.1f;
    if (e->hp <= 0) {
        e->alive = 0;
        drop_gem(e->x, e->y, EN_XP[e->type], e->type == EN_BOSS);
        if (RESPAWN_S > 0 && e->type != EN_BOSS && !e->straight && ghost_n < 128) ghost_t[ghost_n++] = game_t + RESPAWN_S;
    }
}

/* ------------------------------------------------------------- tarjetas */
static int owned(int first, int last) {
    int n = 0;
    for (int i = first; i < last; i++) n += lvl[i] > 0;
    return n;
}

static void deal_cards(void) {
    int cand[IT_COUNT], nc = 0;
    int atk = owned(0, N_ATTACKS), pas = owned(N_ATTACKS, IT_COUNT);
    for (int i = 0; i < IT_COUNT; i++) {
        if (lvl[i] >= MAX_LEVEL || build_avoid[i] || ITEM_OFF[i]) continue;
        if (!lvl[i] && (i < N_ATTACKS ? atk >= MAX_ATTACKS : pas >= MAX_PASSIVES)) continue;
        cand[nc++] = i;
    }
    if (nc == 0) {   /* todo al máximo (el techo): ya no hay tarjetas ni cura */
        if (ceil_t < 0) ceil_t = game_t;
        pending = 0;
        return;
    }
    for (int i = nc - 1; i > 0; i--) { int j = (int)(rnd() % (unsigned)(i + 1)); int t = cand[i]; cand[i] = cand[j]; cand[j] = t; }
    card_n = nc < N_CARDS ? nc : N_CARDS;
    for (int i = 0; i < card_n; i++) card_item[i] = cand[i];
    state = CARDS;
    widget_set_fps(0);
}

static void card_rect(int i, int *x, int *y, int *w, int *h) {
    int aw = W - 2 * MARGIN, gap = 6;
    if (state == START) {   /* 2x2 debajo del encabezado */
        int top = MARGIN + 20, ah = H - MARGIN - top;
        *w = (aw - gap) / 2; *h = (ah - gap) / 2; if (*h > 76) *h = 76;
        int oy = top + (ah - (2 * *h + gap)) / 2;
        *x = MARGIN + (i % 2) * (*w + gap); *y = oy + (i / 2) * (*h + gap);
    } else {
        *w = (aw - (card_n - 1) * gap) / card_n; *h = 66;
        *x = MARGIN + i * (*w + gap); *y = (H - *h) / 2;
    }
}

static void begin(int attack);
static void choose(int i) {
    if (state == START) { begin(i); return; }
    if (i >= card_n) return;
    if (log_path[0]) {   /* registro (prototipo): lo que salió y lo que elegiste, con el nivel al que sube */
        char b[160];
        int n = wsprintfA(b, "  tarjeta segundo=%d nivel=%d ofrecidas=", (int)game_t, level);
        for (int k = 0; k < card_n; k++) n += wsprintfA(b + n, "%s%d,", ITEM_ID[card_item[k]], lvl[card_item[k]] + 1);
        n += wsprintfA(b + n - 1, " elegida=%s%d\r\n", ITEM_ID[card_item[i]], lvl[card_item[i]] + 1) - 1;
        log_line(b, n);
    }
    lvl[card_item[i]]++;
    if (card_item[i] == IT_HEALTH) hp += P_HP[lvl[IT_HEALTH]] - P_HP[lvl[IT_HEALTH] - 1];
    pending--;
    state = PLAY;
    if (pending > 0) deal_cards();
    if (state == PLAY) widget_set_fps(FPS_MOVE);
    widget_redraw();
}

/* ------------------------------------------------------------- partida */
static void begin(int attack) {
    for (int i = 0; i < IT_COUNT; i++) lvl[i] = 0;
    for (int i = 0; i < MAXE; i++) en[i].alive = 0;
    for (int i = 0; i < MAXP; i++) sh[i].alive = 0;
    for (int i = 0; i < MAXG; i++) gm[i].alive = 0;
    lvl[attack] = 1;
    start_attack = attack;
    px = py = 0; hp = hp_max(); invuln = 0; game_t = 0; spawn_acc = 0; ceil_t = -1;
    bag_n = 0; last_kind = -1; ghost_n = 0;
    tr_n = tr_hits = tr_evs = 0; tr_acc = 0;
    /* ventanas (ideas/swarm.md): mismo reparto para todos, distinto en cada partida */
    t_fast = frange(90, 150); t_slow = frange(210, 270);
    next_boss = frange(210, 270); next_form = frange(150, 210); last_form = -1; warn_t = 0;
    surge_end = frange(25, 45); calm_end = surge_end + frange(8, 12);
    shot_cd = aura_cd = wave_cd = 0; orb_ang = 0; wave_t = -1; wave_id = 0;
    level = 1; xp = 0; pending = 0; paused = 0; new_record = 0; tail_acc = 0;
    unranked = start_min != 0 || build_used; armed = 0;
    if (fill) {
        lvl[IT_SHOT] = lvl[IT_AURA] = lvl[IT_ORBIT] = 3;
        for (int i = 0; i < cap_visible(); i++) spawn(pick_type(), 1);
        spawn(EN_BOSS, 0);
        for (int i = 0; i < 12; i++) drop_gem(px + (frand() - 0.5f) * W * 0.8f, py + (frand() - 0.5f) * H * 0.8f, 1, 0);
    }
    state = PLAY;
    widget_set_fps(FPS_MOVE);
    if (start_min && !fill) {   /* SWARM_START: salta a ese minuto y eliges las tarjetas de una vez */
        game_t = start_min * 60.0f;
        next_form = game_t + frange(5, 15); next_boss = game_t + frange(20, 40);
        int target = 1 + (int)(game_t / 16);   /* nivel típico a esa altura (simulación: ~1 cada 16 s) */
        if (target > 63) target = 63;
        while (level < target) { level++; level_t[level] = (short)game_t; pending++; }
        if (build_set) { build_apply(); pending = 0; hp = hp_max(); }   /* SWARM_BUILD: ya elegidas */
        else deal_cards();   /* una tras otra (choose sigue mientras queden); el reloj no corre hasta terminar */
    }
    widget_redraw();
}

/* solo prototipo (SWARM_LOG): agrega una línea (con su fin de línea) al registro */
static void log_line(const char *b, int n) {
    if (!log_path[0]) return;
    HANDLE f = CreateFileW(log_path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD wr;
    WriteFile(f, b, (DWORD)n, &wr, NULL);
    CloseHandle(f);
}

/* una línea por partida terminada */
static void log_run(void) {
    const char *const *ID = ITEM_ID;
    if (!log_path[0]) return;
    char b[256];
    int c = ceil_t < 0 ? -1 : (int)ceil_t;
    int n = wsprintfA(b, "inicio=%s desde_min=%d tiempo=%d:%02d segundos=%d nivel=%d techo=%d mejoras=", ID[start_attack],
                      start_min, (int)game_t / 60, (int)game_t % 60, (int)game_t, level, c);
    for (int i = 0; i < IT_COUNT; i++) if (lvl[i]) n += wsprintfA(b + n, "%s%d,", ID[i], lvl[i]);
    b[n - 1] = '\r'; b[n++] = '\n';   /* la última coma pasa a ser el fin de línea */
    log_line(b, n);
    {   /* segundo en que salió cada tarjeta (subida a nivel 2, 3, ...) */
        char t[400];
        int k = wsprintfA(t, "  tarjetas=");
        for (int l = 2; l <= level && l < 64 && k < 380; l++) k += wsprintfA(t + k, "%d,", level_t[l]);
        if (level < 2) k += wsprintfA(t + k, "-,");
        t[k - 1] = '\r'; t[k++] = '\n';
        log_line(t, k);
    }
}

/* solo prototipo (SWARM_TRACE = ruta): cómo juegas, para calibrar el bot. 5 veces por
 * segundo guarda en memoria tu posición, teclas, vida, enemigos cerca, el centro del
 * grupo que te sigue y el jefe; y cada golpe que recibes. Se escribe al morir. */
#define TR_DT  0.2f
#define TR_MAX 9000   /* 30 min */
#define TR_NONE 32767
typedef struct { short t, x, y, hp, cx, cy, bx, by; unsigned char keys, n30, n60, n120, gap, bph; } TraceRow;
typedef struct { short t, x, y; unsigned char type, bph, straight; } TraceHit;
static wchar_t trace_path[MAX_PATH];
/* se reservan solo con SWARM_TRACE (trace_init): como arreglos fijos sumaban ~0,6 MB de
 * memoria privada aunque no se usaran */
static TraceRow *tr_row;
static TraceHit *tr_hit;
/* eventos al frame: cada cambio de teclas y cada cambio de fase del jefe (con la
 * dirección de su embestida), para medir reacción y giros con precisión de ~22 ms */
#define TR_EV_MAX 16000
typedef struct { int ms; short x, y, bx, by, dx, dy; unsigned char kind, val; } TraceEv;
static TraceEv *tr_ev;
static char *tr_buf;   /* para escribir el archivo */
#define TR_BUF 65536
static unsigned char tr_bph_last[MAXE];
static short tr_clamp(float v);
/* fase del jefe para la traza: embestidor 0 camina, 1 apunta, 2 embiste, 3 lejos;
 * saltador 10 camina, 13 se aplasta, 14 en el aire, 15 quieto tras caer */
static unsigned char boss_code(const Enemy *e) { return (unsigned char)(e->kind == BK_JUMP ? 10 + e->ch_ph : e->ch_far ? 3 : e->ch_ph); }

/* una vez, al abrir: sin SWARM_TRACE (o si no hay memoria) no graba nada */
static void trace_init(void) {
    if (!trace_path[0]) return;
    size_t n = sizeof(TraceRow) * TR_MAX + sizeof(TraceHit) * 2000 + sizeof(TraceEv) * TR_EV_MAX + TR_BUF;
    char *p = VirtualAlloc(NULL, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!p) { trace_path[0] = 0; return; }
    tr_row = (TraceRow *)p; p += sizeof(TraceRow) * TR_MAX;
    tr_hit = (TraceHit *)p; p += sizeof(TraceHit) * 2000;
    tr_ev = (TraceEv *)p; p += sizeof(TraceEv) * TR_EV_MAX;
    tr_buf = p;
}

static void trace_events(void) {
    if (!trace_path[0]) return;
    static int last_keys = -1;
    int keys = held[0] | held[1] << 1 | held[2] << 2 | held[3] << 3;
    if (tr_n == 0 && tr_evs == 0) { last_keys = -1; for (int i = 0; i < MAXE; i++) tr_bph_last[i] = 255; }
    if (keys != last_keys && tr_evs < TR_EV_MAX) {
        TraceEv *v = &tr_ev[tr_evs++];
        v->ms = (int)(game_t * 1000); v->x = tr_clamp(px); v->y = tr_clamp(py); v->kind = 'k'; v->val = (unsigned char)keys;
        v->bx = v->by = v->dx = v->dy = 0;
        last_keys = keys;
    }
    for (int i = 0; i < MAXE; i++) {
        Enemy *e = &en[i];
        unsigned char ph = (unsigned char)(!e->alive || e->type != EN_BOSS ? 255 : boss_code(e));
        if (ph != tr_bph_last[i] && tr_evs < TR_EV_MAX) {
            TraceEv *v = &tr_ev[tr_evs++];
            v->ms = (int)(game_t * 1000); v->x = tr_clamp(px); v->y = tr_clamp(py); v->kind = 'b'; v->val = ph;
            v->bx = tr_clamp(e->x - px); v->by = tr_clamp(e->y - py);
            v->dx = (short)(e->ch_dx * 1000); v->dy = (short)(e->ch_dy * 1000);
        }
        tr_bph_last[i] = ph;
    }
}

static short tr_clamp(float v) { return (short)(v > 32000 ? 32000 : v < -32000 ? -32000 : v); }

static void trace_sample(float dt) {
    if (!trace_path[0] || (tr_acc += dt) < TR_DT || tr_n >= TR_MAX) return;
    tr_acc -= TR_DT;
    TraceRow *r = &tr_row[tr_n++];
    r->t = (short)(game_t * 10); r->x = tr_clamp(px); r->y = tr_clamp(py); r->hp = (short)hp;
    r->keys = (unsigned char)(held[0] | held[1] << 1 | held[2] << 2 | held[3] << 3);
    float cx = 0, cy = 0, gap = 255; int m = 0, n30 = 0, n60 = 0, n120 = 0;
    r->bx = r->by = TR_NONE; r->bph = 255;
    for (int i = 0; i < MAXE; i++) if (en[i].alive) {
        float dx = en[i].x - px, dy = en[i].y - py, d = sqrtf(dx * dx + dy * dy);
        float g = d - EN_SIZE[en[i].type] / 2 - 6;   /* lo que falta para que te toque */
        if (g < gap) gap = g < 0 ? 0 : g;
        n30 += g < 30; n60 += g < 60; n120 += g < 120;
        if (en[i].type == EN_BOSS) {
            if (r->bx == TR_NONE || fabsf(dx) + fabsf(dy) < abs(r->bx) + abs(r->by)) {
                r->bx = tr_clamp(dx); r->by = tr_clamp(dy); r->bph = boss_code(&en[i]);
            }
        } else if (!en[i].straight && d < 170) { cx += dx; cy += dy; m++; }
    }
    r->cx = m ? tr_clamp(cx / m) : TR_NONE; r->cy = m ? tr_clamp(cy / m) : TR_NONE;
    r->n30 = (unsigned char)(n30 > 255 ? 255 : n30); r->n60 = (unsigned char)(n60 > 255 ? 255 : n60);
    r->n120 = (unsigned char)(n120 > 255 ? 255 : n120); r->gap = (unsigned char)gap;
}

static void trace_hit(const Enemy *e) {
    if (!trace_path[0] || tr_hits >= 2000) return;
    TraceHit *h = &tr_hit[tr_hits++];
    h->t = (short)(game_t * 10); h->x = tr_clamp(e->x - px); h->y = tr_clamp(e->y - py);
    h->type = (unsigned char)e->type; h->straight = (unsigned char)e->straight;
    h->bph = (unsigned char)(e->type == EN_BOSS ? boss_code(e) : 255);
}

static void trace_write(void) {
    if (!trace_path[0]) return;
    HANDLE f = CreateFileW(trace_path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    char *b = tr_buf;
    int n = 0; DWORD wr;
    #define TR_FLUSH() do { if (n > 65000) { WriteFile(f, b, (DWORD)n, &wr, NULL); n = 0; } } while (0)
    n += wsprintfA(b + n, "# partida inicio=%d desde_min=%d segundos=%d nivel=%d techo=%d\r\n",
                   start_attack, start_min, (int)game_t, level, ceil_t < 0 ? -1 : (int)ceil_t);
    n += wsprintfA(b + n, "# t(ds) x y vida teclas(arriba=1,abajo=2,izq=4,der=8) a30 a60 a120 hueco grupo_x grupo_y jefe_x jefe_y jefe_fase(0 camina,1 apunta,2 embiste,3 lejos)\r\n");
    for (int i = 0; i < tr_n; i++) {
        TraceRow *r = &tr_row[i];
        n += wsprintfA(b + n, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d\r\n", r->t, r->x, r->y, r->hp, r->keys,
                       r->n30, r->n60, r->n120, r->gap, r->cx, r->cy, r->bx, r->by, r->bph == 255 ? -1 : r->bph);
        TR_FLUSH();
    }
    for (int i = 0; i < tr_hits; i++) {
        TraceHit *h = &tr_hit[i];
        n += wsprintfA(b + n, "golpe %d tipo=%d fila=%d desde_x=%d desde_y=%d jefe_fase=%d\r\n", h->t, h->type, h->straight,
                       h->x, h->y, h->bph == 255 ? -1 : h->bph);
        TR_FLUSH();
    }
    for (int i = 0; i < tr_evs; i++) {   /* ev <ms> k <teclas> x y  |  ev <ms> b <fase> x y jefe_x jefe_y dir_x dir_y (x1000) */
        TraceEv *v = &tr_ev[i];
        if (v->kind == 'k') n += wsprintfA(b + n, "ev %d k %d %d %d\r\n", v->ms, v->val, v->x, v->y);
        else n += wsprintfA(b + n, "ev %d b %d %d %d %d %d %d %d\r\n", v->ms, v->val == 255 ? -1 : v->val, v->x, v->y,
                            v->bx, v->by, v->dx, v->dy);
        TR_FLUSH();
    }
    #undef TR_FLUSH
    WriteFile(f, b, (DWORD)n, &wr, NULL);
    CloseHandle(f);
}

static void game_over(void) {
    log_run();
    trace_write();
    state = RESULT;
    int t = (int)game_t;
    new_record = !unranked && t > best;   /* empezar más adelante (SWARM_START) no vale */
    if (new_record) { best = t; cfg_set_int(L"best", best); }
    widget_set_fps(0);
}

static void fire(void) {
    int L = lvl[IT_SHOT] - 1, n = SHOT_N[L], nt = 0;
    Enemy *t[3];   /* los n más cercanos dentro de la vista, sin repetir */
    float lim = W / 2.0f;
    for (int k = 0; k < n; k++) {
        Enemy *b = NULL; float bd = lim * lim;
        for (int i = 0; i < MAXE; i++) if (en[i].alive) {
            int dup = 0;
            for (int j = 0; j < nt; j++) dup |= t[j] == &en[i];
            if (airborne(&en[i])) continue;
            float dx = en[i].x - px, dy = en[i].y - py, d = dx * dx + dy * dy;
            if (!dup && d < bd) { bd = d; b = &en[i]; }
        }
        if (b) t[nt++] = b;
    }
    if (!nt) return;
    for (int k = 0; k < n; k++) {
        /* si hay menos enemigos que proyectiles, los que sobran van al más cercano, abiertos */
        Enemy *e = t[k < nt ? k : 0];
        float a = atan2f(e->y - py, e->x - px) + (k < nt ? 0 : (k - nt + 1) * 0.2f);
        for (int i = 0; i < MAXP; i++) if (!sh[i].alive) {
            sh[i] = (Shot){ px, py, cosf(a) * 180, sinf(a) * 180, (W / 2.0f + 20) / 180, SHOT_DMG[L] * dmg_mul(), SHOT_PIERCE[L], 1, -1 };
            break;
        }
    }
    shot_cd = SHOT_CD[L] * rate_mul();
}

/* ------------------------------------------------------------ formaciones
 * Desde un momento al azar entre el min 2:30 y el 3:30, cada 35–60 s, una formación al azar
 * entre las ya desbloqueadas, nunca la misma dos veces seguidas. Aparecen fuera de la
 * vista; la estampida y el muro se anuncian con una flecha en el borde (warn_*). */
enum { F_RING, F_STAMPEDE, F_WALL, F_DOUBLE, F_COUNT };
static const float F_UNLOCK[F_COUNT] = { 0, 0, 5 * 60, 7 * 60 };   /* desde qué segundo */

/* deja al menos n lugares libres: si no hay, se liberan los enemigos más lejanos */
static void make_room(int n) {
    int libres = 0;
    for (int i = 0; i < MAXE; i++) libres += !en[i].alive;
    while (libres < n) {
        int fi = -1; float fd = -1;
        for (int i = 0; i < MAXE; i++) if (en[i].alive && en[i].type != EN_BOSS) {
            float d = (en[i].x - px) * (en[i].x - px) + (en[i].y - py) * (en[i].y - py);
            if (d > fd) { fd = d; fi = i; }
        }
        if (fi < 0) break;
        en[fi].alive = 0; libres++;
    }
}

static Enemy *place(int type, float x, float y, float vx, float vy) {
    for (int i = 0; i < MAXE; i++) if (!en[i].alive) {
        Enemy *e = &en[i];
        e->x = x; e->y = y; e->vx = vx; e->vy = vy; e->straight = vx != 0 || vy != 0;
        e->type = type; e->alive = 1; e->flash = 0; e->orb_cd = 0; e->wave_id = -1;
        e->ch_ph = CH_WALK; e->ch_t = 2; e->ch_far = 0; e->kind = BK_CHARGE; e->fx_t = 0;
        e->hp = EN_HP[type] * hp_curve(game_t / 60);
        return e;
    }
    return NULL;
}

/* anillo de 18 posiciones con un hueco de 3 (~60°), radio r, hueco hacia gap_a */
static void ring_at(float r, float gap_a, float m) {
    for (int k = 0; k < 15; k++) {
        float a = gap_a + (k + 2) * 2 * PI / 18;
        place(m >= 10 && k % 3 == 1 ? EN_SLOW : EN_BASIC, px + cosf(a) * r, py + sinf(a) * r, 0, 0);
    }
}

/* fila de n enemigos, más ancha que la vista, que entra desde el ángulo a y cruza en
 * línea recta por donde está el jugador, con un hueco de 3 lugares cerca del medio (al
 * azar) por donde pasar; hp_x multiplica la vida (el muro aguanta). rows filas, cada
 * una 14 px más atrás y corrida medio lugar (una franja), con el hueco en todas */
static void line_at(int type, int n, float spacing, float a, float spd, float lead, float hp_x, int rows) {
    /* arranca a lead segundos de entrar en la vista: lo que dura el aviso */
    float ca = cosf(a), sa = sinf(a);
    int gap = n / 2 - 4 + (int)(rnd() % 6u);   /* primer lugar del hueco */
    for (int row = 0; row < rows; row++) {
        float r = W / 2.0f + spd * lead + row * 14;
        for (int k = 0; k < n; k++) {
            if (k >= gap && k < gap + 3) continue;
            float o = (k - (n - 1) / 2.0f + row * 0.5f) * spacing;
            Enemy *e = place(type, px + ca * r - sa * o, py + sa * r + ca * o, -ca * spd, -sa * spd);
            if (e) e->hp *= hp_x;
        }
    }
}

static void formation(float m) {
    int cand[F_COUNT], nc = 0;
    for (int f = 0; f < F_COUNT; f++) if (game_t >= F_UNLOCK[f] && f != last_form) cand[nc++] = f;
    int f = cand[rnd() % (unsigned)nc];
    last_form = f;
    {   /* registro (prototipo): qué formación y cuándo */
        static const char *const FN[F_COUNT] = { "anillo", "estampida", "muro", "anillo_doble" };
        char b[64];
        log_line(b, wsprintfA(b, "  formacion=%s segundo=%d\r\n", FN[f], (int)game_t));
    }
    float a = frand() * 2 * PI;
    make_room(f == F_DOUBLE ? 30 : f == F_WALL ? 61 : f == F_STAMPEDE ? 38 : 15);
    switch (f) {
    case F_RING:     ring_at(view_r() + 10, a, m); break;
    case F_DOUBLE:   ring_at(view_r() + 10, a, m); ring_at(view_r() + 40, a + PI, m); break;
    case F_STAMPEDE: line_at(EN_FAST, 22, 16, a, 75, 2, 1, 2); warn_a = a; warn_t = 2; break;   /* ~350 px, dos filas */
    /* muro: ~1.000 px a ~37–49 px/s; rodearlo pide ~5 s de costado a toda velocidad, más
     * de lo que tarda en llegar: queda el hueco o romperlo */
    case F_WALL:     line_at(EN_SLOW, 64, 16, a, en_speed(EN_SLOW, m) * 1.4f, 2, 3, 1); warn_a = a; warn_t = 2; break;
    }
}

static void tick(float dt) {
    if (state != PLAY || paused) { widget_set_fps(0); return; }
    game_t += dt;
    trace_events();
    trace_sample(dt);
    float m = game_t / 60;

    /* moverse */
    float mx = (float)(held[3] - held[2]), my = (float)(held[1] - held[0]);
    if (mx || my) { float n = sqrtf(mx * mx + my * my); px += mx / n * speed() * dt; py += my / n * speed() * dt; }
    if (invuln > 0) invuln -= dt;
    if (P_REGEN[lvl[IT_HEALTH]] > 0) { hp += P_REGEN[lvl[IT_HEALTH]] * dt; if (hp > hp_max()) hp = hp_max(); }

    /* aparecer: ritmo que sube hasta el min 4; olas de largo al azar (25–45 s fuertes,
     * 8–12 s de respiro) */
    int alive = 0;
    for (int i = 0; i < MAXE; i++) alive += en[i].alive && en[i].type != EN_BOSS && !en[i].straight;
    for (int i = 0; i < ghost_n; i++) if (ghost_t[i] <= game_t) ghost_t[i--] = ghost_t[--ghost_n];
    int held_slots = alive + ghost_n;   /* para el cupo: los muertos recientes todavía ocupan lugar */
    if (game_t >= calm_end) { surge_end = game_t + frange(25, 45); calm_end = surge_end + frange(8, 12); }
    float rate = 0.7f + 2.8f * (m < 4 ? m / 4 : 1);
    rate *= game_t < surge_end ? 1.3f : 0.4f;
    spawn_acc += rate * dt;
    /* 3 s antes de una formación no aparecen sueltos: llega con la pantalla más despejada */
    int quiet = !fill && next_form - game_t < 3;
    while (spawn_acc >= 1) { spawn_acc -= 1; if (!quiet && (fill || held_slots < cap_visible())) { spawn(pick_type(), 0); alive++; held_slots++; } }
    if (game_t >= next_boss) { spawn(EN_BOSS, 0); next_boss += frange(90, 150); }
    if (game_t >= next_form) { formation(m); next_form += frange(35, 60); }
    if (warn_t > 0) warn_t -= dt;

    /* enemigos: van hacia el jugador, se empujan entre sí, reaparecen por delante */
    float aura_r = lvl[IT_AURA] ? AURA_R[lvl[IT_AURA] - 1] * area_mul() : 0;
    float far_d = view_r() + 40, edmg = dmg_curve(m);
    /* solo con el cupo casi lleno (el grupo que te sigue lo ocupa); con pocos enemigos ya
     * aparecen nuevos por todos lados */
    tail_acc = alive * 4 >= cap_visible() * 3 ? tail_acc + TAIL_K * m * dt : 0;
    if (tail_acc > 2) tail_acc = 2;
    for (int i = 0; i < MAXE; i++) if (en[i].alive) {
        Enemy *e = &en[i];
        if (e->flash > 0) e->flash -= dt;
        if (e->fx_t > 0) e->fx_t -= dt;
        if (e->orb_cd > 0) e->orb_cd -= dt;
        float dx = px - e->x, dy = py - e->y, d = sqrtf(dx * dx + dy * dy) + 0.001f;
        if (e->straight) {
            e->x += e->vx * dt; e->y += e->vy * dt;
            if (d > far_d && e->vx * dx + e->vy * dy < 0) { e->alive = 0; continue; }   /* ya pasó */
            if (d < EN_SIZE[e->type] / 2 + 6 && invuln <= 0 && !fill) {
                hp -= hit_dmg(EN_DMG[e->type] * edmg, e->type == EN_BOSS);
                invuln = 0.5f;
                trace_hit(e);
                if (hp <= 0) { game_over(); return; }
            }
            continue;
        }
        /* cola del grupo: fuera de la vista y detrás de hacia donde vas; de a TAIL_RATE por
         * segundo reaparecen delante (si no, el grupo que te sigue ocupa todo el cupo y
         * por delante no aparece nadie) */
        int tail = 0;
        if (e->type != EN_BOSS && tail_acc >= 1 && (mx || my)
            && (fabsf(dx) > W / 2.0f + EN_SIZE[e->type] || fabsf(dy) > H / 2.0f + EN_SIZE[e->type])) {
            tail = dx * mx + dy * my > 0.5f * d * sqrtf(mx * mx + my * my);
            if (tail) tail_acc -= 1;
        }
        if ((d > far_d || tail) && e->type != EN_BOSS) {   /* quedó atrás: reaparece por delante (el jefe no: te alcanza embistiendo) */
            float a = (mx || my) ? atan2f(my, mx) + (frand() - 0.5f) * 2.0f : frand() * 2 * PI;
            e->x = px + cosf(a) * (view_r() + EN_SIZE[e->type]); e->y = py + sinf(a) * (view_r() + EN_SIZE[e->type]);
            continue;
        }
        float v = en_speed(e->type, m), ux = dx / d, uy = dy / d;
        int seen = fabsf(dx) < W / 2.0f && fabsf(dy) < H / 2.0f;   /* su centro está en la pantalla */
        if (e->type == EN_BOSS && e->kind == BK_JUMP) {   /* salto: se aplasta, marca dónde cae y salta */
            e->ch_t -= dt;
            if (e->ch_ph == CH_WALK && (e->ch_t <= 0 || !seen)) {
                e->ch_ph = JP_SQUASH; e->ch_t = JP_SQUASH_T; e->ch_n = seen ? JP_JUMPS : 1;
            } else if (e->ch_ph == JP_SQUASH && e->ch_t <= 0) {
                /* a la vista cae donde vas a estar si sigues igual (quieto, donde estás); lejos, hacia ti */
                e->ch_far = !seen;
                e->jx0 = e->x; e->jy0 = e->y;
                if (seen) {
                    float lx = 0, ly = 0;
                    if (mx || my) { float n = sqrtf(mx * mx + my * my); lx = mx / n * speed() * JP_LEAD; ly = my / n * speed() * JP_LEAD; }
                    e->jx1 = px + lx; e->jy1 = py + ly;
                } else { e->jx1 = e->x + ux * fminf(d, JP_FAR_LEN); e->jy1 = e->y + uy * fminf(d, JP_FAR_LEN); }
                e->ch_len = e->ch_far || e->ch_n == JP_JUMPS ? JP_AIR_T : JP_AIR2_T;   /* lo que dura este salto */
                e->ch_ph = JP_AIR; e->ch_t = e->ch_len; e->ch_n--;
            } else if (e->ch_ph == JP_AIR) {
                float k = e->ch_t > 0 ? 1 - e->ch_t / e->ch_len : 1;
                e->x = e->jx0 + (e->jx1 - e->jx0) * k; e->y = e->jy0 + (e->jy1 - e->jy0) * k;
                if (e->ch_t <= 0) {   /* cae: golpea si sigues en el círculo y aparta a los que estén dentro */
                    e->ch_ph = JP_REST; e->ch_t = e->ch_far ? JP_FAR_REST_T : e->ch_n > 0 ? JP_REST2_T : JP_REST_T;
                    e->fx_t = widget_reduce_motion() ? 0 : JP_RING_T;
                    for (int k2 = 0; k2 < MAXE; k2++) {
                        Enemy *o = &en[k2];
                        if (!o->alive || o == e || o->straight || o->type == EN_BOSS) continue;
                        float ox = o->x - e->x, oy = o->y - e->y, od = sqrtf(ox * ox + oy * oy);
                        float edge = JP_R + EN_SIZE[o->type] / 2;
                        if (od >= edge) continue;
                        if (od < 0.01f) { float a = frand() * 2 * PI; ox = cosf(a); oy = sinf(a); od = 1; }
                        o->x = e->x + ox / od * edge; o->y = e->y + oy / od * edge;
                    }
                    float lx = px - e->x, ly = py - e->y;
                    if (lx * lx + ly * ly < JP_R * JP_R && invuln <= 0 && !fill) {
                        hp -= hit_dmg(EN_DMG[e->type] * edmg, e->type == EN_BOSS);
                        invuln = 0.5f;
                        trace_hit(e);
                        if (hp <= 0) { game_over(); return; }
                    }
                }
            } else if (e->ch_ph == JP_REST && e->ch_t <= 0) {
                if (!e->ch_far && e->ch_n > 0) { e->ch_ph = JP_SQUASH; e->ch_t = JP_SQUASH2_T; }   /* rebota */
                else { e->ch_ph = CH_WALK; e->ch_t = JP_WALK_T; }
            }
            if (e->ch_ph != CH_WALK) v = 0;
        } else if (e->type == EN_BOSS) {   /* embestida: se para, marca la dirección y se lanza */
            e->ch_t -= dt;
            if (e->ch_far && seen && e->ch_ph != CH_WALK) {   /* volvió a la vista: corta y camina */
                e->ch_far = 0; e->ch_ph = CH_WALK; e->ch_t = 2;
            }
            if (e->ch_ph == CH_WALK && !seen) {   /* lejos: encadena embestidas hacia ti */
                e->ch_far = 1; e->ch_ph = CH_AIM; e->ch_t = CH_FAR_AIM_T; e->ch_dx = ux; e->ch_dy = uy;
            } else if (e->ch_ph == CH_WALK && e->ch_t <= 0) {   /* a la vista, cada CH_EVERY s */
                e->ch_far = 0; e->ch_n = CH_DASHES; e->ch_ph = CH_AIM; e->ch_t = CH_AIM_T; e->ch_dx = ux; e->ch_dy = uy;
                e->ch_len = fminf(CH_LEN, d + CH_OVER);
            } else if (e->ch_ph == CH_AIM && e->ch_t <= 0) {
                e->ch_ph = CH_DASH; e->ch_t = e->ch_far ? CH_FAR_DASH_T : e->ch_len / ch_speed(m); e->ch_n--;
            } else if (e->ch_ph == CH_DASH && e->ch_t <= 0) {
                if (!e->ch_far && e->ch_n > 0) {   /* la siguiente: vuelve a apuntarte, con aviso corto */
                    e->ch_ph = CH_AIM; e->ch_t = CH_AIM2_T; e->ch_dx = ux; e->ch_dy = uy;
                    e->ch_len = fminf(CH_LEN, d + CH_OVER);
                } else { e->ch_ph = CH_WALK; e->ch_t = e->ch_far ? 0 : CH_EVERY; }
            }
            if (e->ch_ph == CH_AIM) v = 0;
            if (e->ch_ph == CH_DASH) { v = e->ch_far ? CH_FAR_SPD : ch_speed(m); ux = e->ch_dx; uy = e->ch_dy; }
        }
        if (lvl[IT_AURA] && AURA_SLOW[lvl[IT_AURA] - 1] > 0 && d < aura_r && e->ch_ph != CH_DASH)
            v *= 1 - AURA_SLOW[lvl[IT_AURA] - 1] * resist(e->type);
        e->x += ux * v * dt; e->y += uy * v * dt;
        float rr = EN_SIZE[e->type] / 2 + 6;
        if (d < rr && invuln <= 0 && !fill && !airborne(e)) {
            hp -= hit_dmg(EN_DMG[e->type] * edmg, e->type == EN_BOSS);
            invuln = 0.5f;
            trace_hit(e);
            if (hp <= 0) { game_over(); return; }
        }
    }
    for (int i = 0; i < MAXE; i++) if (en[i].alive) for (int j = i + 1; j < MAXE; j++) if (en[j].alive) {
        float dx = en[j].x - en[i].x, dy = en[j].y - en[i].y, md = (EN_SIZE[en[i].type] + EN_SIZE[en[j].type]) / 2;
        float d2 = dx * dx + dy * dy;
        if (d2 >= md * md || d2 < 0.0001f) continue;
        /* las filas (estampida, muro) pasan a través de los demás sin empujarlos: si
         * arrastraran a la masa que te sigue, la juntarían en el hueco y lo taparían */
        if (en[i].straight || en[j].straight) continue;
        /* el jefe embistiendo empuja y nadie lo empuja */
        int si = en[i].ch_ph == CH_DASH, sj = en[j].ch_ph == CH_DASH;
        if (si && sj) continue;
        if (airborne(&en[i]) || airborne(&en[j])) continue;
        float d = sqrtf(d2), push = (md - d) * (si || sj ? 1 : 0.5f);
        dx /= d; dy /= d;
        if (!si) { en[i].x -= dx * push; en[i].y -= dy * push; }
        if (!sj) { en[j].x += dx * push; en[j].y += dy * push; }
    }

    /* ataques */
    if (lvl[IT_SHOT]) { shot_cd -= dt; if (shot_cd <= 0) fire(); }
    for (int i = 0; i < MAXP; i++) if (sh[i].alive) {
        Shot *s = &sh[i];
        s->x += s->vx * dt; s->y += s->vy * dt; s->life -= dt;
        if (s->life <= 0) { s->alive = 0; continue; }
        float sr = 2 * shot_area();
        for (int k = 0; k < MAXE; k++) if (en[k].alive && k != s->last && !airborne(&en[k])) {
            float dx = en[k].x - s->x, dy = en[k].y - s->y, r = EN_SIZE[en[k].type] / 2 + sr;
            if (dx * dx + dy * dy > r * r) continue;
            hurt(&en[k], s->dmg);
            s->last = k;
            if (s->pierce-- <= 0) { s->alive = 0; break; }
        }
    }
    if (lvl[IT_AURA]) {
        aura_cd -= dt;
        if (aura_cd <= 0) {
            aura_cd = 0.5f * rate_mul();
            for (int k = 0; k < MAXE; k++) if (en[k].alive) {
                float dx = en[k].x - px, dy = en[k].y - py, r = aura_r + EN_SIZE[en[k].type] / 2;
                if (dx * dx + dy * dy < r * r) hurt(&en[k], AURA_DMG[lvl[IT_AURA] - 1] * dmg_mul());
            }
        }
    }
    if (lvl[IT_ORBIT]) {
        int L = lvl[IT_ORBIT] - 1;
        orb_ang += dt * 2 * PI / (ORB_T[L] * rate_mul());
        float r = ORB_R[L] * area_mul(), br = 4 * area_mul();
        for (int b = 0; b < ORB_N[L]; b++) {
            float a = orb_ang + b * 2 * PI / ORB_N[L], bx = px + cosf(a) * r, by = py + sinf(a) * r;
            for (int k = 0; k < MAXE; k++) if (en[k].alive && en[k].orb_cd <= 0) {
                float dx = en[k].x - bx, dy = en[k].y - by, rr = EN_SIZE[en[k].type] / 2 + br;
                if (dx * dx + dy * dy < rr * rr) { hurt(&en[k], ORB_DMG[L] * dmg_mul()); en[k].orb_cd = 0.5f; }
            }
        }
    }
    if (lvl[IT_WAVE]) {
        int L = lvl[IT_WAVE] - 1;
        wave_cd -= dt;
        if (wave_cd <= 0) { wave_cd = WAVE_CD[L] * rate_mul(); wave_t = 0; wave_id++; }
        if (wave_t >= 0) {
            wave_t += dt;
            float r = WAVE_R[L] * area_mul() * (wave_t > 0.3f ? 1 : wave_t / 0.3f);
            for (int k = 0; k < MAXE; k++) if (en[k].alive && en[k].wave_id != wave_id) {
                float dx = en[k].x - px, dy = en[k].y - py, d = sqrtf(dx * dx + dy * dy) + 0.001f;
                if (d > r + EN_SIZE[en[k].type] / 2) continue;
                en[k].wave_id = wave_id;
                if (en[k].type != EN_BOSS && !en[k].straight) {
                    float pu = WAVE_PUSH[L] * resist(en[k].type);
                    en[k].x += dx / d * pu; en[k].y += dy / d * pu;
                }
                hurt(&en[k], WAVE_DMG[L] * dmg_mul());
            }
            if (wave_t > 0.3f) wave_t = -1;
        }
    }

    /* gemas: el imán las atrae; al tocarlas suman experiencia */
    for (int i = 0; i < MAXG; i++) if (gm[i].alive) {
        Gem *g = &gm[i];
        float dx = px - g->x, dy = py - g->y, d = sqrtf(dx * dx + dy * dy) + 0.001f;
        if (d < 8) {
            g->alive = 0;
            xp += g->big ? (xp_need() - xp > g->xp ? xp_need() - xp : g->xp) : g->xp;
            while (xp >= xp_need()) { xp -= xp_need(); level++; pending++; if (level < 64) level_t[level] = (short)game_t; }
        } else if (d < magnet()) { g->x += dx / d * 220 * dt; g->y += dy / d * 220 * dt; }
    }
    if (pending > 0 && !fill) deal_cards();
}

/* ------------------------------------------------------------- dibujo */
/* en pausa o eligiendo tarjeta, el juego se atenúa (sin panel de fondo) */
static int faded;
static Color gc(Color c) { return faded ? color_alpha(c, (int)(c >> 24) / 4) : c; }

static float sx(float x) { return x - px + W / 2.0f; }
static float sy(float y) { return y - py + H / 2.0f; }

static void ring(float cx, float cy, float r, float dot, Color c) {
    int n = (int)(r * 0.6f) + 8;
    for (int i = 0; i < n; i++) { float a = i * 2 * PI / n; gfx_circle(cx + cosf(a) * r, cy + sinf(a) * r, dot, c); }
}

static void tri(float cx, float cy, float ang, float len, float half_w, Color c) {
    float ca = cosf(ang), sa = sinf(ang), p[6] = {
        cx + ca * len * 0.6f, cy + sa * len * 0.6f,
        cx - ca * len * 0.4f - sa * half_w, cy - sa * len * 0.4f + ca * half_w,
        cx - ca * len * 0.4f + sa * half_w, cy - sa * len * 0.4f - ca * half_w };
    gfx_poly(p, 3, c);
}

static void square(float cx, float cy, float h, Color c) {
    float p[8] = { cx - h, cy - h, cx + h, cy - h, cx + h, cy + h, cx - h, cy + h };
    gfx_poly(p, 4, c);
}

static void diamond(float cx, float cy, float h, Color c) {
    float p[8] = { cx, cy - h, cx + h, cy, cx, cy + h, cx - h, cy };
    gfx_poly(p, 4, c);
}

/* medio óvalo con la base plana (base en cy + ry / 2); gfx_poly admite hasta 8 vértices */
static void dome(float cx, float cy, float rx, float ry, Color c) {
    float p[16];
    for (int i = 0; i <= 7; i++) {
        float a = PI + i * PI / 7;
        p[i * 2] = cx + cosf(a) * rx; p[i * 2 + 1] = cy + ry / 2 + sinf(a) * ry;
    }
    gfx_poly(p, 8, c);
}

static void oval(float cx, float cy, float rx, float ry, Color c) {
    float p[16];
    for (int i = 0; i < 8; i++) { float a = i * 2 * PI / 8; p[i * 2] = cx + cosf(a) * rx; p[i * 2 + 1] = cy + sinf(a) * ry; }
    gfx_poly(p, 8, c);
}

/* el saltador: una cúpula (algo que rebota). Se aplasta antes de saltar y al caer, y se
 * estira en el aire (decorativo: con animaciones desactivadas, no); en el aire va más
 * alto que su sombra y tenue */
static void draw_jumper(const Enemy *e, Color c) {
    float x = sx(e->x), y = sy(e->y), kx = 1, ky = 1, lift = 0;
    int motion = !widget_reduce_motion();
    if (e->ch_ph == JP_AIR) {
        float k = e->ch_t > 0 ? 1 - e->ch_t / e->ch_len : 1;
        lift = sinf(PI * k) * 22;
        if (motion) { kx = 0.85f; ky = 1.2f; }
        c = color_alpha(c, (int)(c >> 24) * 3 / 5);
    } else if (motion && (e->ch_ph == JP_SQUASH || (e->ch_ph == JP_REST && e->fx_t > JP_RING_T - 0.12f))) {
        kx = 1.25f; ky = 0.7f;
    }
    float rx = 13 * kx, ry = 18 * ky, base = y + 9;   /* la base queda en el suelo */
    dome(x, base - ry / 2 - lift, rx, ry, c);
    dome(x, base - 4 - (ry - 7) / 2 - lift, rx - 4, ry - 7, gc(color_alpha(color_mix(COL_ENEMY, theme->ink, 0.55f), (int)(c >> 24))));
}

static void draw_enemy(const Enemy *e) {
    float x = sx(e->x), y = sy(e->y), s = EN_SIZE[e->type];
    Color c = gc(e->flash > 0 ? color_mix(COL_ENEMY, COL_PLAYER, 0.6f) : COL_ENEMY);
    /* apunta hacia donde va: al jugador, o en su línea recta si es de una fila */
    float a = e->straight ? atan2f(e->vy, e->vx) : atan2f(py - e->y, px - e->x);
    switch (e->type) {
    case EN_BASIC: tri(x, y, a, s, s * 0.5f, c); break;
    case EN_FAST:  tri(x, y, a, s * 1.2f, s * 0.3f, c); break;
    case EN_SLOW:  square(x, y, s / 2, c); break;
    case EN_BOSS:
        if (e->kind == BK_JUMP) { draw_jumper(e, c); break; }
        square(x, y, s / 2, c); square(x, y, s / 2 - 4, gc(color_mix(COL_ENEMY, theme->ink, 0.55f))); break;
    }
}

static void boss_arrow(void) {
    for (int i = 0; i < MAXE; i++) if (en[i].alive && en[i].type == EN_BOSS) {
        float x = sx(en[i].x), y = sy(en[i].y), h = EN_SIZE[EN_BOSS] / 2;
        if (x > MARGIN - h && x < W - MARGIN + h && y > MARGIN - h && y < H - MARGIN + h) continue;   /* se ve: sin flecha */
        float a = atan2f(y - H / 2.0f, x - W / 2.0f), ca = cosf(a), sa = sinf(a);
        float lim = MARGIN + 6, kx = (W / 2.0f - lim) / (fabsf(ca) + 1e-4f), ky = (H / 2.0f - lim) / (fabsf(sa) + 1e-4f);
        float k = kx < ky ? kx : ky;
        /* aviso: no es un enemigo; late (más grande) con cada embestida con que se acerca */
        int big = en[i].ch_ph == CH_DASH || airborne(&en[i]);
        tri(W / 2.0f + ca * k, H / 2.0f + sa * k, a, big ? 15 : 11, big ? 7 : 5, gc(theme->accent));
    }
}

/* aviso de formación: flecha en el borde, del lado por donde viene */
static void form_arrow(void) {
    if (warn_t <= 0) return;
    float ca = cosf(warn_a), sa = sinf(warn_a), lim = MARGIN + 6;
    float kx = (W / 2.0f - lim) / (fabsf(ca) + 1e-4f), ky = (H / 2.0f - lim) / (fabsf(sa) + 1e-4f);
    float k = kx < ky ? kx : ky;
    for (int i = -1; i <= 1; i++) {   /* tres flechas en fila: distinta de la del jefe */
        float ox = -sa * i * 14, oy = ca * i * 14;
        tri(W / 2.0f + ca * k + ox, H / 2.0f + sa * k + oy, warn_a, 9, 4, gc(theme->accent));
    }
}

static void icon(int item, float cx, float cy) {
    Color c = COL_ATTACK;
    switch (item) {
    case IT_SHOT:   gfx_circle(cx + 5, cy, 3, c); gfx_rect((int)cx - 9, (int)cy - 1, 10, 2, color_alpha(c, 150)); break;
    case IT_AURA:   gfx_circle(cx, cy, 9, color_alpha(c, 60)); ring(cx, cy, 9, 1.1f, c); gfx_circle(cx, cy, 3, COL_PLAYER); break;
    case IT_ORBIT:  gfx_circle(cx, cy, 3, COL_PLAYER); for (int i = 0; i < 3; i++) gfx_circle(cx + cosf(i * 2.1f) * 9, cy + sinf(i * 2.1f) * 9, 2.5f, c); break;
    case IT_WAVE:   ring(cx, cy, 10, 1.0f, c); ring(cx, cy, 5, 1.0f, color_alpha(c, 150)); break;
    case IT_DMG:    tri(cx, cy + 1, -PI / 2, 18, 7, c); break;
    case IT_RATE:   for (int i = 0; i < 3; i++) gfx_rect((int)cx - 8 + i * 6, (int)cy - 3 - i * 3, 4, 6 + i * 3 + 3, c); break;
    case IT_AREA:   for (int i = 0; i < 4; i++) tri(cx + cosf(i * PI / 2) * 6, cy + sinf(i * PI / 2) * 6, i * PI / 2, 8, 4, c); break;
    case IT_SPEED:  tri(cx - 4, cy, 0, 12, 6, c); tri(cx + 5, cy, 0, 12, 6, c); break;
    case IT_MAGNET: ring(cx, cy, 9, 1.0f, color_alpha(c, 150)); diamond(cx, cy, 5, COL_GEM); break;
    case IT_HEALTH: gfx_rect((int)cx - 2, (int)cy - 8, 5, 17, c); gfx_rect((int)cx - 8, (int)cy - 2, 17, 5, c); break;
    case IT_ARMOR:  gfx_rect((int)cx - 7, (int)cy - 8, 15, 8, c); tri(cx, cy + 3, PI / 2, 14, 7.5f, c); break;
    }
}

static void draw_card(int i, int item, int next_lvl) {
    int x, y, w, h;
    card_rect(i, &x, &y, &w, &h);
    gfx_round_rect(x, y, w, h, 6, theme->surface);
    float iy = (float)y + h / 2.0f - 14;
    icon(item, x + w / 2.0f, iy);
    gfx_text(x + w / 2, (int)iy + 14, tr(T_SHOT + item), theme->text, 11, ALIGN_CENTER | TEXT_SHADOW);
    for (int k = 0; k < MAX_LEVEL; k++)   /* nivel: 5 puntitos (no depende del idioma) */
        gfx_circle(x + w / 2.0f + (k - 2) * 7, (float)y + h - 8, 2, k < next_lvl ? theme->accent : theme->line);
    if (focused) {   /* número de la tecla que la elige */
        wchar_t n[4]; wsprintfW(n, L"%d", i + 1);
        gfx_text(x + 5, y + 3, n, theme->sub, 11, ALIGN_LEFT | TEXT_SHADOW);
    }
}

static void fmt_time(wchar_t *b, int s) { wsprintfW(b, L"%d:%02d", s / 60, s % 60); }

static void play_button(float cx, float cy) {
    gfx_circle(cx, cy, 20, theme->ok);
    for (int i = 0; i < 12; i++) gfx_rect((int)cx - 5 + i, (int)cy - (12 - i) / 2, 1, 12 - i, theme->ink);
}

static void draw_best_line(int y) {
    wchar_t buf[48], num[16];
    if (state == RESULT && new_record) { gfx_text(W / 2, y, tr(T_NEW_RECORD), theme->accent, 12, ALIGN_CENTER | TEXT_SHADOW); return; }
    if (best > 0) fmt_time(num, best); else lstrcpyW(num, tr(T_NO_RECORD));
    wsprintfW(buf, tr(T_BEST), num);
    gfx_text(W / 2, y, buf, theme->sub, 12, ALIGN_CENTER | TEXT_SHADOW);
}

/* botón «nueva partida» de la pausa, debajo del aviso */
static void new_game_rect(int *x, int *y, int *w, int *h) {
    int tw = gfx_text_width(tr(T_SURE), -1, 12, 0), t2 = gfx_text_width(tr(T_NEW_GAME), -1, 12, 0);
    *w = (tw > t2 ? tw : t2) + 16; *h = 20;
    *x = (W - *w) / 2; *y = H / 2 + 26;
}

static void draw(void) {
    wchar_t buf[32];
    gfx_clear_hit();

    if (state == START) {
        gfx_text(W / 2, MARGIN + 1, tr(focused ? T_PICK : T_CLICK_PICK), theme->sub, 12, ALIGN_CENTER | TEXT_SHADOW);
        for (int i = 0; i < N_ATTACKS; i++) draw_card(i, i, 1);
        return;
    }
    if (state == RESULT) {
        draw_best_line(MARGIN + 1);
        fmt_time(buf, (int)game_t);
        gfx_text(W / 2, H / 2 - 40, buf, new_record ? theme->accent : theme->text, 40, ALIGN_CENTER | TEXT_SHADOW);
        play_button(W / 2.0f, H / 2.0f + 36);
        return;
    }

    faded = state == CARDS || paused;
    /* el mundo se ve por una ventana que respeta el margen: lo que entra desde fuera
     * aparece en su borde, no en el de la celda */
    gfx_clip(MARGIN, MARGIN, W - 2 * MARGIN, H - 2 * MARGIN);
    /* rejilla tenue: decorativa, para que se note el movimiento */
    int g = 24, ox = (int)floorf(px) % g, oy = (int)floorf(py) % g;
    if (ox < 0) ox += g;
    if (oy < 0) oy += g;
    for (int y = MARGIN + g - oy; y < H - MARGIN; y += g)
        for (int x = MARGIN + g - ox; x < W - MARGIN; x += g) gfx_rect(x, y, 1, 1, theme->line);

    for (int i = 0; i < MAXG; i++) if (gm[i].alive) diamond(sx(gm[i].x), sy(gm[i].y), gm[i].big ? 5 : gm[i].xp > 3 ? 4 : 3, gc(COL_GEM));   /* la que acumula, más grande */
    /* aviso de embestida: línea de puntos por donde va a pasar el jefe (información) */
    for (int i = 0; i < MAXE; i++) if (en[i].alive && en[i].ch_ph == CH_AIM && !en[i].ch_far) {
        float x = sx(en[i].x), y = sy(en[i].y), len = en[i].ch_len;
        for (float k = EN_SIZE[EN_BOSS] / 2 + 4; k < len; k += 8)
            gfx_circle(x + en[i].ch_dx * k, y + en[i].ch_dy * k, 1.5f, gc(theme->accent));
    }
    /* aviso de salto: círculo de puntos donde va a caer, que se llena como cuenta regresiva
     * (información); la sombra del saltador en el suelo, bajo él (decorativa) */
    for (int i = 0; i < MAXE; i++) if (en[i].alive && airborne(&en[i])) {
        float x = sx(en[i].jx1), y = sy(en[i].jy1), k = en[i].ch_t > 0 ? 1 - en[i].ch_t / en[i].ch_len : 1;
        gfx_circle(x, y, JP_R * k, gc(color_alpha(theme->accent, 45)));
        ring(x, y, JP_R, 1.5f, gc(theme->accent));
        oval(sx(en[i].x), sy(en[i].y) + 7, 10, 4, gc(color_alpha(theme->ink, 150)));
    }
    for (int i = 0; i < MAXE; i++) if (en[i].alive && !airborne(&en[i])) draw_enemy(&en[i]);
    for (int i = 0; i < MAXE; i++) if (en[i].alive && airborne(&en[i])) draw_enemy(&en[i]);   /* encima de todos */
    /* al caer el saltador: un anillo que se abre (transitorio, ~250 ms) */
    for (int i = 0; i < MAXE; i++) if (en[i].alive && en[i].type == EN_BOSS && en[i].fx_t > 0) {
        float k = 1 - en[i].fx_t / JP_RING_T;
        ring(sx(en[i].x), sy(en[i].y), JP_R + k * 10, 1.2f, gc(color_alpha(COL_ENEMY, (int)(200 * (1 - k)))));
    }
    float cx = W / 2.0f, cy = H / 2.0f;
    if (lvl[IT_AURA]) {
        float r = AURA_R[lvl[IT_AURA] - 1] * area_mul();
        gfx_circle(cx, cy, r, gc(color_alpha(COL_ATTACK, 28)));
        ring(cx, cy, r, 0.8f, gc(color_alpha(COL_ATTACK, 120)));
    }
    if (lvl[IT_WAVE] && wave_t >= 0) {
        int L = lvl[IT_WAVE] - 1;
        ring(cx, cy, WAVE_R[L] * area_mul() * (wave_t / 0.3f > 1 ? 1 : wave_t / 0.3f), 1.2f, gc(COL_ATTACK));
    }
    if (lvl[IT_ORBIT]) {
        int L = lvl[IT_ORBIT] - 1;
        float r = ORB_R[L] * area_mul();
        for (int b = 0; b < ORB_N[L]; b++) {
            float a = orb_ang + b * 2 * PI / ORB_N[L];
            gfx_circle(cx + cosf(a) * r, cy + sinf(a) * r, 4 * area_mul(), gc(COL_ATTACK));
        }
    }
    for (int i = 0; i < MAXP; i++) if (sh[i].alive) gfx_circle(sx(sh[i].x), sy(sh[i].y), 2 * shot_area(), gc(COL_ATTACK));
    int blink = invuln > 0 && !widget_reduce_motion() && ((int)(invuln * 12.5f) & 1);
    gfx_circle(cx, cy, 6, gc(blink ? color_alpha(COL_PLAYER, 110) : COL_PLAYER));
    boss_arrow();
    form_arrow();

    gfx_clip(0, 0, 0, 0);

    /* marcador: tiempo, vida y experiencia */
    fmt_time(buf, (int)game_t);
    gfx_text(MARGIN + 1, MARGIN - 1, buf, theme->text, 14, ALIGN_LEFT | TEXT_SHADOW);
    int bw = 54, bx = W - MARGIN - 1 - bw, by = MARGIN + 5;   /* su borde (1 px) queda dentro del margen */
    gfx_round_rect(bx - 1, by - 1, bw + 2, 8, 4, theme->surface);   /* borde oscuro: se ve en fondo claro */
    int fw = (int)(bw * (hp > 0 ? hp : 0) / hp_max());
    if (fw > 0) gfx_round_rect(bx, by, fw, 6, 3, theme->text);
    gfx_round_rect(MARGIN, H - MARGIN - 3, W - 2 * MARGIN, 3, 1, theme->surface);
    int xw = (W - 2 * MARGIN) * xp / xp_need();
    if (xw > 0) gfx_round_rect(MARGIN, H - MARGIN - 3, xw, 3, 1, COL_GEM);

    if (paused) {   /* también en las tarjetas (Esc o al reabrir): así se puede empezar de nuevo */
        gfx_text_wrap(W / 2, H / 2 - 8, tr_base(TB_PAUSED), theme->accent, 12, ALIGN_CENTER | TEXT_SHADOW);
        int bx, by, bw, bh;
        new_game_rect(&bx, &by, &bw, &bh);
        gfx_round_rect(bx, by, bw, bh, 4, theme->surface);
        gfx_text(W / 2, by + 3, tr(armed ? T_SURE : T_NEW_GAME), armed ? theme->accent : theme->sub, 12, ALIGN_CENTER | TEXT_SHADOW);
    } else if (state == CARDS) {
        for (int i = 0; i < card_n; i++) draw_card(i, card_item[i], lvl[card_item[i]] + 1);
    }
}

/* ------------------------------------------------------------- entradas */
static int mouse(int x, int y, int ev) {
    if (ev != MOUSE_DOWN) return 0;
    if (paused && (state == PLAY || state == CARDS)) {
        int bx, by, bw, bh;
        new_game_rect(&bx, &by, &bw, &bh);
        if (x >= bx && x < bx + bw && y >= by && y < by + bh) {   /* dos clics: uno suelto no borra la partida */
            if (armed) { armed = 0; paused = 0; state = START; } else armed = 1;
            widget_redraw();
            return 1;
        }
        paused = 0; armed = 0;
        if (state == PLAY) widget_set_fps(FPS_MOVE);
        widget_redraw();
        return 1;
    }
    if (state == START || state == CARDS) {
        int n = state == START ? N_ATTACKS : card_n;
        for (int i = 0; i < n; i++) {
            int cx, cy, cw, ch;
            card_rect(i, &cx, &cy, &cw, &ch);
            if (x >= cx && x < cx + cw && y >= cy && y < cy + ch) { choose(i); return 1; }
        }
        return 0;
    }
    if (state == RESULT) {
        float dx = x - W / 2.0f, dy = y - (H / 2.0f + 36);
        if (dx * dx + dy * dy > 400) return 0;
        state = START; widget_redraw();
        return 1;
    }
    return 0;
}

static void pause_game(void);
static int key(int vk, int scan, int down) {
    (void)vk;
    int dir = -1;
    switch (scan) {
    case 0x11: case 0x148: dir = 0; break;   /* W, arriba */
    case 0x1F: case 0x150: dir = 1; break;   /* S, abajo */
    case 0x1E: case 0x14B: dir = 2; break;   /* A, izquierda */
    case 0x20: case 0x14D: dir = 3; break;   /* D, derecha */
    }
    if (dir >= 0) { held[dir] = down != 0; return 1; }
    if (down == 1 && scan == 0x01) {   /* Esc: pausa (o cancela el primer clic de «nueva partida») */
        if (armed) armed = 0;
        else if (state == PLAY || state == CARDS) { pause_game(); paused = 1; }
        else return 0;
        widget_redraw();
        return 1;
    }
    if (down == 1 && scan >= 0x02 && scan <= 0x05 && (state == START || (state == CARDS && !paused))) { choose(scan - 0x02); return 1; }
    return 0;
}

static void pause_game(void) {
    if (state == PLAY && !paused) { paused = 1; widget_set_fps(0); }
    for (int i = 0; i < 4; i++) held[i] = 0;
}

static void hide(int hidden) { if (hidden) pause_game(); widget_redraw(); }
static void focus(int f) { focused = f; if (!f) pause_game(); widget_redraw(); }

/* ------------------------------------------------------------- partida guardada */
/* Una partida dura minutos: al cerrar (clic central, Ctrl+Alt+Q, apagar la PC) se guarda
 * y al reabrir queda en pausa. Todo lo que la partida necesita para seguir, en orden;
 * SAVE_VERSION sube si cambia la lista o un tipo. */
#define SAVE_VERSION 4
#define SAVE_VARS(X) X(lvl) X(en) X(sh) X(gm) X(state) X(start_attack) X(unranked) \
    X(px) X(py) X(hp) X(invuln) X(game_t) X(spawn_acc) X(next_boss) X(ceil_t) \
    X(shot_cd) X(aura_cd) X(orb_ang) X(wave_cd) X(wave_t) X(t_fast) X(t_slow) X(next_form) \
    X(surge_end) X(calm_end) X(warn_t) X(warn_a) X(last_form) X(wave_id) X(level) X(xp) \
    X(pending) X(level_t) X(card_item) X(card_n) X(tail_acc) X(bag) X(bag_n) X(last_kind) \
    X(ghost_t) X(ghost_n)
#define SAVE_SIZE(v) + sizeof v
enum { SAVE_BYTES = 0 SAVE_VARS(SAVE_SIZE) };
/* fijo, no en la pila: un arreglo de más de 4 KB en la pila necesita el sondeo de pila
 * del runtime de C, que el .exe no lleva (ver FIDGETS_NOCRT en widget.c) */
static unsigned char save_buf[SAVE_BYTES];

static void save_game(void) {
    if (state != PLAY && state != CARDS) { widget_save(SAVE_VERSION, NULL, 0); return; }
    unsigned char *b = save_buf, *p = b;
#define SAVE_PUT(v) memcpy(p, &v, sizeof v); p += sizeof v;
    SAVE_VARS(SAVE_PUT)
    widget_save(SAVE_VERSION, b, SAVE_BYTES);
}

static int sane(float v) { return v == v && v > -1e9f && v < 1e9f; }

/* solo lo que podría romper algo (índices, tipos); el archivo ya trae su suma */
static int save_ok(void) {
    if ((state != PLAY && state != CARDS) || start_attack < 0 || start_attack >= N_ATTACKS) return 0;
    if (!sane(px) || !sane(py) || !sane(hp) || !sane(game_t) || level < 1 || pending < 0) return 0;
    for (int i = 0; i < IT_COUNT; i++) if (lvl[i] < 0 || lvl[i] > MAX_LEVEL) return 0;
    if (!lvl[start_attack]) return 0;
    if (state == CARDS && (card_n < 1 || card_n > N_CARDS)) return 0;
    for (int i = 0; i < card_n && i < 4; i++) if (card_item[i] < 0 || card_item[i] >= IT_COUNT) return 0;
    if (card_n < 0 || card_n > N_CARDS) return 0;
    for (int i = 0; i < MAXE; i++)
        if (en[i].alive && (en[i].type < 0 || en[i].type >= EN_TYPES || en[i].kind < 0 || en[i].kind >= BK_COUNT
                            || !sane(en[i].x) || !sane(en[i].y))) return 0;
    if (bag_n < 0 || bag_n > BK_COUNT) return 0;
    if (ghost_n < 0 || ghost_n > 128) return 0;
    for (int i = 0; i < ghost_n; i++) if (!sane(ghost_t[i])) return 0;
    for (int i = 0; i < BK_COUNT; i++) if (bag[i] < 0 || bag[i] >= BK_COUNT) return 0;
    for (int i = 0; i < MAXP; i++) if (sh[i].alive && (!sane(sh[i].x) || !sane(sh[i].y))) return 0;
    for (int i = 0; i < MAXG; i++) if (gm[i].alive && (!sane(gm[i].x) || !sane(gm[i].y))) return 0;
    return 1;
}

static void load_game(void) {
    unsigned char *b = save_buf;
    if (!widget_load(SAVE_VERSION, b, SAVE_BYTES)) return;
    const unsigned char *p = b;
#define SAVE_GET(v) memcpy(&v, p, sizeof v); p += sizeof v;
    SAVE_VARS(SAVE_GET)
    if (!save_ok()) {   /* no se puede seguir: vuelve al inicio */
        state = START;
        for (int i = 0; i < MAXE; i++) en[i].alive = 0;
        return;
    }
    paused = 1;   /* también en las tarjetas: así se puede elegir «nueva partida» */
}

static void closed(int by_user) { (void)by_user; save_game(); }

static void init(void) {
    wchar_t v[8];
    if (GetEnvironmentVariableW(L"SWARM_FILL", v, 8) > 0) fill = 1;
    if (GetEnvironmentVariableW(L"SWARM_LOG", log_path, MAX_PATH) >= MAX_PATH) log_path[0] = 0;
    if (GetEnvironmentVariableW(L"SWARM_TRACE", trace_path, MAX_PATH) >= MAX_PATH) trace_path[0] = 0;
    trace_init();
    if (GetEnvironmentVariableW(L"SWARM_START", v, 8) > 0)
        for (int i = 0; v[i] >= L'0' && v[i] <= L'9' && start_min < 30; i++) start_min = start_min * 10 + (v[i] - L'0');
    if (start_min > 30) start_min = 30;
    {
        static wchar_t b[128];
        if (GetEnvironmentVariableW(L"SWARM_BUILD", b, 128) > 0 && b[127] == 0) build_parse(b);
    }
    if (GetEnvironmentVariableW(L"SWARM_BOSS", v, 8) > 0 && v[0] >= L'0' && v[0] < L'0' + BK_COUNT) force_kind = v[0] - L'0';
    best = cfg_get_range(L"best", 0, 0, 1000000);
    load_game();
}

enum { M_CLEAR, M_CLEAR_YES, M_CLEAR_END, M_COUNT };
static const int MENU[M_COUNT + 1] = { [M_CLEAR] = T_CLEAR | MENU_SUB, [M_CLEAR_YES] = T_CLEAR_YES, [M_CLEAR_END] = MENU_END };
static const int HELP[] = { T_H_MOVE, T_H_PICK, T_H_PAUSE, T_H_RESUME, 0 };

static void on_menu(int i) {
    if (i == M_CLEAR_YES) { best = 0; new_record = 0; cfg_set_int(L"best", 0); widget_redraw(); }
}

int main(void) {
    WidgetDesc d = {
        .name = L"swarm", .w = W, .h = H, .fps = 0,
        .on_init = init, .on_tick = tick, .on_draw = draw,
        .on_key = key, .on_mouse = mouse, .on_hide = hide, .on_focus = focus, .on_close = closed,
        .texts = { TXT_ES, TXT_EN }, .ntexts = T_COUNT,
        .menu = MENU, .on_menu = on_menu, .help = HELP,
    };
    return widget_run(&d);
}
