#!/usr/bin/env python3
"""Writes src/i18n/en.json from every qsTr()/tr() text in src/, the way the
catalog test reads them: each text as itself, a counted one as its English
one/other forms (keeping forms already written)."""
import json, pathlib, re, sys

root = pathlib.Path(__file__).resolve().parent.parent
src = root / "src"

def literal(code, i):
    quote = code[i]; i += 1; out = []
    while i < len(code) and code[i] != quote:
        if code[i] == "\\" and i + 1 < len(code):
            i += 1; e = code[i]
            if e == "u": out.append(chr(int(code[i+1:i+5], 16))); i += 4
            elif e == "x": out.append(chr(int(code[i+1:i+3], 16))); i += 2
            else: out.append({"n": "\n", "t": "\t"}.get(e, e))
        else:
            out.append(code[i])
        i += 1
    return "".join(out), i + 1

def scan(code):
    found = {}; i = 0; n = len(code)
    while i < n:
        c = code[i]
        if code.startswith("//", i):
            j = code.find("\n", i); i = n if j < 0 else j
        elif code.startswith("/*", i):
            j = code.find("*/", i + 2); i = n if j < 0 else j + 2
        elif c in "\"'":
            _, i = literal(code, i)
        elif c.isalpha() or c == "_":
            s = i
            while i < n and (code[i].isalnum() or code[i] == "_"): i += 1
            word = code[s:i]
            while i < n and code[i].isspace(): i += 1
            if word not in ("qsTr", "tr") or i >= n or code[i] != "(":
                continue
            i += 1
            while i < n and code[i].isspace(): i += 1
            if i >= n or code[i] not in "\"'":
                print("not a literal:", code[s:s+40], file=sys.stderr); continue
            text = ""
            while True:
                t, i = literal(code, i); text += t
                while i < n and code[i].isspace(): i += 1
                if i >= n or code[i] != '"': break
            depth = commas = 0
            while i < n:
                d = code[i]
                if d in "\"'":
                    _, i = literal(code, i); continue
                if d in "([{": depth += 1
                elif d in ")]}":
                    if depth == 0: break
                    depth -= 1
                elif d == "," and depth == 0: commas += 1
                i += 1
            found[text] = found.get(text, False) or commas >= 2
        else:
            i += 1
    return found

used = {}
for f in sorted(list(src.glob("*.qml")) + list(src.glob("*.js")) + list(src.glob("*.cpp")) + list(src.glob("*.h"))):
    for k, v in scan(f.read_text()).items():
        used[k] = used.get(k, False) or v

path = src / "i18n" / "en.json"
old = json.loads(path.read_text()) if path.exists() else {}
out = {}
for key in sorted(used):
    if used[key]:
        forms = old.get(key) if isinstance(old.get(key), dict) else None
        if not forms:
            one = re.sub(r"%Ln (\w+?)s\b", r"%Ln \1", key, count=1)
            forms = {"one": one, "other": key}
        out[key] = {"one": forms["one"], "other": key}
    else:
        out[key] = key
path.write_text(json.dumps(out, ensure_ascii=False, indent=2) + "\n")
print(f"{len(out)} strings")
