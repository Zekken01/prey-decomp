"""Replay GCC 4.0's cgraph_postorder from a CG_ORDER trace.

Reads the CGN lines (every call-graph node in cgraph_nodes order, with its
callers newest first) that the tracing cc1plus prints with CG_ORDER set
(toolchain/08-cg-order-trace.sh), and computes the emission order the way
cgraph_expand_all_functions does: reverse postorder, output nodes only.
With --why NAME it prints the chain of nodes through which NAME was placed.

Usage: python tools/cgsim.py <file.err> [--why NAME ...]
"""
import sys


def load(path):
    nodes, order = {}, []
    for line in open(path, encoding="latin1"):
        if not line.startswith("CGN "):
            continue
        p = line.split()
        uid, out, name = int(p[1]), int(p[2]), p[3]
        nodes[uid] = (out, name, [int(x) for x in p[5:]])
        order.append(uid)
    return nodes, order


def postorder(nodes, order):
    aux, placed, via = {}, [], {}
    LAST = object()
    for start in order:
        if start in aux:
            continue
        callers = nodes[start][2]
        aux[start] = [0, callers]
        stack, n2 = [], start
        while n2 is not None:
            moved = False
            while aux[n2] is not LAST:
                i, cl = aux[n2]
                if i >= len(cl):
                    aux[n2] = LAST
                    break
                aux[n2] = [i + 1, cl] if i + 1 < len(cl) else LAST
                c = cl[i]
                if c not in aux:
                    aux[c] = [0, nodes[c][2]] if nodes[c][2] else LAST
                    via[c] = n2
                    stack.append(n2)
                    n2 = c
                    moved = True
                    break
            if moved:
                continue
            if aux[n2] is LAST:
                placed.append(n2)
                n2 = stack.pop() if stack else None
    return placed, via


def emission(nodes, order):
    placed, via = postorder(nodes, order)
    return [u for u in reversed(placed) if nodes[u][0]], via


def main(argv):
    if len(argv) < 2:
        sys.exit(__doc__)
    nodes, order = load(argv[1])
    emit, via = emission(nodes, order)
    if "--why" in argv:
        for name in argv[argv.index("--why") + 1:]:
            u = [k for k, v in nodes.items() if v[1] == name]
            for k in u:
                chain = [k]
                while chain[-1] in via:
                    chain.append(via[chain[-1]])
                print(name, "placed via", " <- ".join("%d:%s" % (c, nodes[c][1][:40]) for c in chain[1:]) or "list order")
        return
    for u in emit:
        print(u, nodes[u][1])


if __name__ == "__main__":
    main(sys.argv)
