# Resume trazas de swarm (SWARM_TRACE) para comparar como juegas con el bot.
# Herramienta de desarrollo: no la necesita el widget.
#
# Uso:  python herramientas\comparar_traza.py %APPDATA%\fidgets\swarm_trazas.txt [bot.txt ...]
# Cada archivo puede tener varias partidas; resume cada archivo por separado.
import math
import statistics as st
import sys

DT = 0.2
NONE = 32767


def read(path):
    games, g = [], None
    for line in open(path, encoding="utf-8-sig", errors="replace"):
        line = line.strip()
        if line.startswith("# partida"):
            g = {"head": dict(kv.split("=") for kv in line.split()[2:]), "rows": [], "hits": []}
            games.append(g)
        elif line.startswith("#") or not line or g is None:
            continue
        elif line.startswith("ev "):
            p = line.split()
            g.setdefault("ev", []).append((int(p[1]), p[2], *map(int, p[3:])))
        elif line.startswith("golpe"):
            p = line.split()
            d = dict(kv.split("=") for kv in p[2:])
            g["hits"].append({"t": int(p[1]) / 10, **{k: int(v) for k, v in d.items()}})
        else:
            v = list(map(int, line.split()))
            g["rows"].append(dict(zip("t x y hp keys a30 a60 a120 gap cx cy bx by bph".split(), v)))
    return games


def pct(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(p * (len(v) - 1) + 0.5))] if v else float("nan")


def summary(games):
    s = {k: [] for k in "dur techo tras grp gap a30 a60 moving dirchg rev/min ccw boss_react boss_side jump_react jump_out hits_min".split()}
    hit_type = {}
    for g in games:
        h, rows = g["head"], g["rows"]
        dur = int(h["segundos"])
        s["dur"].append(dur)
        techo = int(h["techo"])
        if techo >= 0:
            s["techo"].append(techo)
            s["tras"].append(dur - techo)
        prev_keys, prev_ang = None, None
        changes = ccw = cw = 0
        for i, r in enumerate(rows):
            s["gap"].append(r["gap"])
            s["a30"].append(r["a30"])
            s["a60"].append(r["a60"])
            s["moving"].append(1 if r["keys"] else 0)
            if prev_keys is not None and r["keys"] != prev_keys:
                changes += 1
            prev_keys = r["keys"]
            if r["cx"] != NONE:
                d = math.hypot(r["cx"], r["cy"])
                s["grp"].append(d)
                ang = math.atan2(-r["cy"], -r["cx"])   # donde estas visto desde el grupo
                if prev_ang is not None:
                    da = (ang - prev_ang + math.pi) % (2 * math.pi) - math.pi
                    if abs(da) > 0.02:
                        if da > 0:
                            ccw += 1
                        else:
                            cw += 1
                prev_ang = ang
            else:
                prev_ang = None
        mins = max(dur / 60, 0.1)
        s["dirchg"].append(changes / mins)
        # giro suavizado: cuanto rotas alrededor del grupo en cada segundo; una inversion
        # es pasar de girar claramente a un lado a girar claramente al otro
        revs, last = 0, 0
        for i in range(5, len(rows)):
            a, b = rows[i - 5], rows[i]
            if NONE in (a["cx"], b["cx"]):
                continue
            da = (math.atan2(-b["cy"], -b["cx"]) - math.atan2(-a["cy"], -a["cx"]) + math.pi) % (2 * math.pi) - math.pi
            if abs(da) > 0.3:
                sg = 1 if da > 0 else -1
                if last and sg != last:
                    revs += 1
                last = sg
        s["rev/min"].append(revs / mins)
        # jefe, con los eventos al frame: desde que aparece la linea, cuanto tardas en
        # pulsar una direccion que te saca de costado, y si al embestir ya estas fuera
        ev = g.get("ev", [])
        keys_ev = [e for e in ev if e[1] == "k"]
        for e in ev:
            if e[1] != "b" or e[2] != 1:
                continue
            ms, dx, dy = e[0], e[7] / 1000, e[8] / 1000
            for k in keys_ev:
                if k[0] <= ms:
                    continue
                if k[0] > ms + 1500:
                    break
                kv = k[2]
                mx = (1 if kv & 8 else 0) - (1 if kv & 4 else 0)
                my = (1 if kv & 2 else 0) - (1 if kv & 1 else 0)
                nm = math.hypot(mx, my)
                if nm and abs(-mx * dy + my * dx) / nm > 0.5:
                    s["boss_react"].append((k[0] - ms) / 1000)
                    break
            dash = next((d for d in ev if d[1] == "b" and d[2] == 2 and d[0] > ms), None)
            if dash and dash[0] - ms < 1500:
                # al empezar la embestida: a que lado de la linea quedaste
                rx, ry = -e[5] + (dash[3] - e[3]), -e[6] + (dash[4] - e[4])   # tu posicion desde el jefe al apuntar
                side = abs(-rx * dy + ry * dx)
                s["boss_side"].append(1 if side > 18 else 0)
        # saltador (fases 10 + la suya: 14 en el aire, 15 al caer): desde que despega (y
        # aparece el circulo), cuanto tardas en cambiar de teclas, y si al caer quedas
        # fuera del circulo (38 px); al caer, bx/by es donde cayo visto desde ti
        for e in ev:
            if e[1] != "b" or e[2] != 14:
                continue
            ms = e[0]
            keys0 = next((k[2] for k in reversed(keys_ev) if k[0] <= ms), 0)
            first = next((k for k in keys_ev if ms < k[0] <= ms + 1500 and k[2] != keys0), None)
            if first:
                s["jump_react"].append((first[0] - ms) / 1000)
            land = next((d for d in ev if d[1] == "b" and d[2] == 15 and d[0] > ms), None)
            if land and land[0] - ms < 1500:
                s["jump_out"].append(1 if math.hypot(land[5], land[6]) >= 38 else 0)
        if ccw + cw:
            s["ccw"].append(ccw / (ccw + cw))
        s["hits_min"].append(len(g["hits"]) / mins)
        for hh in g["hits"]:
            k = ("saltador" if hh.get("jefe_fase", 0) >= 10 else "embestidor") if hh["tipo"] == 3 else "fila" if hh["fila"] else "comun"
            hit_type[k] = hit_type.get(k, 0) + 1
    return s, hit_type


