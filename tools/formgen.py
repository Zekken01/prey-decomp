#!/usr/bin/env python3
"""Variant generator for pvar.py: small rewrites that keep the meaning but renumber the
compiler's temporaries. FORMFN names the function (start of its definition line).

    FORMFN='void R_AddModelSurfaces(' tools/pvar.py engine renderer/tr_light.cpp <symbol> tools/formgen.py 12

FORMFN may list several functions separated by '|', for helpers that are inlined into the target.
FORMPAIRS=n also tries pairs, keeping at most n variants in all (default 0: single rewrites only).
FORMRAND=n adds n random combinations of 2 to 6 rewrites (FORMSEED picks another set). Useful when
only a loop counter's form differs: ivopts then has two equally good counters and takes the one with
the lower SSA version, which depends on every name the function has freed before that point.
FORMSKIP='name,name' leaves rewrites out, such as those that do not compile on their own.

Rewrites:
  merge     if ( a ) { X } if ( b ) { X }   ->  if ( a || b ) { X }     (X = continue/return/break)
  split     the reverse
  nest      if ( a && b ) { ... }           ->  if ( a ) { if ( b ) { ... } }      (no else)
  unnest    the reverse
  declset   T x = expr;                     ->  T x; x = expr;
  setdecl   the reverse
  hoist     the declaration moved to the top of the function, the assignment left in place
  tmp       x = ( a + b ) * c;              ->  __typeof__( a + b ) formTmp = a + b; x = formTmp * c;
  arg       f( a->b(), c );                 ->  __typeof__( a->b() ) formArg = a->b(); f( formArg, c );
  cond      if ( a->b() ) {                 ->  __typeof__( a->b() ) formCond = a->b(); if ( formCond ) {
  fold      T x = expr; with one use of x   ->  the use replaced by ( expr )
  acc       T x = a + b;                    ->  T x = a; x += b;
  vec       the same as tmp for a vector whose length is taken
  set       x = idVec3( a, b, c );         <->  x.Set( a, b, c );
  compound  a = a + b;                     <->  a += b;
  tern      x = c ? a : b;                 <->  if ( c ) { x = a; } else { x = b; }

A match is still the only proof that a rewrite is right: read the result before keeping it.
"""
import itertools
import os
import random
import re

TYPES = r"(?:const\s+)?(?:unsigned\s+)?(?:struct\s+)?[A-Za-z_]\w*(?:<[^;=]*>)?(?:\s+const)?"
KEYWORDS = {"return", "else", "delete", "goto", "case", "typedef", "using", "new", "throw", "static", "extern"}


def cond_of(s, i):
    """s[i] is '('; returns the index just past the matching ')'."""
    d = 0
    q = None
    while i < len(s):
        c = s[i]
        if q:
            if c == "\\":
                i += 1
            elif c == q:
                q = None
        elif c in "\"'":
            q = c
        elif c == "(":
            d += 1
        elif c == ")":
            d -= 1
            if d == 0:
                return i + 1
        i += 1
    return -1


def block_end(s, i):
    """s[i] is '{'; returns the index just past the matching '}'."""
    d = 0
    q = None
    while i < len(s):
        c = s[i]
        if q:
            if c == "\\":
                i += 1
            elif c == q:
                q = None
        elif c in "\"'":
            q = c
        elif s.startswith("//", i):
            i = s.find("\n", i)
            continue
        elif c == "{":
            d += 1
        elif c == "}":
            d -= 1
            if d == 0:
                return i + 1
        i += 1
    return -1


def split_top(c, op):
    parts, d, st, i = [], 0, 0, 0
    while i < len(c):
        if c[i] in "([":
            d += 1
        elif c[i] in ")]":
            d -= 1
        elif d == 0 and c.startswith(op, i):
            parts.append(c[st:i].strip())
            i += len(op)
            st = i
            continue
        i += 1
    parts.append(c[st:].strip())
    return parts


def wrap(c, op):
    other = "||" if op == "&&" else "&&"
    return "( %s )" % c if len(split_top(c, other)) > 1 or "?" in c else c


def ifs(b):
    """(start, condition, body start '{', end) of every braced if"""
    for m in re.finditer(r"\bif\s*\(", b):
        e = cond_of(b, m.end() - 1)
        if e < 0:
            continue
        n = re.match(r"[ \t]*\{", b[e:])
        if not n:
            continue
        o = e + n.end() - 1
        yield m.start(), b[m.end():e - 1].strip(), o, block_end(b, o)


