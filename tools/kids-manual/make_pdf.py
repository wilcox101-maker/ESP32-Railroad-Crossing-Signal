"""Turn docs/kids-manual.md into docs/kids-manual.pdf (Letter, print-ready).

Needs Python with the `markdown` package (pip install markdown) and Microsoft Edge (Windows).
Run from anywhere:  python tools/kids-manual/make_pdf.py
"""
import pathlib
import re
import subprocess
import markdown

ROOT = pathlib.Path(__file__).resolve().parents[2]
SRC = ROOT / "docs" / "kids-manual.md"
HTML = ROOT / "docs" / "kids-manual.print.html"   # temporary, deleted after printing
PDF = ROOT / "docs" / "kids-manual.pdf"
EDGE = r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"

CSS = """
@page { size: Letter; margin: 0.55in 0.6in; }
body { font-family: "Segoe UI", Arial, sans-serif; font-size: 13pt; line-height: 1.45; color: #2b1d10; }
h1 { background: #b3261e; color: #fff; padding: 14px 18px; border-radius: 12px; font-size: 24pt;
     text-align: center; margin: 0 0 14px; }
h2 { color: #b3261e; font-size: 20pt; border-bottom: 4px dashed #c9a77c; padding-bottom: 4px;
     margin-top: 22px; break-after: avoid; }
h2.part { break-before: page; margin-top: 0; }
thead:not(:has(th:not(:empty))) { display: none; }
h3 { color: #1f4d7a; font-size: 15.5pt; margin: 18px 0 6px; break-after: avoid; }
table { border-collapse: collapse; width: 100%; margin: 6px 0 12px; break-inside: avoid; }
th { background: #fff1c9; }
th, td { border: 2px solid #e3d3b8; padding: 5px 9px; vertical-align: top; }
img { max-width: 100%; display: block; margin: 8px auto; break-inside: avoid; }
img[alt="A train is coming"], img[alt="Wave at the caboose"] { display: inline-block; width: 48%; margin: 4px 0.5%; }
blockquote { background: #fbeceb; border-left: 8px solid #b3261e; margin: 10px 0; padding: 8px 14px;
             border-radius: 8px; }
hr { display: none; }
em { color: #6b5845; }
li { margin: 3px 0; }
"""

def main():
    text = SRC.read_text(encoding="utf-8")
    # The full-length phone page screenshot is too tall to read on paper; the two phone
    # pictures under "Pick a train!" show the same page.
    text = re.sub(r"You'll see this page:\s*!\[The phone page\]\([^)]*\)\s*", "", text)
    body = markdown.markdown(text, extensions=["tables"])
    body = re.sub(r"<h2>(?=[^<]*Part \d)", '<h2 class="part">', body)   # each part starts a page
    HTML.write_text(f'<!DOCTYPE html><html><head><meta charset="utf-8"><title>Engineer\'s Handbook</title>'
                    f"<style>{CSS}</style></head><body>{body}</body></html>", encoding="utf-8")
    try:
        subprocess.run([EDGE, "--headless=new", "--disable-gpu", "--no-pdf-header-footer",
                        f"--print-to-pdf={PDF}", HTML.as_uri()], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120)
    finally:
        HTML.unlink(missing_ok=True)
    print(f"wrote {PDF} ({PDF.stat().st_size // 1024} KB)")

if __name__ == "__main__":
    main()
