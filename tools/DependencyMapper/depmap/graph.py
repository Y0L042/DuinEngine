from collections import defaultdict
from dataclasses import dataclass, field
from pathlib import Path

from .scanner import Resolver, extract_includes, read_text
from .vcxproj import Project


@dataclass
class Node:
    id: str
    kind: str
    lines: int = 0
    tu: bool = False
    pch: bool = False
    expanded: bool = False


@dataclass
class Graph:
    project: Project
    root: Path
    nodes: dict[str, Node] = field(default_factory=dict)
    edges: dict[str, list[tuple[str, int, str]]] = field(default_factory=dict)
    units: list[str] = field(default_factory=list)
    closure: dict[str, set[str]] = field(default_factory=dict)
    cycles: list[list[str]] = field(default_factory=list)


def _node_id(path: Path, root: Path) -> str:
    try:
        return path.relative_to(root).as_posix()
    except ValueError:
        return path.as_posix()


def _count_lines(text: str) -> int:
    if not text:
        return 0
    return text.count("\n") + (0 if text.endswith("\n") else 1)


def build_graph(project: Project, root: Path, expand_external: bool = False) -> Graph:
    resolver = Resolver(project.include_dirs, project.source_root)
    g = Graph(project, root)
    paths: dict[str, Path] = {}

    def add(path: Path | None, kind: str, spelling: str) -> str:
        nid = _node_id(path, root) if path else f"<{spelling}>"
        if nid not in g.nodes:
            g.nodes[nid] = Node(nid, kind)
            if path:
                paths[nid] = path
        return nid

    stack = []
    for tu in project.units:
        nid = add(tu.path, "project", tu.path.name)
        node = g.nodes[nid]
        node.tu = True
        node.pch = tu.uses_pch
        g.units.append(nid)
        stack.append(nid)

    while stack:
        nid = stack.pop()
        node = g.nodes[nid]
        if node.expanded:
            continue
        node.expanded = True
        path = paths[nid]
        text = read_text(path)
        node.lines = _count_lines(text)
        out = []
        for inc in extract_includes(text):
            r = resolver.resolve(inc, path)
            cid = add(r.path, r.kind, r.spelling)
            out.append((cid, r.line, r.spelling))
            child = g.nodes[cid]
            if child.expanded or r.path is None:
                continue
            if r.kind == "project" or expand_external:
                stack.append(cid)
            elif not child.lines:
                child.lines = _count_lines(read_text(r.path))
        g.edges[nid] = out

    for tu in g.units:
        seen: set[str] = set()
        work = [tu]
        while work:
            cur = work.pop()
            for cid, _, _ in g.edges.get(cur, ()):
                if cid not in seen:
                    seen.add(cid)
                    work.append(cid)
        seen.discard(tu)
        g.closure[tu] = seen

    g.cycles = _find_cycles(g)
    return g


def _find_cycles(g: Graph) -> list[list[str]]:
    index: dict[str, int] = {}
    low: dict[str, int] = {}
    on_stack: set[str] = set()
    stack: list[str] = []
    result: list[list[str]] = []
    counter = 0

    def succ(n: str) -> list[str]:
        return [c for c, _, _ in g.edges.get(n, ()) if g.nodes[c].kind == "project"]

    for start in g.edges:
        if start in index:
            continue
        index[start] = low[start] = counter
        counter += 1
        stack.append(start)
        on_stack.add(start)
        work = [(start, iter(succ(start)))]
        while work:
            v, it = work[-1]
            advanced = False
            for w in it:
                if w not in index:
                    index[w] = low[w] = counter
                    counter += 1
                    stack.append(w)
                    on_stack.add(w)
                    work.append((w, iter(succ(w))))
                    advanced = True
                    break
                if w in on_stack:
                    low[v] = min(low[v], index[w])
            if advanced:
                continue
            work.pop()
            if work:
                parent = work[-1][0]
                low[parent] = min(low[parent], low[v])
            if low[v] == index[v]:
                comp = []
                while True:
                    w = stack.pop()
                    on_stack.discard(w)
                    comp.append(w)
                    if w == v:
                        break
                if len(comp) > 1 or v in succ(v):
                    result.append(sorted(comp))
    return result