def rewrites(b):
    """yields (name, start, end, replacement) on one function's text"""
    L = list(ifs(b))
    for k, (s, c, o, e) in enumerate(L):
        body = b[o:e]
        pre = b[:s].rstrip()
        elseif = pre.endswith("else")
        haselse = re.match(r"\s*else\b", b[e:])
        stmt = body[1:-1].strip()
        jump = re.fullmatch(r"(?:continue|break|return[^;]*);", stmt)
        ln = b.count("\n", 0, s)
        if jump and not elseif and not haselse:
            for s2, c2, o2, e2 in L:
                if b[e:s2].strip() == "" and s2 >= e and b[o2 + 1:e2 - 1].strip() == stmt and not re.match(r"\s*else\b", b[e2:]):
                    yield "merge%d" % ln, s, e2, "if ( %s || %s ) %s" % (wrap(c, "||"), wrap(c2, "||"), body)
            p = split_top(c, "||")
            for i in range(1, len(p)):
                yield "split%d.%d" % (ln, i), s, e, "if ( %s ) %s\nif ( %s ) %s" % (" || ".join(p[:i]), body, " || ".join(p[i:]), body)
        if not haselse:
            p = split_top(c, "&&")
            for i in range(1, len(p)):
                yield "nest%d.%d" % (ln, i), s, e, "if ( %s ) {\nif ( %s ) %s\n}" % (" && ".join(p[:i]), " && ".join(p[i:]), body)
            for s2, c2, o2, e2 in L:
                if s2 > o and e2 < e and b[o + 1:s2].strip() == "" and b[e2:e - 1].strip() == "":
                    yield "unnest%d" % ln, s, e, "if ( %s && %s ) %s" % (wrap(c, "&&"), wrap(c2, "&&"), b[o2:e2])
        # if ( c ) { x = a; } else { x = b; }
        m = re.match(r"\s*else\s*\{", b[e:])
        if m and not elseif:
            o3 = e + m.end() - 1
            e3 = block_end(b, o3)
            a1 = re.fullmatch(r"([\w.>\[\]-]+) = ([^;=]+);", stmt)
            a2 = re.fullmatch(r"([\w.>\[\]-]+) = ([^;=]+);", b[o3 + 1:e3 - 1].strip())
            if a1 and a2 and a1[1] == a2[1]:
                yield "tern%d" % ln, s, e3, "%s = ( %s ) ? %s : %s;" % (a1[1], c, a1[2], a2[2])
    for m in re.finditer(r"(?m)^([ \t]*)(" + TYPES + r")([ \t]+[*&]?|[ \t]*[*][ \t]*)(\w+)[ \t]*=[ \t]*([^;{}]+);[ \t]*$", b):
        ty, ptr, name, ex = m[2], m[3], m[4], m[5]
        if ty.split()[0] in KEYWORDS or "&" in ptr or len(split_top(ex, ",")) > 1:
            continue
        if re.match(r"const\b", ty) and "*" not in ptr:
            continue
        ln = b.count("\n", 0, m.start())
        yield "declset%d.%s" % (ln, name), m.start(), m.end(), "%s%s%s%s;\n%s%s = %s;" % (m[1], ty, ptr, name, m[1], name, ex)
        yield "hoist%d.%s" % (ln, name), m.start(), m.end(), "%s%s = %s;" % (m[1], name, ex), "\n\t%s%s%s;" % (ty, ptr, name)
        c = re.fullmatch(r"(.+?) \? (.+) : (.+)", ex)
        if c and "?" not in c[2] + c[3]:
            yield "if%d.%s" % (ln, name), m.start(), m.end(), "%s%s%s%s;\nif ( %s ) {\n%s = %s;\n} else {\n%s = %s;\n}" % (m[1], ty, ptr, name, c[1], name, c[2], name, c[3])
        # T x = a op b;  ->  T x = a; x op= b;
        for op in ("+", "-", "*", "/"):
            p = split_top(ex, " %s " % op)
            if len(p) > 1 and op in "+-" and all(len(split_top(q, " - " if op == "+" else " + ")) == 1 for q in p):
                a = (" %s " % op).join(p[:-1])
                yield "acc%d.%s" % (ln, name), m.start(), m.end(), "%s%s%s%s = %s;\n%s%s %s= %s;" % (m[1], ty, ptr, name, a, m[1], name, op, p[-1])
            elif len(p) == 2 and op in "*/" and all(len(split_top(q, " + ")) == 1 and len(split_top(q, " - ")) == 1 for q in p):
                yield "acc%d.%s%s" % (ln, name, op), m.start(), m.end(), "%s%s%s%s = %s;\n%s%s %s= %s;" % (m[1], ty, ptr, name, p[0], m[1], name, op, p[1])
    # a declaration without a value whose variable is first set further down: join them
    for m in re.finditer(r"(?m)^([ \t]*)(" + TYPES + r")([ \t]+[*]?|[ \t]*[*][ \t]*)(\w+);[ \t]*(?://[^\n]*)?$", b):
        if m[2].split()[0] in KEYWORDS:
            continue
        ln = b.count("\n", 0, m.start())
        a = re.compile(r"(?m)^([ \t]*)" + m[4] + r"[ \t]*=[ \t]*").search(b, m.end())
        u = re.compile(r"\b" + m[4] + r"\b").search(b, m.end())
        mid = b[m.end():a.start()] if a else ""
        if a and u and a.start() <= u.start() < a.end() and mid.count("{") == mid.count("}") and not re.match(r"[^{]*\}", mid):
            yield "setdecl%d.%s" % (ln, m[4]), m.start(), a.end(), b[m.end():a.start()] + "%s%s%s%s = " % (a[1], m[2], m[3], m[4])
    for m in re.finditer(r"(?m)^([ \t]*)([\w.>\[\]-]+) = \2 ([-+*/|&]) ([^;]+);", b):
        yield "comp%d" % b.count("\n", 0, m.start()), m.start(), m.end(), "%s%s %s= %s;" % (m[1], m[2], m[3], m[4])
    for m in re.finditer(r"(?m)^([ \t]*)([\w.>\[\]-]+) ([-+*/|&])= ([^;]+);", b):
        ex = m[4] if re.fullmatch(r"[\w.>\[\]()-]+", m[4]) else "( %s )" % m[4]
        yield "expand%d" % b.count("\n", 0, m.start()), m.start(), m.end(), "%s%s = %s %s %s;" % (m[1], m[2], m[2], m[3], ex)
    for m in re.finditer(r"(?m)^([ \t]*)([\w.>\[\]-]+) = idVec3\( ([^;]+) \);", b):
        yield "set%d" % b.count("\n", 0, m.start()), m.start(), m.end(), "%s%s.Set( %s );" % (m[1], m[2], m[3])
    for m in re.finditer(r"(?m)^([ \t]*)([\w.>\[\]-]+)\.Set\( ([^;]+) \);", b):
        if len(split_top(m[3], ",")) == 3:
            yield "unset%d" % b.count("\n", 0, m.start()), m.start(), m.end(), "%s%s = idVec3( %s );" % (m[1], m[2], m[3])
    # any parenthesised sub-expression of a plain assignment, given its own local
    for m in re.finditer(r"(?m)^([ \t]*)((?:%s[ \t]+)?[\w.>\[\]-]+) ([-+*/]?)= ([^;{}\n]+);[ \t]*$" % TYPES, b):
        if m[2].split()[0] in KEYWORDS or " ? " in m[4] or "&&" in m[4] or "||" in m[4]:
            continue
        ln = b.count("\n", 0, m.start())
        for k, q in enumerate(re.finditer(r"\(", m[4])):
            e = cond_of(m[4], q.start())
            inner = m[4][q.start() + 1:e - 1].strip()
            cast = re.fullmatch(r"(?:unsigned )?[A-Za-z_]\w*(?: \*)?", inner)
            if e < 0 or not inner or cast or not re.search(r" [-+*/] ", inner) or len(split_top(inner, ",")) > 1:
                continue
            call = re.search(r"\w$", m[4][:q.start()])
            new = m[4][:q.start()] + ("( formTmp )" if call else "formTmp") + m[4][e:]
            t = "formTmp%d_%d" % (ln, k)
            yield "tmp%d.%d" % (ln, k), m.start(), m.end(), "%s__typeof__( %s ) %s = %s;\n%s%s %s= %s;" % (
                m[1], inner, t, inner, m[1], m[2], m[3], new.replace("formTmp", t))
    # arguments of a call statement, and calls tested by an if
    for m in re.finditer(r"(?m)^([ \t]*)((?:[\w.>\[\]-]+ [-+*/]?= )?[\w.>\[\]:-]+)\( ([^;{}\n]+) \);[ \t]*$", b):
        if m[2].split()[0] in KEYWORDS or cond_of(m[0], m.end(2) - m.start()) != len(m[0].rstrip()) - 1:
            continue
        a = split_top(m[3], ",")
        ln = b.count("\n", 0, m.start())
        for k, x in enumerate(a):
            if not re.search(r"[(.\[]|->| [-+*/] ", x) or x[0] in "\"'&" or re.search(r"\?|&&|\|\||_\(|^(CFSTR|va)\b|^-?[\d.]+f?$", x):
                continue
            t = "formArg%d_%d" % (ln, k)
            yield "arg%d.%d" % (ln, k), m.start(), m.end(), "%s__typeof__( %s ) %s = %s;\n%s%s( %s );" % (
                m[1], x, t, x, m[1], m[2], ", ".join(a[:k] + [t] + a[k + 1:]))
    for s0, c, o, e in L:
        if b[:s0].rstrip().endswith("else") or "(" not in c or "&&" in c or "||" in c:
            continue
        ln = b.count("\n", 0, s0)
        n = "!" if c.startswith("!") else ""
        yield "cond%d" % ln, s0, o, "__typeof__( %s ) formCond%d = %s;\nif ( %sformCond%d ) " % (c[len(n):], ln, c[len(n):], n, ln)
    for m in re.finditer(r"(?m)^[ \t]*(" + TYPES + r")(?:[ \t]+[*]?|[ \t]*[*][ \t]*)(\w+)[ \t]*=[ \t]*([^;{}]+);[ \t]*\n", b):
        if m[1].split()[0] in KEYWORDS:
            continue
        u = [x for x in re.finditer(r"(?<![\w.>])" + m[2] + r"\b", b) if x.start() >= m.end()]
        if len(u) == 1 and not re.match(r"\s*(?:[-+*/|&]?=[^=]|\+\+|--)", b[u[0].end():]) and not re.search(r"(?:&|\+\+|--)$", b[:u[0].start()]):
            yield "fold%d.%s" % (b.count("\n", 0, m.start()), m[2]), m.start(), u[0].end(), b[m.end():u[0].start()] + "( %s )" % m[3]
    # a parenthesised sub-expression with operators, given its own idVec3 or float
    for m in re.finditer(r"(?m)^([ \t]*)[^\n;]*?(\( [^()\n]*(?:\([^()\n]*\)[^()\n]*)* \))\.(Length\w*|Normalize\w*)\(\)", b):
        if re.match(r"\s*(?:if|while|for|else|return)\b", b[m.start():m.end()]):
            continue
        ln = b.count("\n", 0, m.start())
        line = b[m.start():m.end()]
        rel = m.start(2) - m.start()
        new = line[:rel] + "formTmp" + line[rel + len(m[2]):]
        yield "vec%d" % ln, m.start(), m.end(), "%sidVec3 formTmp = %s;\n%s" % (m[1], m[2][1:-1].strip(), new)
        yield "vecset%d" % ln, m.start(), m.end(), "%sidVec3 formTmp;\n%sformTmp = %s;\n%s" % (m[1], m[1], m[2][1:-1].strip(), new)


