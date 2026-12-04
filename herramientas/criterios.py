"""T4 del plan de las tarjetas (ideas/swarm.md, «Rehacer las tarjetas», punto 6): mide
los criterios de «situacional, sin trampas» para un juego de tarjetas. Herramienta de
desarrollo; el widget no la necesita.

Cada prueba es la partida entera (desde el min 0, eligiendo tarjetas), con los mismos
procesos y semillas en todas, y compara promedios:
  - inicios: los 4 ataques iniciales dentro de ±20 % (el peor ≥ 0,8 × el mejor);
  - azar: elegir al azar, más de ~30 % peor que con el plan (≤ 0,7 × el plan);
  - sin trampas: cada pasiva tomada primero (luego las del plan) ≥ 0,85 × la mejor;
  - sin imprescindibles: sin una tarjeta (nunca sale) ≥ 0,75 × el plan.
La quinta (varias builds buenas) la mide la búsqueda de builds.

Uso: python herramientas/criterios.py --salida carpeta [--tarjetas "SIM_TARJETAS"]
     [--reaparecer 0] [--curva "SIM_CURVA"] [--saltador 0.85] [--pasivas speed,health,rate,dmg] [--bots tu,tipico] [--partidas 6]
"""
import argparse, os, statistics as st, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import buscar_estrategia as be
from pruebas_bots import BOTS, PROCS, mmss

ATTACKS = ("shot", "aura", "orbit", "wave")
PASSIVES = ("dmg", "rate", "area", "speed", "magnet", "health", "armor")
NAMES = {"shot": "disparo", "aura": "aura", "orbit": "órbita", "wave": "onda", "dmg": "daño", "rate": "cadencia",
         "area": "área", "speed": "velocidad", "magnet": "imán", "health": "vida", "armor": "armadura"}


def off_items(tarjetas):
    """las tarjetas que no salen con ese SIM_TARJETAS (la armadura, salvo on=armor)"""
    off = {"armor"}
    for part in filter(None, tarjetas.split(";")):
        k, _, v = part.partition("=")
        if k in ("off", "on"):
            for it in v.split(","):
                (off.add if k == "off" else off.discard)(it)
    return off


