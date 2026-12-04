r"""Busca los pesos del bot 4 de swarm_sim (el que mira adelante) que más duran, con
límites humanos fijos: la base del techo humano (ideas/swarm.md, «Con qué jugador se
calibra»). Herramienta de desarrollo; el widget no la necesita.

Método: CMA-ES (estrategia evolutiva). Cada generación prueba `--pop` estrategias
cerca de la mejor estimación, todas con las mismas partidas (misma semilla: así se
comparan entre sí sin que el azar las separe), y mueve la estimación hacia las que más
duraron. La semilla cambia en cada generación para no aprenderse unas partidas. Al
final evalúa la mejor con muchas partidas nuevas.

Uso:
  python herramientas/buscar_estrategia.py --salida carpeta
         [--humano "lag=200,jump=150"] [--desde "l_tan=2,l_orbit=1"] [--gens 40]
         [--pop 14] [--partidas 20] [--semilla 1] [--fijos "cards=2"]
         [--objetivo parecido [--trazas %APPDATA%\fidgets\swarm_trazas.txt]]
--partidas es por ataque inicial (4 ataques). --desde fija el punto de partida (lo que
no se nombra, el valor por defecto del simulador). --fijos deja valores sin buscar.
--objetivo parecido busca el bot «tú»: el que más se parece a tus trazas (SWARM_TRACE)
en lo que mide comparar_traza.py (SIMIL, abajo), en vez del que más dura; conviene
--partidas 4 (cada estrategia graba y lee sus trazas).
--espacio tarjetas busca la build en vez del movimiento (T4 del plan de las tarjetas): los
pesos con que el bot elige tarjetas (c_*, ver pick_from en swarm_sim.c); el movimiento va
en --fijos (con c_pick=1). --tarjetas y --reaparecer pasan SIM_TARJETAS y SIM_REAPARECER.
Escribe en la carpeta: busqueda.csv (cada generación) y mejor.txt (la estrategia final
y su evaluación).
"""
import argparse, math, os, queue, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# lo que se busca: nombre, mínimo, máximo, escala logarítmica, valor por defecto (el del simulador)
SPACE = [
    # (ampliados el 2026-12-02 donde la primera búsqueda quedó pegada al límite)
    ("l_horizon", 0.1, 1.5, False, 0.6),
    ("l_safe", 0, 90, False, 40),
    ("l_danger", 0.05, 40, True, 1),
    ("l_hit", 1, 200, True, 20),
    ("l_jump", 10, 30000, True, 300),
    ("l_gem", 0, 20, False, 3),
    ("l_atk", 0, 10, False, 0),
    ("l_orbit_d", 30, 170, False, 90),
    ("l_orbit", 0, 4, False, 0.5),
    ("l_tan", 0, 12, False, 0.5),
    ("l_keep", 0, 3, False, 0.3),
    ("l_still", -4, 3, False, 0.2),
    ("boss_w", 0.5, 30, True, 3),
    ("gem_r", 30, 260, False, 120),
    ("mass_r", 60, 260, False, 170),
]

# --espacio tarjetas: el peso de cada mejora (de las que salen toma la de más peso) y
# cuánto suma ya tenerla (positivo: sube lo que tiene; negativo: prefiere lo nuevo)
CARD_SPACE = [("c_owned", -5, 5, False, 1)] + [(f"c_{it}", -5, 5, False, 0) for it in
              ("shot", "aura", "orbit", "wave", "dmg", "rate", "area", "speed", "health", "armor")]


def parse_kv(s):
    out = {}
    for part in filter(None, (s or "").split(",")):
        k, v = part.split("=")
        out[k.strip()] = float(v)
    return out


def to_unit(name, v):
    _, lo, hi, lg, _ = next(p for p in SPACE if p[0] == name)
    if lg:
        return (math.log(v) - math.log(lo)) / (math.log(hi) - math.log(lo))
    return (v - lo) / (hi - lo)


def from_unit(z):
    vals = {}
    for (name, lo, hi, lg, _), u in zip(SPACE, z):
        u = min(max(u, 0.0), 1.0)
        vals[name] = math.exp(math.log(lo) + u * (math.log(hi) - math.log(lo))) if lg else lo + u * (hi - lo)
    return vals


