"""Match the Transperth timetable to the lane network and write streets/timetable.gz.

Input: the unzipped General Transit Feed Specification files from www.transperth.wa.gov.au (free of
charge there; see references/ATTRIBUTION.md for the terms) and build/streets/network.pkl.
Each bus trip becomes a list of links to drive, stops along them and times. Trains and ferries keep
their own lines. Usage: python streets/transit.py GTFS_DIR build/streets streets
"""

import heapq
import pickle
import sys
from collections import defaultdict
from datetime import date, timedelta
from pathlib import Path

import numpy as np
import pandas as pd
import shapely

sys.path.insert(0, str(Path(__file__).parent))
from osm import X0, X1, Z0, Z1, grid  # noqa: E402
from pack import text, write  # noqa: E402

BUS, TRAIN, FERRY = 0, 1, 2
PAINT = {"Red CAT": 0xC8102E, "Blue CAT": 0x0050A0, "Yellow CAT": 0xF2B700, "Green CAT": 0x4C9A2A, "Purple CAT": 0x6A2C91}


def seconds(col):
    h = col.str.split(":", expand=True).astype(int)
    return (h[0] * 3600 + h[1] * 60 + h[2]).to_numpy()


class Matcher:
    """Viterbi search over directed links, with road distance between samples as the transition cost."""

    def __init__(self, net):
        self.links = net["links"]
        self.ids = {l["id"]: i for i, l in enumerate(self.links)}
        self.lines = [shapely.LineString(l["p"]) for l in self.links]
        self.tree = shapely.STRtree(self.lines)
        self.out = defaultdict(dict)
        for c in net["connectors"]:
            a, b = self.ids[c["a"]], self.ids[c["b"]]
            d = float(np.hypot(*(np.subtract(c["p1"], c["p0"]))))
            self.out[a][b] = min(d, self.out[a].get(b, 1e9))
        self.near = {}

    def around(self, a, reach=260.0):
        """Shortest way from the end of link a to the start of others."""
        if a in self.near:
            return self.near[a]
        best, back, heap = {}, {}, [(0.0, a, None)]
        first = True
        while heap:
            d, k, p = heapq.heappop(heap)
            if not first and k in best:
                continue
            if not first:
                best[k], back[k] = d, p
                step = d + self.links[k]["len"]
            else:
                step = 0.0
            first = False
            if step > reach:
                continue
            for b, c in self.out[k].items():
                if b not in best:
                    heapq.heappush(heap, (step + c, b, k))
        self.near[a] = best, back
        return self.near[a]

    def candidates(self, p, heading):
        q = shapely.Point(p)
        out = []
        for i in self.tree.query(q.buffer(22)):
            l, line = self.links[i], self.lines[i]
            s = line.project(q)
            d = line.distance(q)
            if d > 22:
                continue
            a, b = line.interpolate(max(0, s - 2)), line.interpolate(min(line.length, s + 2))
            v = np.array([b.x - a.x, b.y - a.y])
            c = float(v @ heading / (np.hypot(*v) * np.hypot(*heading) + 1e-9))
            if c < .2:
                continue
            cost = (d / 7) ** 2 + 3 * (1 - c) + (1.2 if l["cls"] == "service" else 0) + (4 if l["cls"].startswith("motorway") else 0)
            out.append((cost, int(i), s))
        return sorted(out)[:7]

    def match(self, line):
        """Links along a shape, as runs. A run ends where the shape leaves the mapped streets."""
        n = max(2, int(line.length / 22))
        at = np.linspace(0, line.length, n)
        pts = shapely.get_coordinates(shapely.line_interpolate_point(line, at))
        runs, state, trail = [], None, []

        def close():
            if state and len(trail) > 2:
                k = min(state, key=lambda q: state[q][0])
                path = [k]
                for back in reversed(trail[1:]):
                    k = back[k]
                    path.append(k)
                runs.append(path[::-1])
        last = None
        for i, p in enumerate(pts):
            h = pts[min(n - 1, i + 1)] - pts[max(0, i - 1)]
            cand = self.candidates(p, h)
            new, back = {}, {}
            if state:
                step = float(np.hypot(*(p - last)))
                for cost, k, s in cand:
                    best = None
                    for (j, t), (total, _) in state.items():
                        if j == k and s >= t - 4:
                            d = max(0.0, s - t)
                        else:
                            r = self.around(j)[0].get(k)
                            if r is None:
                                continue
                            d = self.links[j]["len"] - t + r + s
                        c = total + cost + abs(d - step) / 9
                        if best is None or c < best[0]:
                            best = c, (j, t)
                    if best and abs(best[0]) < 1e8:
                        new[k, s] = (best[0], None)
                        back[k, s] = best[1]
            if not new:
                close()
                state, trail = {(k, s): (c, None) for c, k, s in cand}, []
                state = state or None
                if state:
                    trail = [{}]
            else:
                state = new
                trail.append(back)
            last = p
        close()
        out = []
        for path in runs:
            links = [path[0][0]]
            for (a, _), (b, _) in zip(path, path[1:]):
                if a == b:
                    continue
                if b in self.out[a]:
                    links.append(b)
                    continue
                _, prev = self.around(a)
                chain, k = [b], b
                while prev.get(k) is not None and prev[k] != a:
                    k = prev[k]
                    chain.append(k)
                links += chain[::-1]
            out.append((links, path[0][1], path[-1][1]))
        return out


