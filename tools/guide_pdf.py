#!/usr/bin/env python3
"""guide_pdf.py [Windows | Linux]: MMBasic_for_Windows_Guide.pdf (or Linux) from the .md, by Python's markdown and Edge without a window."""
import markdown, os, subprocess, sys, tempfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace("\\", "/"); W = (sys.argv[1:] + ["Windows"])[0]; N = R + "/MMBasic_for_%s_Guide" % W
CSS = """@page { size: A4; margin: 17mm 16mm 18mm 16mm } body { font: 10.5pt/1.45 'Segoe UI', sans-serif; color: #1c1c1c }
h1 { font-size: 27pt; margin: 0 0 2pt; color: #14406b } h2 { font-size: 16.5pt; margin: 22pt 0 6pt; color: #14406b; border-bottom: 1px solid #b9c8d8; padding-bottom: 3pt }
h3 { font-size: 12.5pt; margin: 15pt 0 4pt; color: #14406b } h2, h3 { break-after: avoid } p, li { orphans: 3; widows: 3 } a { color: #0b5aa8; text-decoration: none }
code { font: 9.3pt Consolas, monospace; background: #f1f3f6; padding: 0 2pt } pre { background: #f1f3f6; border-left: 3px solid #8fa9c4; padding: 7pt 9pt; break-inside: avoid } pre code { padding: 0; font-size: 8.8pt }
table { border-collapse: collapse; width: 100%; margin: 7pt 0 11pt } td, th { border: 1px solid #c9d2dc; padding: 3.5pt 6pt; vertical-align: top; text-align: left } th { background: #e8eef5 } thead tr:not(:has(th:not(:empty))) { display: none }
tr { break-inside: avoid } img { display: block; width: 62%; margin: 10pt auto; border: 1px solid #888; break-inside: avoid }"""
h = markdown.markdown(open(N + ".md", encoding="utf-8").read(), extensions=["tables", "fenced_code", "toc"])
t = os.path.join(R, "~print_%s.html" % W); open(t, "w", encoding="utf-8").write("<!DOCTYPE html><html lang=en><meta charset=utf-8><title>MMBasic for %s</title><style>%s</style>%s" % (W, CSS, h))      # (beside the .md, for its pictures; with a <base> the links inside lead to this file, not to a page)
E = next(p for p in (os.environ.get(v, "") + "/Microsoft/Edge/Application/msedge.exe" for v in ("ProgramFiles(x86)", "ProgramFiles")) if os.path.exists(p))
with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as d:
    subprocess.run([E, "--headless=new", "--disable-gpu", "--user-data-dir=" + d, "--no-pdf-header-footer", "--print-to-pdf=" + N + ".pdf", "file:///" + t.replace("\\", "/")], check=True, timeout=60, capture_output=True)
os.remove(t); print(N + ".pdf", os.path.getsize(N + ".pdf"), "bytes")