def fmt(vals):
    return ",".join(f"{k}={v:.4g}" for k, v in vals.items())


def compile_sim(exe):
    cmd = ["zig", "cc", "-target", "x86_64-windows-gnu", "-O2", "-std=c11", "-fno-math-errno", "-Wno-missing-braces",
           "-I", os.path.join(ROOT, "common"), os.path.join(ROOT, "herramientas", "swarm_sim.c"),
           os.path.join(ROOT, "common", "widget.c"), "-luser32", "-lgdi32", "-lwtsapi32", "-o", exe]
    for _ in range(3):   # la caché de zig falla a veces con varios procesos
        if subprocess.run(cmd).returncode == 0:
            return
    sys.exit("no compiló swarm_sim.c")


PARTS = 4   # cada evaluación en pedazos: reparte mejor los núcleos (si no, una generación espera a la estrategia más lenta)


class Workers:
    """simuladores en modo servidor (SIM_SERVIDOR), uno por hilo: lanzar un proceso por
    evaluación era lento (ver serve() en swarm_sim.c)"""

    def __init__(self, exe, humano, n):
        env = dict(os.environ, SIM_HUMANO=humano, SIM_SERVIDOR="1")
        for k in ("SWARM_BOSS", "SWARM_BUILD", "SIM_ESTRATEGIA", "SWARM_TRACE"):
            env.pop(k, None)
        self.free = queue.Queue()
        self.procs = []
        for _ in range(n):
            p = subprocess.Popen([exe, "1", "0", "0"], env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                 text=True, encoding="utf-8", errors="replace", bufsize=1)
            self.procs.append(p); self.free.put(p)

    def run(self, strat, games, seed, trace=None):
        p = self.free.get()
        try:
            p.stdin.write(f"{seed} {games} {strat or '-'}" + (f" {trace}" if trace else "") + "\n"); p.stdin.flush()
            line = p.stdout.readline()
        finally:
            self.free.put(p)
        m = re.match(r"OK mean=(\S+) med=(\S+)", line)
        if not m:
            raise RuntimeError("respuesta inesperada: " + line)
        return float(m[1]), float(m[2])

    def close(self):
        for p in self.procs:
            p.stdin.close(); p.wait()


