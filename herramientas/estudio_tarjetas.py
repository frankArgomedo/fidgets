"""Estudio de las tarjetas de swarm con los bots calibrados (techo, «tú», típico):
cuánto importa elegir, cuánto pesa la suerte de las 3 que salen, cuánto vale cada
pasiva y cada ataque (ideas/swarm.md, «Estudio de las tarjetas»). Herramienta de
desarrollo; el widget no la necesita.

Uso: python herramientas/estudio_tarjetas.py --salida carpeta [--partidas 6] [--bloques A,B,…]
"""
import argparse, itertools, os, statistics as st, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import buscar_estrategia as be
from pruebas_bots import BOTS, PROCS, mmss

BOT_NAMES = ("techo", "tu", "tipico")
ATTACKS = ("shot", "aura", "orbit", "wave")
NAMES = {"shot": "disparo", "aura": "aura", "orbit": "órbita", "wave": "onda", "dmg": "daño", "rate": "cadencia",
         "area": "alcance", "speed": "velocidad", "magnet": "imán", "health": "vida"}
PASSIVES = ("speed", "health", "rate", "dmg", "magnet", "area")
DEFAULT = ("speed", "health", "rate", "dmg")   # las del bot (como tus partidas), en orden


def first(x):
    rest = [p for p in DEFAULT if p != x]
    return ",".join([x] + rest[:3])


# bloque: [(nombre, variables, estrategia extra, minuto de inicio)]
BLOCKS = {
    "A elegir": [
        ("tus tarjetas", {}, "", 0),
        ("vida primero", {"SIM_PASIVAS": first("health")}, "", 0),
        ("al azar", {}, "cards=3", 0),
    ],
    "B suerte (entre todas las posibles)": [
        ("tus tarjetas, todas", {"SIM_TODAS": "1"}, "", 0),
        ("vida primero, todas", {"SIM_TODAS": "1", "SIM_PASIVAS": first("health")}, "", 0),
    ],
    "C cada pasiva primero (luego velocidad, vida, cadencia, daño)": [
        (f"{NAMES[p]} primero", {"SIM_PASIVAS": first(p)}, "", 0) for p in PASSIVES
    ],
    "D pasivas con la build completa desde el min 8 (disparo, aura, onda)": [
        ("+".join(NAMES[p] for p in combo), {"SWARM_BUILD": "shot5,aura5,wave5," + ",".join(p + "5" for p in combo)}, "", 8)
        for combo in itertools.combinations(PASSIVES, 4)
    ],
    "E los tres ataques que juntas": [
        ("+".join(NAMES[a] for a in trio), {"SIM_ATAQUES": ",".join(trio)}, "", 0)
        for trio in itertools.combinations(ATTACKS, 3)
    ],
    "F ataques con la build completa desde el min 8 (velocidad, vida, cadencia, daño)": [
        ("+".join(NAMES[a] for a in trio), {"SWARM_BUILD": ",".join(a + "5" for a in trio) + ",speed5,health5,rate5,dmg5"}, "", 8)
        for trio in itertools.combinations(ATTACKS, 3)
    ],
}
CLEAR = ("SWARM_BOSS", "SWARM_BUILD", "SIM_SALTADOR_VIDA", "SIM_PASIVAS", "SIM_ATAQUES", "SIM_TODAS", "SWARM_TRACE",
         "SIM_SERVIDOR", "SIM_VER")


def run_one(exe, bot, env_t, extra, start, games, k):
    strat, hu, _ = BOTS[bot]
    env = {k2: v for k2, v in os.environ.items() if k2 not in CLEAR}
    env.update(SIM_ESTRATEGIA=strat + ("," + extra if extra else ""), SIM_HUMANO=hu, SIM_LISTA="1", **env_t)
    out = subprocess.run([exe, str(games), str(1000 + 7919 * k), "0", str(start), "4", "1"], env=env,
                         capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
    return [tuple(map(float, l.split()[1:3])) for l in out.splitlines() if l.startswith("FIN ")]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--salida", required=True)
    ap.add_argument("--partidas", type=int, default=6)
    ap.add_argument("--bloques", default="")
    a = ap.parse_args()
    os.makedirs(a.salida, exist_ok=True)
    exe = os.path.join(a.salida, "sim.exe")
    be.compile_sim(exe)
    blocks = [b for b in BLOCKS if not a.bloques or b.split()[0] in a.bloques.split(",")]   # --bloques A,E
    out = open(os.path.join(a.salida, "tarjetas.txt"), "w", encoding="utf-8")

    def say(s):
        out.write(s + "\n"); out.flush(); print(s, flush=True)

    say(f"{PROCS * a.partidas * 4} partidas por prueba y bot; mediana (promedio) [p25–p75] · build completa")
    with ThreadPoolExecutor(PROCS) as pool:
        for b in blocks:
            say(f"\n== {b}")
            say(f"{'':34s}" + "".join(f"{n:>34s}" for n in BOT_NAMES))
            for name, env_t, extra, start in BLOCKS[b]:
                cells, per_attack = [], {}
                for bot in BOT_NAMES:
                    res = list(pool.map(lambda k: run_one(exe, bot, env_t, extra, start, a.partidas, k), range(PROCS)))
                    if "SIM_ATAQUES" in env_t:   # solo las partidas que empiezan con uno de esos ataques
                        trio = env_t["SIM_ATAQUES"].split(",")
                        res = [[e for i, e in enumerate(r) if ATTACKS[i // a.partidas] in trio] for r in res]
                    ends = [e for r in res for e in r]
                    durs = [e for e, _ in ends]
                    q = st.quantiles(durs, n=4)
                    built = 100 * sum(c >= 0 for _, c in ends) / len(ends)
                    cells.append(f"{mmss(st.median(durs))} ({mmss(st.mean(durs))}) [{mmss(q[0])}–{mmss(q[2])}] {built:3.0f}%")
                    if b.startswith("A") and name == "tus tarjetas":   # por ataque inicial: FIN sale en orden de ataque
                        for r in res:
                            for i, (e, _) in enumerate(r):
                                per_attack.setdefault((bot, i // a.partidas), []).append(e)
                say(f"{name:34s}" + "".join(f"{c:>34s}" for c in cells))
                if per_attack:
                    for at in range(4):
                        say(f"  empezando con {NAMES[ATTACKS[at]]:10s}" + "".join(
                            f"{mmss(st.median(per_attack[(bot, at)])):>34s}" for bot in BOT_NAMES))


if __name__ == "__main__":
    main()
