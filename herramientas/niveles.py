"""Juega una misma estrategia del bot 4 con varios niveles de límites humanos (paso 3 del
plan en ideas/swarm.md: el jugador típico sintético y los niveles). Herramienta de
desarrollo; el widget no la necesita.

Para cada nivel: duración (promedio y mediana) con muchas partidas, y en una parte de
ellas, las medidas de comparar_traza.py (con las reacciones al jefe, medidas igual que
en tus trazas). Si se da --trazas, compara además con tus partidas.

Uso:
  python herramientas/niveles.py --salida carpeta --estrategia "l_horizon=…"
         [--niveles "tú=lag=200,jump=150;típico=…"] [--partidas 12] [--tandas 16]
"""
import argparse, os, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import buscar_estrategia as be
import comparar_traza as ct

# Los niveles (2026-12-02). La reacción simple sale de Woods et al. 2015 (1 469 adultos de
# 18 a 65 años: 231 ms de media; ~190 ms la cifra clásica para universitarios; +0,55 ms
# por año) y de que decidir entre opciones cuesta 100–300 ms más que reaccionar. Lo
# demás (avisos sin ver, errores, imprecisión, distracciones, saturación) es criterio
# propio, sin estudio detrás: lo que separa los niveles es sobre todo la reacción.
LEVELS = {
    "tú": "lag=200,jump=150",
    "típico": "lag=240,charge=50,jump=200,period=200,miss=10,err=5,jitter=10,lapse=1",
    "flojo": "lag=280,charge=100,jump=250,period=225,miss=20,err=10,jitter=15,lapse=2,sat=1",
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--salida", required=True)
    ap.add_argument("--estrategia", required=True)
    ap.add_argument("--niveles", default="")
    ap.add_argument("--partidas", type=int, default=12, help="por ataque y tanda")
    ap.add_argument("--tandas", type=int, default=16)
    ap.add_argument("--trazas", default=os.path.join(os.environ.get("APPDATA", ""), "fidgets", "swarm_trazas.txt"))
    ap.add_argument("--hilos", type=int, default=max(1, (os.cpu_count() or 4) - 2))
    a = ap.parse_args()
    levels = dict(p.split("=", 1) for p in a.niveles.split(";")) if a.niveles else LEVELS
    os.makedirs(a.salida, exist_ok=True)
    exe = os.path.join(a.salida, "sim.exe")
    be.compile_sim(exe)
    you = be.trace_metrics(ct.read(a.trazas)) if os.path.exists(a.trazas) else None
    out = open(os.path.join(a.salida, "niveles.txt"), "w", encoding="utf-8")

    def say(s):
        out.write(s + "\n"); out.flush(); print(s, flush=True)

    say(f"estrategia: {a.estrategia}")
    rows = {}
    for name, hu in levels.items():
        sims = be.Workers(exe, hu, a.hilos)
        with ThreadPoolExecutor(a.hilos) as pool:
            # duración: las mismas tandas (semillas) en todos los niveles
            res = list(pool.map(lambda k: sims.run(a.estrategia, a.partidas, 700000 + k), range(a.tandas)))
            # medidas: 4 tandas con traza
            tmp = os.path.join(a.salida, "trazas_tmp")
            os.makedirs(tmp, exist_ok=True)
            paths = [os.path.join(tmp, f"{k}.txt") for k in range(4)]
            for p in paths:
                if os.path.exists(p):
                    os.remove(p)
            list(pool.map(lambda k: sims.run(a.estrategia, a.partidas, 800000 + k, paths[k]), range(4)))
        sims.close()
        games = [g for p in paths for g in ct.read(p)]
        m = be.trace_metrics(games)
        s, _ = ct.summary(games)
        m["boss_react"] = float(np.median(s["boss_react"])) if s["boss_react"] else float("nan")
        m["jump_react"] = float(np.median(s["jump_react"])) if s["jump_react"] else float("nan")
        means = [r[0] for r in res]
        rows[name] = (hu, float(np.mean(means)), float(np.std(means) / np.sqrt(len(means))), float(np.median([r[1] for r in res])), m)
        say(f"\n== {name}: {hu}")
        say(f"duración: promedio {be_t(rows[name][1])} (± {rows[name][2]:.0f} s), mediana de tandas {be_t(rows[name][3])}"
            f"  ({a.tandas * a.partidas * 4} partidas)")
        say("medidas: " + ", ".join(f"{k}={v:.3g}" for k, v in m.items()))
        if you:
            sc, z = be.simil_score(m, you)
            say(f"diferencia con tus trazas: {sc:.2f}  (" + ", ".join(f"{k} {v:+.1f}" for k, v in z.items()) + ")")
    if you:
        ys, _ = ct.summary(ct.read(a.trazas))
        say(f"\ntus reacciones (mismo cálculo): línea {np.median(ys['boss_react']) * 1000:.0f} ms, "
            f"círculo {np.median(ys['jump_react']) * 1000:.0f} ms")


def be_t(s):
    return f"{int(s) // 60}:{int(s) % 60:02d}"


if __name__ == "__main__":
    main()
