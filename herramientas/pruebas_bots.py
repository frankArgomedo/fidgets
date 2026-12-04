"""Paso 5 del plan (ideas/swarm.md): repite las pruebas de jefes y de la partida con
los bots calibrados (techo, «tú», típico y el techo con reflejos perfectos). Herramienta
de desarrollo; el widget no la necesita.

Cada prueba corre en varios procesos de swarm_sim (modo normal, bot 4) con las mismas
semillas en todas las pruebas, y junta cada partida (SIM_LISTA) y las métricas de jefes
(RESJEFE).

Uso: python herramientas/pruebas_bots.py --salida carpeta [--partidas 6] [--solo tu,tipico]
--partidas es por ataque inicial y por proceso (14 procesos: 6 → 336 partidas).
"""
import argparse, os, re, statistics as st, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "herramientas"))
import buscar_estrategia as be

# T7 (2026-12-04): buscado de nuevo con las tarjetas nuevas (v9, curva de T5, reponer 8 s),
# desde «pelear de cerca»; dura 13:20 (el de antes, 12:56)
TECHO = ("l_horizon=0.3915,l_safe=38.35,l_danger=1.005,l_hit=18.76,l_jump=1412,l_gem=10.4,l_atk=6.148,"
         "l_orbit_d=114.6,l_orbit=3.932,l_tan=6.354,l_keep=0.07346,l_still=2.435,boss_w=19.67,gem_r=61,mass_r=206")
# T7 (2026-12-04): buscado de nuevo con las 3 partidas de T6 que cuentan (--pesos dur=4); dura 7:15 (el de antes, 10:09)
TU = ("l_horizon=0.6631,l_safe=25.98,l_danger=1.207,l_hit=2.554,l_jump=1160,l_gem=12.08,l_atk=5.029,"
      "l_orbit_d=117.1,l_orbit=1.336,l_tan=3.244,l_keep=0.2009,l_still=2.199,boss_w=11.83,gem_r=147.4,mass_r=257.5")
PERFECTO = ("l_horizon=0.3178,l_safe=84.98,l_danger=1.159,l_hit=9.8,l_jump=8387,l_gem=5.168,l_atk=6.537,"
            "l_orbit_d=46.3,l_orbit=1.633,l_tan=9.462,l_keep=3,l_still=-0.224,boss_w=3.796,gem_r=161.7,mass_r=186.1")
# bot: (estrategia, límites humanos, partidas relativas: el perfecto decide en cada cuadro y es ~8 veces más lento)
BOTS = {
    "techo": (TECHO, "lag=200,jump=150", 1),
    "tu": (TU, "lag=200,jump=150", 1),
    "tipico": (TU, "lag=240,charge=50,jump=200,period=200,miss=10,err=5,jitter=10,lapse=1", 1),
    "perfecto": (PERFECTO, "period=22,lag=0,jump=0", 0.5),
}
FULL = "shot5,aura5,wave5,{p}5,health5,rate5,dmg5"
# prueba: (variables, minuto de inicio, bots que la corren)
TESTS = {
    "normal": ({}, 0, None),
    "embestidor": ({"SWARM_BOSS": "0"}, 0, None),
    "saltador_085": ({"SWARM_BOSS": "1"}, 0, None),
    "saltador_070": ({"SWARM_BOSS": "1", "SIM_SALTADOR_VIDA": "0.70"}, 0, None),
    "sin_velocidad": ({"SWARM_BUILD": "-speed"}, 0, ("techo", "tu", "tipico")),
    "min8_velocidad": ({"SWARM_BUILD": FULL.format(p="speed")}, 8, ("techo", "tu", "tipico")),
    "min8_alcance": ({"SWARM_BUILD": FULL.format(p="area")}, 8, ("techo", "tu", "tipico")),
    # pasivas con la misma cantidad de tarjetas: las del bot (velocidad, vida, cadencia,
    # daño; = «normal») con una cambiada por imán, o daño por alcance
    "imán_por_velocidad": ({"SIM_PASIVAS": "magnet,health,rate,dmg"}, 0, ("techo", "tu", "tipico")),
    "imán_por_vida": ({"SIM_PASIVAS": "speed,magnet,rate,dmg"}, 0, ("techo", "tu", "tipico")),
    "imán_por_cadencia": ({"SIM_PASIVAS": "speed,health,magnet,dmg"}, 0, ("techo", "tu", "tipico")),
    "imán_por_daño": ({"SIM_PASIVAS": "speed,health,rate,magnet"}, 0, ("techo", "tu", "tipico")),
    "alcance_por_daño": ({"SIM_PASIVAS": "speed,health,rate,area"}, 0, ("techo", "tu", "tipico")),
}
PROCS = 14
KINDS = ("embestidor", "saltador")


