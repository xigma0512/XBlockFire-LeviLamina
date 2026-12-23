"""量測 src/ 的 include 依賴：各資料夾之間的引用數，以及互相依賴的循環（強連通元件）。

用法：python scripts/include_graph.py [src 目錄] [-v]
一個單元 = 同名的 .h 與 .cpp。-v 會列出循環內的檔案，以及 core、combat、player 對 ui 的引用。
core、combat、player 引用了 ui，或資料夾之間出現循環時，結束碼為 1。
"""

import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

INCLUDE = re.compile(r'^\s*#include\s+"(xbf/[^"]+)"', re.M)
# 這些資料夾不可以引用 ui/
RULE_LAYERS = {"core", "combat", "player"}


def unit(path):
    return path.rsplit(".", 1)[0]


def folder(name):
    """xbf/game/core/c4/C4Manager -> core；game/ 以外的 -> api、xray 等。"""
    parts = name.split("/")
    if len(parts) > 3 and parts[1] == "game":
        return parts[2]
    return parts[1] if len(parts) > 2 else "(root)"


def load(root):
    graph = defaultdict(set)
    for file in sorted([*root.rglob("*.h"), *root.rglob("*.cpp")]):
        name = unit(file.relative_to(root).as_posix())
        graph[name]
        for target in INCLUDE.findall(file.read_text(encoding="utf-8")):
            if unit(target) != name:
                graph[name].add(unit(target))
    return graph


def components(graph):
    """Tarjan 的強連通元件演算法，只回傳兩個以上節點的元件。"""
    index, low, stack, found = {}, {}, [], []
    sys.setrecursionlimit(10000)

    def visit(node):
        index[node] = low[node] = len(index)
        stack.append(node)
        for other in sorted(graph.get(node, ())):
            if other not in index:
                visit(other)
                low[node] = min(low[node], low[other])
            elif other in stack:
                low[node] = min(low[node], index[other])
        if low[node] == index[node]:
            group = stack[stack.index(node):]
            del stack[stack.index(node):]
            if len(group) > 1:
                found.append(sorted(group))

    for node in sorted(graph):
        if node not in index:
            visit(node)
    return sorted(found, key=len, reverse=True)


def main():
    args = [a for a in sys.argv[1:] if a != "-v"]
    verbose = "-v" in sys.argv
    root = Path(args[0]) if args else Path(__file__).resolve().parent.parent / "src"
    graph = load(root)

    print(f"單元：{len(graph)}")
    cycles = components(graph)
    print(f"檔案循環：{len(cycles)} 個，大小 {[len(c) for c in cycles]}")
    for cycle in cycles:
        print("  " + "、".join(f"{k} {v}" for k, v in Counter(map(folder, cycle)).most_common()))
        if verbose:
            print("".join(f"    {name}\n" for name in cycle), end="")

    edges = Counter()
    for name, targets in graph.items():
        for target in targets:
            if folder(name) != folder(target):
                edges[folder(name), folder(target)] += 1
    folders = defaultdict(set)
    for a, b in edges:
        folders[a].add(b)
    print("資料夾之間的引用：")
    for a in sorted(folders):
        print(f"  {a} -> " + "、".join(f"{b} {edges[a, b]}" for b in sorted(folders[a])))
    folder_cycles = components(folders)
    print("資料夾循環：" + ("；".join("、".join(c) for c in folder_cycles) or "無"))

    bad = [(a, b) for a in sorted(graph) for b in sorted(graph[a]) if folder(a) in RULE_LAYERS and folder(b) == "ui"]
    print(f"core、combat、player 引用 ui：{len(bad)}")
    if verbose:
        print("".join(f"  {a} -> {b}\n" for a, b in bad), end="")
    return 1 if bad or folder_cycles else 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main())