def run_one(exe, bot, env_t, extra, games, k):
    strat, hu, _ = BOTS[bot]
    env = {k2: v for k2, v in os.environ.items() if not k2.startswith(("SIM_", "SWARM_"))}
    env.update(SIM_ESTRATEGIA=strat + extra, SIM_HUMANO=hu, SIM_LISTA="1", **env_t)
    out = subprocess.run([exe, str(games), str(1000 + 7919 * k), "0", "0", "4", "1"], env=env,
                         capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
    return [(float(l.split()[1]), int(l.split()[3])) for l in out.splitlines() if l.startswith("FIN ")]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--salida", required=True)
    ap.add_argument("--tarjetas", default="")
    ap.add_argument("--reaparecer", default="0")
    ap.add_argument("--curva", default="")
    ap.add_argument("--saltador", default="", help="SIM_SALTADOR_VIDA (vida relativa del saltador)")
    ap.add_argument("--pasivas", default="speed,health,rate,dmg")
    ap.add_argument("--bots", default="tu,tipico")
    ap.add_argument("--partidas", type=int, default=6)
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")   # «≥» en una consola cp1252
    os.makedirs(a.salida, exist_ok=True)
    exe = os.path.join(a.salida, "sim.exe")
    be.compile_sim(exe)
    out = open(os.path.join(a.salida, "criterios.txt"), "w", encoding="utf-8")

    def say(s):
        out.write(s + "\n"); out.flush(); print(s, flush=True)

    off = off_items(a.tarjetas)
    plan = a.pasivas.split(",")
    passives = [p for p in PASSIVES if p not in off]
    spare = [p for p in passives if p not in plan]   # para reemplazar una del plan
    base_env = {"SIM_TARJETAS": a.tarjetas, "SIM_REAPARECER": a.reaparecer, "SIM_PASIVAS": ",".join(plan), "SIM_CURVA": a.curva}
    if a.saltador:
        base_env["SIM_SALTADOR_VIDA"] = a.saltador
    say(f"tarjetas: {a.tarjetas or '(las de hoy)'}; reponer: {a.reaparecer} s; curva: {a.curva or '(la de hoy)'}; saltador: {a.saltador or '(el de hoy)'}; "
        f"plan: {', '.join(NAMES[p] for p in plan)}")
    say(f"{PROCS * a.partidas * 4} partidas por prueba; promedio (mediana)")
    ok_all = True
    with ThreadPoolExecutor(PROCS) as pool:
        for bot in a.bots.split(","):
            def measure(env_t=None, extra=""):
                env = dict(base_env, **(env_t or {}))
                res = list(pool.map(lambda k: run_one(exe, bot, env, extra, a.partidas, k), range(PROCS)))
                return [g for r in res for g in r]

            def stat(games):
                d = [e for e, _ in games]
                return st.mean(d), f"{mmss(st.mean(d))} ({mmss(st.median(d))})"

            say(f"\n== bot {bot}")
            games = measure()
            plan_m, plan_s = stat(games)
            say(f"con el plan: {plan_s}")
            # inicios
            per = {at: stat([g for g in games if g[1] == i]) for i, at in enumerate(ATTACKS)}
            best = max(m for m, _ in per.values())
            worst = min(m for m, _ in per.values())
            ok = worst >= 0.8 * best
            ok_all &= ok
            say(f"[{'ok' if ok else 'NO'}] inicios (peor {100 * worst / best:.0f} % del mejor, hace falta ≥ 80): "
                + ", ".join(f"{NAMES[at]} {s}" for at, (_, s) in per.items()))
            # azar
            az_m, az_s = stat(measure(extra=",cards=3"))
            ok = az_m <= 0.7 * plan_m
            ok_all &= ok
            say(f"[{'ok' if ok else 'NO'}] al azar {az_s} = {100 * az_m / plan_m:.0f} % del plan (hace falta ≤ 70)")
            # cada pasiva primero
            firsts = {}
            for p in passives:
                rest = [q for q in plan if q != p]
                firsts[p] = stat(measure({"SIM_PASIVAS": ",".join([p] + rest[:3])}))
            best = max(m for m, _ in firsts.values())
            bad = [p for p, (m, _) in firsts.items() if m < 0.85 * best]
            ok_all &= not bad
            say(f"[{'ok' if not bad else 'NO'}] cada pasiva primero (≥ 85 % de la mejor): "
                + ", ".join(f"{NAMES[p]} {s} {100 * m / best:.0f} %" for p, (m, s) in firsts.items()))
            # sin cada tarjeta
            withouts = {}
            for c in ATTACKS + tuple(passives):
                env_t = {"SWARM_BUILD": "-" + c}
                if c in ATTACKS:   # junta los otros tres (y no empieza con ella)
                    env_t["SIM_ATAQUES"] = env_t["SIM_INICIOS"] = ",".join(x for x in ATTACKS if x != c)
                if c in plan:   # la del plan la reemplaza la mejor de las que sobran
                    tries = [stat(measure(dict(env_t, SIM_PASIVAS=",".join(sp if q == c else q for q in plan))))
                             for sp in spare]
                    withouts[c] = max(tries)
                else:
                    withouts[c] = stat(measure(env_t))
            bad = [c for c, (m, _) in withouts.items() if m < 0.75 * plan_m]
            ok_all &= not bad
            say(f"[{'ok' if not bad else 'NO'}] sin cada tarjeta (≥ 75 % del plan): "
                + ", ".join(f"{NAMES[c]} {s} {100 * m / plan_m:.0f} %" for c, (m, s) in withouts.items()))
    say(f"\n{'PASA' if ok_all else 'NO PASA'} (los cuatro criterios con todos los bots)")


if __name__ == "__main__":
    main()