def fmt_t(v):
    return f"{int(v) // 60}:{int(v) % 60:02d}" if v == v else "-"


def main():
    for path in sys.argv[1:]:
        games = read(path)
        s, ht = summary(games)
        n = len(games)
        tot = sum(ht.values()) or 1
        print(f"\n== {path}  ({n} partidas)")
        print(f"duracion mediana {fmt_t(st.median(s['dur']))}; build completa {fmt_t(st.median(s['techo'])) if s['techo'] else '-'};"
              f" tras la build {fmt_t(st.median(s['tras'])) if s['tras'] else '-'}")
        print(f"distancia al centro del grupo: p25 {pct(s['grp'], .25):.0f}  mediana {pct(s['grp'], .5):.0f}  p75 {pct(s['grp'], .75):.0f} px")
        print(f"hueco al enemigo mas cercano: p10 {pct(s['gap'], .1):.0f}  p25 {pct(s['gap'], .25):.0f}  mediana {pct(s['gap'], .5):.0f} px")
        print(f"enemigos a <30 px: media {st.mean(s['a30']):.1f}; a <60 px: media {st.mean(s['a60']):.1f}")
        print(f"tiempo moviendote {100 * st.mean(s['moving']):.0f}%; cambios de teclas {st.mean(s['dirchg']):.0f}/min")
        print(f"giro alrededor del grupo: {100 * st.mean(s['ccw']) if s['ccw'] else 0:.0f}% antihorario; inviertes el giro {st.mean(s['rev/min']):.0f}/min")
        if s["boss_react"]:
            print(f"jefe: pulsas una direccion de costado {st.median(s['boss_react']) * 1000:.0f} ms (mediana) despues de que aparece"
                  f" la linea ({len(s['boss_react'])} avisos)")
        if s["boss_side"]:
            print(f"jefe: al embestir ya estas fuera de su camino el {100 * st.mean(s['boss_side']):.0f}% de las veces")
        if s["jump_react"]:
            print(f"saltador: cambias de teclas {st.median(s['jump_react']) * 1000:.0f} ms (mediana) despues de que aparece"
                  f" el circulo ({len(s['jump_react'])} saltos)")
        if s["jump_out"]:
            print(f"saltador: al caer estas fuera del circulo el {100 * st.mean(s['jump_out']):.0f}% de las veces"
                  f" ({len(s['jump_out'])} caidas)")
        print(f"golpes {st.mean(s['hits_min']):.1f}/min: " + ", ".join(f"{k} {100 * v / tot:.0f}%" for k, v in sorted(ht.items())))


if __name__ == "__main__":
    main()