def run_one(exe, bot, test, games, k):
    strat, hu, _ = BOTS[bot]
    env_t, start, _ = TESTS[test]
    env = dict(os.environ, SIM_ESTRATEGIA=strat, SIM_HUMANO=hu, SIM_LISTA="1", **env_t)
    for v in ("SWARM_BOSS", "SWARM_BUILD", "SIM_SALTADOR_VIDA", "SIM_PASIVAS", "SWARM_TRACE", "SIM_SERVIDOR", "SIM_VER"):
        if v not in env_t:
            env.pop(v, None)
    out = subprocess.run([exe, str(games), str(1000 + 7919 * k), "0", str(start), "4", "1"], env=env,
                         capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
    ends = [tuple(map(float, l.split()[1:3])) for l in out.splitlines() if l.startswith("FIN ")]
    bosses = [dict(kv.split("=") for kv in l.split()[1:]) for l in out.splitlines() if l.startswith("RESJEFE ")]
    return ends, bosses


def mmss(s):
    return "-" if s != s else f"{int(s) // 60}:{int(s) % 60:02d}"


def summarize(ends, bosses, start):
    durs = [e for e, _ in ends]
    caps = [(e, c) for e, c in ends if c >= 0]
    tras = [e - c for e, c in caps if e < 1800]
    line = (f"mediana {mmss(st.median(durs))}  promedio {mmss(st.mean(durs))}  p25 {mmss(st.quantiles(durs, n=4)[0])}"
            f"  p75 {mmss(st.quantiles(durs, n=4)[2])}  | build completa {100 * len(caps) / len(durs):.0f}%"
            + (f" (a los {mmss(st.median([c for _, c in caps]))}), tras ella {mmss(st.median(tras))}" if caps and start == 0 else
               f", tras ella {mmss(st.median(tras))}" if tras else "")
            + (f"  | cortadas a los 30 min {sum(e >= 1800 for e in durs)}" if any(e >= 1800 for e in durs) else "")
            + f"  ({len(durs)} partidas)")
    for t in range(2):
        rows = [b for b in bosses if b["tipo"] == str(t)]
        if not rows:
            continue
        born = sum(int(b["salieron"]) for b in rows)
        dead = sum(int(b["muertos"]) for b in rows)
        life = sum(float(b["vida"]) * int(b["muertos"]) for b in rows) / dead if dead else float("nan")
        line += (f"\n    {KINDS[t]}: {st.mean(float(b['golpes_min']) for b in rows):.2f} golpes/min con él en juego,"
                 f" {st.mean(float(b['dano']) for b in rows):.0f}% del daño; salieron {born}, muertos {100 * dead / born:.0f}%"
                 f" en {life:.0f} s; golpe final suyo en {st.mean(float(b['final']) for b in rows):.0f}% de las muertes")
    return line


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--salida", required=True)
    ap.add_argument("--partidas", type=int, default=6)
    ap.add_argument("--solo", default="")
    ap.add_argument("--pruebas", default="")
    a = ap.parse_args()
    os.makedirs(a.salida, exist_ok=True)
    exe = os.path.join(a.salida, "sim.exe")
    be.compile_sim(exe)
    bots = a.solo.split(",") if a.solo else list(BOTS)
    tests = a.pruebas.split(",") if a.pruebas else list(TESTS)
    out = open(os.path.join(a.salida, "pruebas.txt"), "w", encoding="utf-8")
    with ThreadPoolExecutor(PROCS) as pool:
        for test in tests:
            env_t, start, only = TESTS[test]
            out.write(f"\n== {test}  {env_t}" + (f"  desde el min {start}" if start else "") + "\n")
            for bot in bots:
                if only and bot not in only:
                    continue
                games = max(1, round(a.partidas * BOTS[bot][2]))
                res = list(pool.map(lambda k: run_one(exe, bot, test, games, k), range(PROCS)))
                ends = [e for r in res for e in r[0]]
                bosses = [b for r in res for b in r[1]]
                line = f"  {bot:9s} " + summarize(ends, bosses, start)
                out.write(line + "\n"); out.flush(); print(f"{test} / {line}", flush=True)


if __name__ == "__main__":
    main()
