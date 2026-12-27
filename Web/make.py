# Builds the browser page into the folder given: python3 Web/make.py out kfitz.wasm
# Settings and patches are read from Source/Params.h and colors from Source/Editor.cpp, so the page always matches the plugin.
import base64, json, pathlib, re, shutil, sys
root = pathlib.Path(__file__).resolve().parent.parent
out = pathlib.Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)
src = (root / 'Source/Params.h').read_text(); eng = (root / 'Source/Engine.h').read_text()
strings = lambda s: re.findall(r'"([^"]*)"', s)
lists = {n: strings(b) for n, b in re.findall(r'const StringArray (\w+) \{([^}]*)\}', src)}
# the four operators are declared in a loop; write them out
loop = re.search(r'for \(const auto\* n : \{[^}]*\}\)\n    \{\n(.*?)\n    \}\n', src, re.S)
ops = ''.join(re.sub(r'\("(\w)" \+ i\)\.toRawUTF8\(\)', rf'"\g<1>{i}"', re.sub(r'\(op \+ "(\w+)"\)\.toRawUTF8\(\)', rf'"Op {i} \1"', loop[1])).replace('first ? 99.0f : 0.0f', '99' if i == 1 else '0').replace('first ? 100.0f : 0.0f', '100' if i == 1 else '0') + '\n' for i in range(1, 5))
params = {}
for m in re.finditer(r'num \("(\w+)", "([^"]+)", ([-\d.]+)f?, ([-\d.]+)f?, ([-\d.]+)f?, (\w+), (\w+)\)|pick \("(\w+)", "([^"]+)", (\{[^}]*\}|\w+), (\d)\)|ParameterID \{ "(hit|comp)", 1 \}, "([^"]+)"', src[:loop.start()] + ops + src[loop.end():]):
    g = m.groups()
    if g[0]: params[g[0]] = dict(n=g[1], lo=float(g[2]), hi=float(g[3]), d=float(g[4]), c=g[5], u=g[6].removesuffix('Text'))
    elif g[7]: params[g[7]] = dict(n=g[8], o=strings(g[9]) if g[9][0] == '{' else lists[g[9]], d=int(g[10]))
    else: params[g[11]] = dict(n=g[12], d=0)
words = {w.strip(): i for body in re.findall(r'^enum \{([^}]*)\};', eng, re.M) for i, w in enumerate(body.split(','))}
ratios = [float(x) for x in lists['ratio']]
number = lambda k, v: ratios.index(v) if re.fullmatch(r'r\d', k) else v
patches = [dict(n=n, v={k: number(k, words[v] if v in words else float(v.rstrip('f'))) for k, v in re.findall(r'\{"(\w+)",([^}]+)\}', body)})
           for n, body in re.findall(r'^\s+\{ "([^"]+)",\s*\{ (.*) \} \},$', src, re.M)]
themes = [dict(n=n, c=['#' + c for c in re.findall(r'C\(0x(\w{6})\)', body)]) for n, body in re.findall(r'^\s+\{ "([^"]+)",\s+(C\(0x.*)$', (root / 'Source/Editor.cpp').read_text(), re.M)]
algs = [dict(f=[int(x) for x in f.split(',')], o=int(o)) for f, o in re.findall(r'\{ \{ ([\d, ]+) \}, (\d+) \}', eng[eng.index('algs[8]'):eng.index('algs[8]') + 400])]
linked = set(re.findall(r'\bf \("(\w+)"', eng)) | {a + b for a in 'rwldh' for b in '1234'}
assert len(patches) == 24 and len(themes) == 4 and len(algs) == 8 and set(params) == linked and all(set(p['v']) <= set(params) for p in patches), (len(patches), len(themes), len(algs), set(params) ^ linked)
data = dict(params=params, patches=patches, themes=themes, algs=algs, keep=strings(re.search(r'kept\[\] \{([^}]*)\}', src)[1]), wasm=base64.b64encode(pathlib.Path(sys.argv[2]).read_bytes()).decode())
(out / 'engine.js').write_text('const KFITZ=' + json.dumps(data) + ';\n')
shutil.copy(root / 'Web/page.html', out / 'index.html')
