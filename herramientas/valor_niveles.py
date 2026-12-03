"""T2 del plan de las tarjetas (ideas/swarm.md, «Rehacer las tarjetas»): cuánto vale cada
nivel de cada tarjeta actual. Herramienta de desarrollo; el widget no la necesita.

Empieza en un minuto con una build de referencia y la congela (SIM_CONGELAR: no toma más
tarjetas), cambiando el nivel de una sola tarjeta (0 = sin ella, con el cupo vacío). Lo
que dura desde ese minuto es el poder de la build tal cual. Área y órbita no están en la
referencia: entran en lugar de daño y de aura. El imán no se mide (se quita).

Todas las variantes usan las mismas semillas (la diferencia entre dos sale con menos
ruido) y un solo ataque inicial (con la build puesta, cuál fue el inicial no cambia nada).

Uso: python herramientas/valor_niveles.py --salida carpeta [--partidas 12] [--bots tu,tipico]
     [--momentos 3,8]
"""
import argparse, os, statistics as st, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import buscar_estrategia as be
from pruebas_bots import BOTS, PROCS, mmss

NAMES = {"shot": "disparo", "aura": "aura", "orbit": "órbita", "wave": "onda", "dmg": "daño", "rate": "cadencia",
         "area": "área", "speed": "velocidad", "health": "vida"}
ORDER = ("shot", "aura", "wave", "speed", "health", "rate", "dmg", "orbit", "area")
# minuto: build de referencia (a los 3 min, ~12 niveles; a los 8, la build completa)
REFS = {
    3: {"shot": 2, "aura": 1, "wave": 2, "speed": 2, "health": 2, "rate": 1, "dmg": 1},
    8: {"shot": 5, "aura": 5, "wave": 5, "speed": 5, "health": 5, "rate": 5, "dmg": 5},
}
SWAP = {"orbit": "aura", "area": "dmg"}   # las que no están: en lugar de cuál
CLEAR = ("SWARM_BOSS", "SWARM_BUILD", "SIM_SALTADOR_VIDA", "SIM_PASIVAS", "SIM_ATAQUES", "SIM_TODAS", "SWARM_TRACE",
         "SIM_SERVIDOR", "SIM_VER", "SIM_CONGELAR", "SIM_INICIOS")


def variant(ref, card, level):
    b = dict(ref)
    if card in SWAP:
        b.pop(SWAP[card])
    if level:
        b[card] = level
    else:
        b.pop(card, None)
    return b


def run_one(exe, bot, build, start, games, k):
    strat, hu, _ = BOTS[bot]
    env = {k2: v for k2, v in os.environ.items() if k2 not in CLEAR}
    first = next(a for a in ("shot", "aura", "orbit", "wave") if a in build)
    env.update(SIM_ESTRATEGIA=strat, SIM_HUMANO=hu, SIM_LISTA="1", SIM_CONGELAR="1", SIM_INICIOS=first,
               SWARM_BUILD=",".join(f"{c}{l}" for c, l in build.items()))
    out = subprocess.run([exe, str(games), str(1000 + 7919 * k), "0", str(start), "4", "1"], env=env,
                         capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
    return [float(l.split()[1]) - 60 * start for l in out.splitlines() if l.startswith("FIN ")]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--salida", required=True)
    ap.add_argument("--partidas", type=int, default=12)
    ap.add_argument("--bots", default="tu,tipico")
    ap.add_argument("--momentos", default="3,8")
    ap.add_argument("--cartas", default="")
    a = ap.parse_args()
    os.makedirs(a.salida, exist_ok=True)
    exe = os.path.join(a.salida, "sim.exe")
    be.compile_sim(exe)
    out = open(os.path.join(a.salida, "valor_niveles.txt"), "w", encoding="utf-8")
    cards = a.cartas.split(",") if a.cartas else ORDER

    def say(s):
        out.write(s + "\n"); out.flush(); print(s, flush=True)

    say(f"{PROCS * a.partidas} partidas por casilla; promedio de lo que dura desde el minuto de inicio"
        " (entre paréntesis, la mediana); build congelada")
    with ThreadPoolExecutor(PROCS) as pool:
        for start in map(int, a.momentos.split(",")):
            ref = REFS[start]
            for bot in a.bots.split(","):
                def measure(build):
                    res = list(pool.map(lambda k: run_one(exe, bot, build, start, a.partidas, k), range(PROCS)))
                    d = [e for r in res for e in r]
                    return st.mean(d), st.median(d)
                base = measure(ref)
                say(f"\n== desde el min {start}, bot {bot}; referencia "
                    + ", ".join(f"{NAMES[c]} {l}" for c, l in ref.items())
                    + f": {mmss(base[0])} ({mmss(base[1])})")
                say(f"{'':22s}" + "".join(f"{'nv ' + str(l):>14s}" for l in range(6)))
                for card in cards:
                    cells = []
                    for level in range(6):
                        if card in SWAP and level == 0:   # sin ella = la referencia sin la que reemplaza
                            m = measure(variant(ref, SWAP[card], 0))
                        elif card not in SWAP and level == ref.get(card):
                            m = base
                        else:
                            m = measure(variant(ref, card, level))
                        cells.append(f"{mmss(m[0])} ({mmss(m[1])})")
                    label = NAMES[card] + (f" (por {NAMES[SWAP[card]]})" if card in SWAP else "")
                    say(f"{label:22s}" + "".join(f"{c:>14s}" for c in cells))


if __name__ == "__main__":
    main()