def _short(display: str, root: Path) -> str:
    p = Path(display)
    try:
        return p.relative_to(root).as_posix()
    except ValueError:
        pass
    parts = p.parts
    lower = [x.lower() for x in parts]
    if "include" in lower:
        i = len(lower) - 1 - lower[::-1].index("include")
        return "/".join(parts[i + 1:])
    return p.as_posix()


def _attach_trace(g: Graph, trace, idx: dict[str, int], data: dict) -> None:
    from .buildtrace import norm

    by_path: dict[str, list[int]] = defaultdict(list)
    by_spelling: dict[str, list[int]] = defaultdict(list)
    for nid, n in g.nodes.items():
        if n.kind == "unresolved":
            by_spelling[nid[1:-1].replace("\\", "/").lower()].append(idx[nid])
        else:
            by_path[norm(str(g.root / nid))].append(idx[nid])

    def match(key: str) -> list[int]:
        hit = by_path.get(key)
        if hit:
            return hit
        parts = key.replace("\\", "/").split("/")
        for k in (3, 2, 1):
            hit = by_spelling.get("/".join(parts[-k:]))
            if hit:
                return hit
        return []

    nodes = data["nodes"]
    for key, f in trace.files.items():
        for i in match(key):
            nodes[i]["t"] = [f["incl"], f["excl"], len(f["tus"])]
    unit_by_node = {u["n"]: u for u in data["units"]}
    matched_tus = 0
    per_unit = {}
    for key, t in trace.tus.items():
        hits = [i for i in match(key) if i in unit_by_node]
        if not hits:
            continue
        matched_tus += 1
        u = unit_by_node[hits[0]]
        u["t"] = [t["fe"], t["be"], t["wall"], t.get("parse", 0)]
        rows = []
        for fk, (incl, excl) in trace.file_tu.get(key, {}).items():
            for i in match(fk):
                rows.append([i, incl, excl])
        per_unit[hits[0]] = rows
    unmatched = [(k, f) for k, f in trace.files.items() if not match(k)]
    unmatched.sort(key=lambda kv: -kv[1]["incl"])
    data["trace"] = {
        "file": trace.path.name,
        "compiler": trace.compiler,
        "wall": trace.wall_ms,
        "timelines": trace.timelines,
        "invocations": trace.invocations,
        "link": trace.link_ms,
        "fe": sum(t["fe"] for t in trace.tus.values()),
        "be": sum(t["be"] for t in trace.tus.values()),
        "tus": len(trace.tus),
        "matched": matched_tus,
        "files": len(trace.files),
        "unmatched": [[_short(trace.display[k], g.root), f["incl"], f["excl"], len(f["tus"])] for k, f in unmatched[:60]],
        "per_unit": per_unit,
    }


def to_json(g: Graph, trace=None) -> dict:
    ids = list(g.nodes)
    idx = {nid: i for i, nid in enumerate(ids)}
    reverse: dict[str, list[int]] = defaultdict(list)
    for t, members in g.closure.items():
        for m in members:
            reverse[m].append(idx[t])
    nodes = []
    for nid in ids:
        n = g.nodes[nid]
        nodes.append({
            "id": nid,
            "k": n.kind,
            "l": n.lines,
            "tu": n.tu,
            "pch": n.pch,
            "x": n.expanded,
            "r": reverse.get(nid, []),
        })
    edges = {idx[k]: [[idx[c], line, sp] for c, line, sp in v] for k, v in g.edges.items()}
    units = []
    for t in g.units:
        members = g.closure[t]
        units.append({
            "n": idx[t],
            "c": len(members),
            "l": sum(g.nodes[m].lines for m in members) + g.nodes[t].lines,
        })
    data = {
        "project": g.project.name,
        "config": g.project.config,
        "pch": g.project.pch_header,
        "nodes": nodes,
        "edges": edges,
        "units": units,
        "cycles": [[idx[c] for c in cyc] for cyc in g.cycles],
    }
    if trace is not None:
        _attach_trace(g, trace, idx, data)
    return data