def apply(t, edits):
    """edits: (start, end, replacement); None if two of them overlap"""
    edits = sorted(edits)
    out, at = [], 0
    for s, e, r in edits:
        if s < at:
            return None
        out += [t[at:s], r]
        at = e
    return "".join(out) + t[at:]


def V(t):
    spans = []
    for f in os.environ["FORMFN"].split("|"):
        assert t.count(f) == 1, "%d definitions of %r" % (t.count(f), f)
        h = t.index(f)
        o = t.index("{", h)
        spans.append((o, block_end(t, o)))
    R = []
    for k, (a, z) in enumerate(spans):
        for n, s, e, r, *top in rewrites(t[a:z]):
            ed = [(a + s, a + e, r)] + [(a + 1, a + 1, x) for x in top]
            R.append(("%s%s" % (n, "" if len(spans) == 1 else "@%d" % k), ed))
    skip = set(os.environ.get("FORMSKIP", "").split(","))
    R = [r for r in R if r[0] not in skip]
    out = [(n, apply(t, ed)) for n, ed in R]
    cap = int(os.environ.get("FORMPAIRS", "0"))
    for (n1, e1), (n2, e2) in itertools.combinations(R, 2):
        if len(out) >= cap:
            break
        x = apply(t, e1 + e2)
        if x is not None:
            out.append((n1 + "+" + n2, x))
    rnd = random.Random(int(os.environ.get("FORMSEED", "1")))
    want = int(os.environ.get("FORMRAND", "0"))
    seen = set()
    for _ in range(want * 20 if len(R) > 2 else 0):
        if len(seen) >= want:
            break
        p = sorted(rnd.sample(range(len(R)), min(len(R), rnd.randint(2, 6))))
        if tuple(p) in seen:
            continue
        x = apply(t, [q for i in p for q in R[i][1]])
        if x is not None:
            seen.add(tuple(p))
            out.append(("+".join(R[i][0] for i in p), x))
    return out
