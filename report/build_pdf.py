#!/usr/bin/env python3
"""build_pdf.py - report.md -> report.html -> report.pdf (headless Chrome print).

Usage: python3 report/build_pdf.py
Needs: python3-markdown (pip install markdown) and google-chrome or chromium.
(pandoc works too: pandoc report.md -o report.pdf; this script avoids needing LaTeX.)
"""
import os, re, shutil, subprocess, sys
import markdown

HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, "report.md"), encoding="utf-8").read()
src = re.sub(r"\A---\n.*?\n---\n", "", src, flags=re.S)                       # drop YAML front matter
src = re.sub(r"\)\{width=(\d+)%\}", r'){: style="width:\1%"}', src)          # pandoc image width -> attr_list

body = markdown.markdown(src, extensions=["tables", "fenced_code", "attr_list", "md_in_html", "sane_lists"])
css = """
@page { size: A4; margin: 18mm 16mm; }
body { font-family: 'DejaVu Sans', Arial, sans-serif; font-size: 10.5pt; line-height: 1.45; color: #1d1d1d; }
h1 { font-size: 22pt; color: #12407a; } h2 { font-size: 15pt; color: #12407a; border-bottom: 1px solid #c8d3e0;
     padding-bottom: 3px; margin-top: 26px; page-break-after: avoid; }
h3 { font-size: 12pt; color: #1d1d1d; margin-top: 18px; page-break-after: avoid; }
table { border-collapse: collapse; margin: 8px 0 12px; font-size: 9pt; page-break-inside: avoid; }
th, td { border: 1px solid #c9c9c9; padding: 3px 6px; vertical-align: top; } th { background: #eef2f7; }
code { font-family: 'DejaVu Sans Mono', monospace; font-size: 8.8pt; background: #f3f3f3; padding: 0 2px; }
pre { background: #f6f7f9; border: 1px solid #dfe3e8; padding: 8px 10px; font-size: 8.6pt; line-height: 1.35;
      page-break-inside: avoid; white-space: pre; overflow: hidden; }
pre code { background: none; padding: 0; }
img { display: inline-block; margin: 4px 0; page-break-inside: avoid; }
.formula { text-align: center; font-size: 11.5pt; margin: 10px 0; }
.titlepage { text-align: center; padding-top: 140px; } .titlepage h1 { font-size: 30pt; }
.titlepage h2 { border: none; font-size: 15pt; color: #444; } .titlepage p { font-size: 12pt; margin: 14px 0; }
.pagebreak { page-break-after: always; }
hr { border: none; border-top: 1px solid #dde3ea; margin: 18px 0; }
"""
html = f"<!doctype html><html><head><meta charset='utf-8'><title>Smart Racing Championship - Report</title>" \
       f"<style>{css}</style></head><body>{body}</body></html>"
html_path = os.path.join(HERE, "report.html")
open(html_path, "w", encoding="utf-8").write(html)

browser = shutil.which("google-chrome") or shutil.which("chromium") or shutil.which("chromium-browser")
if not browser:
    sys.exit("report.html written; no Chrome/Chromium found - open it in a browser and print to PDF.")
pdf_path = os.path.join(HERE, "report.pdf")
subprocess.run([browser, "--headless", "--disable-gpu", "--no-sandbox", "--no-pdf-header-footer",
                f"--print-to-pdf={pdf_path}", "file://" + html_path], check=True,
               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
print("wrote", pdf_path)