def evaluate_split(pool, sims, strats, games, seed):
    """promedio de cada estrategia; todas con las mismas partidas (semillas seed*10+k)"""
    per = max(1, games // PARTS)
    jobs = [(i, k) for i in range(len(strats)) for k in range(PARTS)]
    outs = list(pool.map(lambda j: sims.run(strats[j[0]], per, seed * 10 + j[1])[0], jobs))
    res = [0.0] * len(strats)
    for (i, _), m in zip(jobs, outs):
        res[i] += m / PARTS
    return res


# --- objetivo «parecido»: el bot «tú» (paso 2 del plan, ideas/swarm.md) ---
# Se compara lo que resume comparar_traza.py de las trazas del bot con lo de tus trazas.
# Cada medida: (nombre, tolerancia, peso). La tolerancia es cuánto de diferencia cuenta
# como «una unidad» de diferencia; la nota es el promedio de (diferencia/tolerancia)² por
# peso, y la búsqueda la minimiza. Quedan fuera las reacciones al jefe (cuánto tardas
# en pulsar tras la línea o el círculo): esas las fijan los límites humanos, no la
# estrategia.
SIMIL = [
    ("dur", 90, 1),          # duración mediana de las partidas desde cero (s)
    ("techo", 60, 1),        # build completa (s)
    ("tras", 45, 1),         # cuánto duras tras la build (s)
    ("grp_p25", 8, 1), ("grp_med", 8, 1), ("grp_p75", 8, 1),   # distancia al centro del grupo (px)
    ("gap_p10", 4, 1), ("gap_p25", 4, 1), ("gap_med", 4, 1),   # hueco al enemigo más cercano (px)
    ("a30", 0.25, 1), ("a60", 0.8, 1),                         # enemigos a <30 y <60 px
    ("moving", 0.05, 1),     # fracción del tiempo con alguna tecla
    ("dirchg", 25, 0.5),     # cambios de teclas por minuto (el bot decide cada 175 ms: pesa menos)
    ("rev", 4, 1),           # inversiones del giro alrededor del grupo por minuto
    ("ccw", 0.08, 1),        # fracción del giro antihorario
    ("boss_side", 0.10, 1),  # fuera de la línea del embestidor al embestir
    ("jump_out", 0.06, 1),   # fuera del círculo del saltador al caer
    ("hits_min", 0.6, 1),    # golpes por minuto
    ("hit_emb", 0.03, 1), ("hit_salt", 0.03, 1),               # parte de los golpes del embestidor y del saltador
]


def trace_metrics(games):
    """las medidas de SIMIL para unas partidas leídas con comparar_traza.read"""
    sys.path.insert(0, os.path.join(ROOT, "herramientas"))
    import comparar_traza as ct
    s, ht = ct.summary(games)
    full = [g for g in games if g["head"].get("desde_min", "0") == "0"]
    durs = [int(g["head"]["segundos"]) for g in full]
    techos = [int(g["head"]["techo"]) for g in full if int(g["head"]["techo"]) >= 0]
    tras = [int(g["head"]["segundos"]) - int(g["head"]["techo"]) for g in full if int(g["head"]["techo"]) >= 0]
    tot = sum(ht.values()) or 1
    mean = lambda v: float(np.mean(v)) if v else float("nan")
    med = lambda v: float(np.median(v)) if v else float("nan")
    return {
        "dur": med(durs), "techo": med(techos), "tras": med(tras),
        "grp_p25": ct.pct(s["grp"], .25), "grp_med": ct.pct(s["grp"], .5), "grp_p75": ct.pct(s["grp"], .75),
        "gap_p10": ct.pct(s["gap"], .1), "gap_p25": ct.pct(s["gap"], .25), "gap_med": ct.pct(s["gap"], .5),
        "a30": mean(s["a30"]), "a60": mean(s["a60"]), "moving": mean(s["moving"]), "dirchg": mean(s["dirchg"]),
        "rev": mean(s["rev/min"]), "ccw": mean(s["ccw"]), "boss_side": mean(s["boss_side"]),
        "jump_out": mean(s["jump_out"]), "hits_min": mean(s["hits_min"]),
        "hit_emb": ht.get("embestidor", 0) / tot, "hit_salt": ht.get("saltador", 0) / tot,
    }


def simil_score(bot, you):
    """nota de diferencia (0 = igual; más es peor) y la diferencia de cada medida en tolerancias"""
    z, num, den = {}, 0.0, 0.0
    for name, tol, wt in SIMIL:
        if math.isnan(you[name]):
            continue
        d = (bot[name] - you[name]) / tol if not math.isnan(bot[name]) else 3.0   # le falta la medida: como 3 tolerancias
        z[name] = d
        num += wt * d * d; den += wt
    return num / den, z


def evaluate_simil(pool, sims, strats, games, seed, you, tmp):
    """como evaluate_split, pero cada pedazo graba su traza y la nota es el parecido
    (negativa: la búsqueda maximiza)"""
    sys.path.insert(0, os.path.join(ROOT, "herramientas"))
    import comparar_traza as ct
    per = max(1, games // PARTS)
    jobs = [(i, k) for i in range(len(strats)) for k in range(PARTS)]
    paths = {j: os.path.join(tmp, f"t{j[0]}_{j[1]}.txt") for j in jobs}
    for p in paths.values():
        if os.path.exists(p):
            os.remove(p)
    list(pool.map(lambda j: sims.run(strats[j[0]], per, seed * 10 + j[1], paths[j]), jobs))
    res, details = [], []
    for i in range(len(strats)):
        games_i = [g for k in range(PARTS) for g in ct.read(paths[(i, k)])]
        sc, z = simil_score(trace_metrics(games_i), you)
        res.append(-sc); details.append(z)
    for p in paths.values():
        os.remove(p)
    return res, details


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--salida", required=True)
    ap.add_argument("--humano", default="lag=200,jump=150")
    ap.add_argument("--desde", default="")
    ap.add_argument("--fijos", default="")
    ap.add_argument("--gens", type=int, default=40)
    ap.add_argument("--pop", type=int, default=14)
    ap.add_argument("--partidas", type=int, default=20)
    ap.add_argument("--semilla", type=int, default=1)
    ap.add_argument("--hilos", type=int, default=max(1, (os.cpu_count() or 4) - 2))
    ap.add_argument("--sigma", type=float, default=0.2)
    ap.add_argument("--objetivo", choices=("duracion", "parecido"), default="duracion")
    ap.add_argument("--trazas", default=os.path.join(os.environ.get("APPDATA", ""), "fidgets", "swarm_trazas.txt"))
    ap.add_argument("--espacio", choices=("movimiento", "tarjetas"), default="movimiento")
    ap.add_argument("--tarjetas", default="")
    ap.add_argument("--reaparecer", default="")
    ap.add_argument("--pesos", default="", help="con --objetivo parecido: «dur=4,techo=2» cambia el peso de esas medidas de SIMIL")
    a = ap.parse_args()
    if a.pesos:
        w_new = parse_kv(a.pesos)
        unknown = set(w_new) - {m for m, *_ in SIMIL}
        if unknown:
            sys.exit("--pesos: no conozco " + ", ".join(sorted(unknown)))
        SIMIL[:] = [(m, tol, w_new.get(m, wt)) for m, tol, wt in SIMIL]
    global SPACE
    if a.espacio == "tarjetas":
        SPACE = CARD_SPACE
    if a.tarjetas:
        os.environ["SIM_TARJETAS"] = a.tarjetas
    if a.reaparecer:
        os.environ["SIM_REAPARECER"] = a.reaparecer
    os.makedirs(a.salida, exist_ok=True)
    simil = a.objetivo == "parecido"
    if simil:
        sys.path.insert(0, os.path.join(ROOT, "herramientas"))
        import comparar_traza as ct
        you = trace_metrics(ct.read(a.trazas))
        tmp = os.path.join(a.salida, "trazas_tmp")
        os.makedirs(tmp, exist_ok=True)
        print("tus medidas: " + ", ".join(f"{k}={v:.3g}" for k, v in you.items()), flush=True)
    exe = os.path.join(a.salida, "sim.exe")
    compile_sim(exe)

    start = {p[0]: p[4] for p in SPACE}
    start.update(parse_kv(a.desde))
    fixed = a.fijos
    n = len(SPACE)
    mean = np.array([to_unit(k, start[k]) for k, *_ in SPACE])
    rng = np.random.default_rng(a.semilla)

    # CMA-ES estándar (Hansen, «The CMA Evolution Strategy: A Tutorial»), maximizando
    lam = a.pop
    mu = lam // 2
    w = np.log(mu + 0.5) - np.log(np.arange(1, mu + 1)); w /= w.sum()
    mueff = 1 / (w ** 2).sum()
    cc = (4 + mueff / n) / (n + 4 + 2 * mueff / n)
    cs = (mueff + 2) / (n + mueff + 5)
    c1 = 2 / ((n + 1.3) ** 2 + mueff)
    cmu = min(1 - c1, 2 * (mueff - 2 + 1 / mueff) / ((n + 2) ** 2 + mueff))
    damps = 1 + 2 * max(0, math.sqrt((mueff - 1) / (n + 1)) - 1) + cs
    chin = math.sqrt(n) * (1 - 1 / (4 * n) + 1 / (21 * n * n))
    pc = np.zeros(n); ps = np.zeros(n); C = np.eye(n); sigma = a.sigma
    best = (-math.inf, None, None)   # con --objetivo parecido la nota es negativa

    log = open(os.path.join(a.salida, "busqueda.csv"), "w", encoding="utf-8")
    log.write("gen;seg;mejor_gen;media_gen;mejor_hasta_ahora;sigma;estimacion\n")
    t0 = time.time()
    sims = Workers(exe, a.humano, a.hilos)
    with ThreadPoolExecutor(a.hilos) as pool:
        for g in range(a.gens):
            seed = a.semilla * 1000 + g
            D2, B = np.linalg.eigh(C); D = np.sqrt(np.maximum(D2, 1e-20))
            zs = rng.standard_normal((lam, n))
            ys = zs @ np.diag(D) @ B.T
            xs = mean + sigma * ys
            strats = [fmt(from_unit(x)) + ("," + fixed if fixed else "") for x in xs]
            if simil:
                res, _ = evaluate_simil(pool, sims, strats, a.partidas, seed, you, tmp)
            else:
                res = evaluate_split(pool, sims, strats, a.partidas, seed)
            order = np.argsort(res)[::-1]
            if res[order[0]] > best[0]:
                best = (res[order[0]], strats[order[0]], g)
            yw = (ys[order[:mu]] * w[:, None]).sum(0)
            mean = mean + sigma * yw
            Cinvsqrt = B @ np.diag(1 / D) @ B.T
            ps = (1 - cs) * ps + math.sqrt(cs * (2 - cs) * mueff) * (Cinvsqrt @ yw)
            hsig = np.linalg.norm(ps) / math.sqrt(1 - (1 - cs) ** (2 * (g + 1))) / chin < 1.4 + 2 / (n + 1)
            pc = (1 - cc) * pc + hsig * math.sqrt(cc * (2 - cc) * mueff) * yw
            yk = ys[order[:mu]]
            C = ((1 - c1 - cmu) * C + c1 * (np.outer(pc, pc) + (not hsig) * cc * (2 - cc) * C)
                 + cmu * (yk.T * w) @ yk)
            sigma *= math.exp((cs / damps) * (np.linalg.norm(ps) / chin - 1))
            mean = np.clip(mean, 0, 1)
            est = fmt(from_unit(mean))
            line = f"{g};{time.time() - t0:.0f};{res[order[0]]:.1f};{np.mean(res):.1f};{best[0]:.1f};{sigma:.3f};{est}"
            log.write(line + "\n"); log.flush()
            print(f"gen {g:3d}  {time.time() - t0:6.0f} s  mejor {res[order[0]]:6.1f}  media {np.mean(res):6.1f}  sigma {sigma:.3f}", flush=True)

        # evaluación final con partidas nuevas: la estimación final y la mejor vista
        final = fmt(from_unit(mean)) + ("," + fixed if fixed else "")
        cands = {"estimacion": final, "mejor_vista": best[1], "por_defecto": "" + (fixed if fixed else ""),
                 "desde": fmt(start) + ("," + fixed if fixed else "")}
        if simil:   # parecido con partidas nuevas: 4 x 12 por ataque cada una
            with open(os.path.join(a.salida, "mejor.txt"), "w", encoding="utf-8") as f:
                f.write(f"objetivo: parecido con {a.trazas}\nhumano: {a.humano}\ndesde: {a.desde}\nfijos: {a.fijos}\npesos: {a.pesos}\n")
                f.write("tus medidas: " + ", ".join(f"{k}={v:.3g}" for k, v in you.items()) + "\n")
                for name, s in cands.items():   # todas con las mismas partidas
                    r, z = evaluate_simil(pool, sims, [s], 48, 90000, you, tmp)
                    line = (f"{name}: diferencia {-r[0]:.2f} (192 partidas; 0 = igual a ti)\n  {s}\n  en tolerancias: "
                            + ", ".join(f"{k} {v:+.1f}" for k, v in z[0].items()) + "\n")
                    f.write(line); print(line, end="", flush=True)
            sims.close()
            return
        jobs = [(name, k) for name in cands for k in range(16)]   # 16 tandas de 12 por ataque cada una
        outs = list(pool.map(lambda j: sims.run(cands[j[0]], 12, 900000 + j[1]), jobs))
    sims.close()
    report = []
    for name, s in cands.items():
        means = [o[0] for j, o in zip(jobs, outs) if j[0] == name]
        meds = [o[1] for j, o in zip(jobs, outs) if j[0] == name]
        report.append((name, s, float(np.mean(means)), float(np.std(means) / math.sqrt(len(means))), float(np.median(meds))))
    with open(os.path.join(a.salida, "mejor.txt"), "w", encoding="utf-8") as f:
        f.write(f"humano: {a.humano}\ndesde: {a.desde}\nfijos: {a.fijos}\n")
        for name, s, m, se, md in report:
            line = f"{name}: promedio {m:.1f} s (± {se:.1f}), mediana de tandas {md:.0f} s (768 partidas)\n  {s}\n"
            f.write(line); print(line, end="")


if __name__ == "__main__":
    main()
