"""Busca los pesos del bot 4 de swarm_sim (el que mira adelante) que más duran, con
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
--partidas es por ataque inicial (4 ataques). --desde fija el punto de partida (lo que
no se nombra, el valor por defecto del simulador). --fijos deja valores sin buscar.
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

    def run(self, strat, games, seed):
        p = self.free.get()
        try:
            p.stdin.write(f"{seed} {games} {strat or '-'}\n"); p.stdin.flush()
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
    a = ap.parse_args()
    os.makedirs(a.salida, exist_ok=True)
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
    best = (-1, None, None)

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
        cands = {"estimacion": final, "mejor_vista": best[1], "por_defecto": "" + (fixed if fixed else "")}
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
