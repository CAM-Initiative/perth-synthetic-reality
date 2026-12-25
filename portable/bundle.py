"""Pack the WebGL demo, data and notices into one offline HTML file."""

import base64
import html
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE.parent / "build" / "release" / "perth-demo.html"


def read(name):
    return (HERE / name).read_text(encoding="utf-8")


def bundle():
    page = read("index.html")
    # Put every module that viewer.js imports in front of it. One of these modules can
    # import only from the others.
    imports = re.compile(r'^import\s*\{[^}]*\}\s*from\s*"\./([\w.-]+)";\n', re.M)
    code = read("viewer.js")
    # Resolve dependencies once in dependency order, including navigation data.
    modules, visiting, sources = set(), set(), []
    def visit(name):
        if name in modules:
            return
        if name in visiting:
            raise ValueError("Circular viewer module import")
        visiting.add(name)
        source = read(name)
        for dependency in imports.findall(source):
            visit(dependency)
        visiting.remove(name)
        modules.add(name)
        sources.append(imports.sub("", source))
    for name in imports.findall(code):
        visit(name)
    code = imports.sub("", code)
    shaders = "\n".join(sources)
    if "shaders.js" not in modules or re.search(r"^import\b", shaders + code, re.M):
        raise ValueError("Check the viewer module imports before bundling")
    for name, mime in [
        ("city.gz", "application/octet-stream"),
        ("sky.jpg", "image/jpeg"),
        ("ground.jpg", "image/jpeg"),
        ("drive.gz", "application/octet-stream"),
        ("minimap.jpg", "image/jpeg"),
        ("pilot-images/aon.jpg", "image/jpeg"),
        ("pilot-images/quay.jpg", "image/jpeg"),
    ]:
        key = f'"{name}"'
        if code.count(key) != 1:
            raise ValueError(f"Expected one asset reference to {name}")
        encoded = base64.b64encode((HERE / name).read_bytes()).decode("ascii")
        code = code.replace(key, f'"data:{mime};base64,{encoded}"')
    notices = "\n\n".join(
        [
            read("credits.txt"),
            read("pilot-images/README.md"),
            "Source and geographic data: https://github.com/elcronos/perth-synthetic-reality",
            read("../LICENSE"),
            read("CDLA-Permissive-2.0.txt"),
        ]
    )
    page = page.replace(
        '<a href="credits.txt" target="_blank" rel="noopener">Data credits</a>',
        '<a id="notices" href="#credits">Data credits</a>',
    )
    dialog = f"""
    <dialog id="credits" style="width:min(88vw,650px);max-height:78vh;background:#132437;color:white;border:0;border-radius:12px">
      <form method="dialog"><button style="color:white;background:#385069">Close</button></form>
      <pre style="white-space:pre-wrap;overflow-wrap:anywhere">{html.escape(notices)}</pre>
    </dialog>
    <script type="module">
    document.getElementById('notices').addEventListener('click', event => {{
        event.preventDefault();
        document.getElementById('credits').showModal();
    }});
    {shaders}
    {code}
    </script>"""
    tag = '<script type="module" src="viewer.js"></script>'
    if page.count(tag) != 1 or 'id="notices"' not in page:
        raise ValueError("Check the module and credits markup before bundling")
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(page.replace(tag, dialog), encoding="utf-8")
    print(OUT.name, OUT.stat().st_size, "bytes")


if __name__ == "__main__":
    bundle()