def main(feed, build, out):
    routes = pd.read_csv(feed / "routes.txt", dtype=str).fillna("")
    trips = pd.read_csv(feed / "trips.txt", dtype=str).fillna("")
    stops = pd.read_csv(feed / "stops.txt", dtype=str, skipinitialspace=True).fillna("")
    kind = {r.route_id: {"3": BUS, "2": TRAIN, "4": FERRY}.get(r.route_type, BUS) for r in routes.itertuples()}
    shapes = pd.read_csv(feed / "shapes.txt", skipinitialspace=True)
    x, z = grid(shapes.shape_pt_lon.to_numpy(), shapes.shape_pt_lat.to_numpy())
    shapes = shapes.assign(x=x, z=z)
    inside = (x > X0) & (x < X1) & (z > Z0) & (z < Z1)
    keep = set(shapes.shape_id[inside].astype(str).unique())
    trips = trips[trips.shape_id.isin(keep)]
    print(len(trips), "trips on", len(keep), "shapes")
    region = shapely.box(X0 + 25, Z0 + 25, X1 - 25, Z1 - 25)
    lines = {str(k): shapely.LineString(g[["x", "z"]].to_numpy()) for k, g in shapes[shapes.shape_id.astype(str).isin(keep)].sort_values(["shape_id", "shape_pt_sequence"]).groupby("shape_id")}
    net = pickle.loads((build / "network.pkl").read_bytes())
    match = Matcher(net)
    times = []
    for part in pd.read_csv(feed / "stop_times.txt", dtype={"trip_id": str, "stop_id": str}, usecols=["trip_id", "arrival_time", "departure_time", "stop_id", "stop_sequence"], chunksize=400000):
        times.append(part[part.trip_id.isin(set(trips.trip_id))])
    times = pd.concat(times).sort_values(["trip_id", "stop_sequence"])
    times["a"], times["d"] = seconds(times.arrival_time), seconds(times.departure_time)
    place = {r.stop_id: grid(float(r.stop_lon), float(r.stop_lat)) for r in stops.itertuples()}
    called = {r.stop_id: r.stop_name for r in stops.itertuples()}
    by = {k: (g.stop_id.to_numpy(), g.a.to_numpy(), g.d.to_numpy()) for k, g in times.groupby("trip_id", sort=False)}
    rid = {r.route_id: r for r in routes.itertuples()}

    # One path per shape: runs of links with distances, or the line itself for trains and ferries.
    paths, path_of, legs, line_pts, line_rows, tie = [], {}, [], [], [], {}
    lost = []
    for sid, line in lines.items():
        used = trips[trips.shape_id == sid]
        if used.empty:
            continue
        mode = kind[used.route_id.iloc[0]]
        parts = [g for g in shapely.get_parts(line.intersection(region)) if g.geom_type == "LineString" and g.length > 60]
        parts.sort(key=lambda g: line.project(shapely.Point(g.coords[0])))
        for part in parts:
            start = line.project(shapely.Point(part.coords[0]))
            if mode == BUS:
                got = match.match(part)
                covered = 0.0
                for links, s0, s1 in got:
                    q = np.vstack([np.asarray(match.lines[k].coords) for k in links])
                    geom = shapely.LineString(q)
                    if geom.length < 90:
                        continue
                    a = line.project(shapely.Point(match.lines[links[0]].interpolate(s0)))
                    b = line.project(shapely.Point(match.lines[links[-1]].interpolate(s1)))
                    if b <= a:
                        continue
                    covered += b - a
                    row = (mode, len(legs), len(links), -1, -1)
                    path_of.setdefault(sid, []).append((len(paths), a, b, links, s0, s1))
                    paths.append(row)
                    legs += links
                lost.append(1 - covered / part.length)
            else:
                q = np.asarray(part.segmentize(20).coords)
                path_of.setdefault(sid, []).append((len(paths), start, start + part.length, None, 0, 0))
                paths.append((mode, 0, 0, len(line_pts), len(q)))
                line_pts += [tuple(p) for p in q]
    print(len(paths), "paths; share of bus kilometres off the network", round(float(np.mean(lost)), 3))

    def along(path, s):
        """Metres along a matched path for a distance s along its shape."""
        idx, a, b, links, s0, s1 = path
        return s - a

    # Stops on each path, and timed trips over them.
    profile, profiles, rows, stop_ids, stop_rows, heads, services = {}, [], [], {}, [], {}, {}
    patterns, pattern_of = [], {}
    for t in trips.itertuples():
        if t.trip_id not in by or t.shape_id not in path_of:
            continue
        ids, arr, dep = by[t.trip_id]
        line = lines[t.shape_id]
        key = t.shape_id, tuple(ids)
        if key not in tie:
            s, last = [], 0.0
            for k in ids:
                p = shapely.Point(place[k])
                # Stops come in order, so look a little way ahead of the last one.
                near = shapely.ops.substring(line, last, min(line.length, last + 9000)) if line.length > last + 1 else line
                d = last + near.project(p)
                s.append(d)
                last = max(last, d)
            tie[key] = np.array(s)
        s = tie[key]
        mode = kind[t.route_id]
        for path in path_of[t.shape_id]:
            idx, a, b, links, s0, s1 = path
            on = np.flatnonzero((s >= a - 15) & (s <= b + 15))
            ta = float(np.interp(a, s, dep)) if len(s) > 1 else float(dep[0])
            tb = float(np.interp(b, s, arr)) if len(s) > 1 else float(arr[0])
            if tb <= ta:
                continue
            pk = idx, tuple(ids[on])
            if pk not in pattern_of:
                pattern_of[pk] = len(patterns)
                first = len(stop_rows)
                for i in on:
                    k = stop_ids.setdefault(ids[i], len(stop_ids))
                    if links is not None:  # nearest point on the driven links
                        base, best = 0.0, None
                        p = shapely.Point(place[ids[i]])
                        want = s[i] - a
                        for j, lk in enumerate(links):
                            g = match.lines[lk]
                            u = g.project(p)
                            d = g.distance(p) + abs(base + u - s0 - want) * .02
                            if best is None or d < best[0]:
                                best = d, base + u
                            base += g.length
                        stop_rows.append((k, best[1]))
                    else:
                        stop_rows.append((k, float(np.clip(s[i] - a, 0, b - a))))
                patterns.append((idx, first, len(on)))
            offs = tuple(int(v - round(ta)) for i in on for v in (arr[i], dep[i]))
            f = offs, int(round(tb - ta))
            if f not in profile:
                profile[f] = len(profiles)
                profiles.append(f)
            head = t.trip_headsign or rid[t.route_id].route_long_name
            number = rid[t.route_id].route_short_name or rid[t.route_id].route_long_name
            rows.append((pattern_of[pk], profile[f], int(round(ta)), services.setdefault(t.service_id, len(services)), heads.setdefault((number, head), len(heads)), mode))
    # Which services run on which day.
    cal = pd.read_csv(feed / "calendar.txt", dtype=str)
    exc = pd.read_csv(feed / "calendar_dates.txt", dtype=str)
    day = lambda s: date(int(s[:4]), int(s[4:6]), int(s[6:]))
    begin, end = min(map(day, cal.start_date)), max(map(day, cal.end_date))
    days = (end - begin).days + 1
    runs = np.zeros((len(services), days), "u1")
    names = ["monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"]
    for r in cal.itertuples():
        if r.service_id in services:
            a, b = day(r.start_date), day(r.end_date)
            for i in range((b - a).days + 1):
                d = a + timedelta(i)
                if getattr(r, names[d.weekday()]) == "1":
                    runs[services[r.service_id], (d - begin).days] = 1
    for r in exc.itertuples():
        i = (day(r.date) - begin).days
        if r.service_id in services and 0 <= i < days:
            runs[services[r.service_id], i] = r.exception_type == "1"
    rows.sort(key=lambda r: r[2])
    ends = np.cumsum([0] + [len(p[0]) for p in profiles])
    num, numat = text([k[0] for k in heads])
    head, headat = text([k[1] for k in heads])
    stop, stopat = text([called[k] for k in stop_ids])
    size = write(out / "timetable.gz", dict(
        begin=np.array([begin.year, begin.month, begin.day, days], "i4"), path=np.array(paths, "i4"), leg=np.array(legs, "i4"),
        line=np.array(line_pts or [(0, 0)], "f4"), pattern=np.array(patterns, "i4"), stop=np.array(stop_rows, "f4"),
        profile=np.array([v for p in profiles for v in p[0]] or [0], "i4"), profat=ends.astype("i4"), span=np.array([p[1] for p in profiles], "i4"),
        trip=np.array(rows, "i4"), runs=runs, number=num, numberat=numat, head=head, headat=headat, stopname=stop, stopnameat=stopat,
        stopplace=np.array([place[k] for k in stop_ids], "f4"),
        paint=np.array([PAINT.get(k[0], PAINT.get(k[1], 0)) for k in heads], "i4")))
    print(len(rows), "timed runs", len(patterns), "patterns", len(profiles), "profiles", len(stop_ids), "stops", days, "days", size)


if __name__ == "__main__":
    import shapely.ops  # noqa: F401
    main(*map(Path, sys.argv[1:4]))
