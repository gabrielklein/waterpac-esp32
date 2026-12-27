"""Precompress the static ESP32 pages without including live data or tokens."""
from datetime import date
import gzip
import hashlib
import re
from pathlib import Path


def version(data):
    return hashlib.sha256(data).hexdigest()[:16]


def assets(root):
    web = root / "web"
    pages = dict(re.findall(r'constexpr char (\w+)\[\] = R"HTML\((.*?)\)HTML";',
                            (web / "pages.h").read_text(encoding="utf8"), re.S))
    lang = (web / "language.h").read_text(encoding="utf8")
    js = lang.split('R"JS(', 1)[1].split(')JS";', 1)[0].encode()
    result = {"language": js}
    for name in ("dashboard", "diagnosticsPage", "settingsPage", "controlsPage"):
        html = pages["pageHead"] + pages[name]
        assert html.count('src="/language.js"') == 1
        result[name] = html.replace('/language.js"', '/language.js?v=' + version(js) + '"').encode()
    return result


def generate(root, out):
    files = assets(root)
    lines = ['#pragma once', 'namespace packed {',
             f'constexpr char firmwareVersion[] = "{date.today():%Y.%m.%d}";',
             'struct Asset { const unsigned char *data; unsigned size; const char *etag; };',
             'constexpr char revision[] = "' + version(files['language']) + '";']
    for name, raw in files.items():
        data = gzip.compress(raw, compresslevel=9, mtime=0)
        assert gzip.decompress(data) == raw
        lines.append('constexpr unsigned char ' + name + 'Data[] = {')
        for i in range(0, len(data), 32):
            lines.append(','.join(map(str, data[i:i+32])) + ',')
        lines.append('};')
        lines.append('constexpr Asset %s = {%sData, sizeof(%sData), "\\"%s\\""};'
                     % (name, name, name, version(data)))
    lines.append('}')
    content = '\n'.join(lines) + '\n'
    out.parent.mkdir(parents=True, exist_ok=True)
    if not out.exists() or out.read_text() != content:
        out.write_text(content)


if "Import" in globals() or __name__ == "__main__":
    Import("env")
    build_dir = Path(env.subst("$BUILD_DIR")) / "generated"
    generate(Path(env.subst("$PROJECT_DIR")), build_dir / "packed_web.h")
    env.Append(CPPPATH=[str(build_dir)])
