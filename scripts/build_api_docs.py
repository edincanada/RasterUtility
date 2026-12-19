# Copyright 2026 Ed Arvelaez
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

"""Render the controlled API Markdown sources as self-contained offline HTML (no dependencies)."""
import argparse
import html
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]


def inline(text):
    text = html.escape(text)
    text = re.sub(r"`([^`]+)`", r"<code>\1</code>", text)
    text = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", text)
    def link(match):
        target = match[2]
        if target in ("API.md", "DISTRIBUTION.md"):
            target = target[:-3] + ".html"
        return f'<a href="{target}">{match[1]}</a>'
    return re.sub(r"\[([^\]]+)\]\(([^)]+)\)", link, text)


def render(source):
    header = ""
    if source.startswith("<!--\nCopyright "):
        comment, source = source.split("-->\n\n", 1)
        header = comment + "-->\n\n"
    blocks, contents = [], []
    paragraph, code = [], []
    in_code = in_list = in_table = False
    def flush():
        if paragraph:
            blocks.append("<p>" + inline(" ".join(paragraph)) + "</p>")
            paragraph.clear()
    for line in source.splitlines() + [""]:
        if line.startswith("```"):
            flush()
            if in_code:
                blocks.append("<pre><code>" + html.escape("\n".join(code)) + "</code></pre>")
                code.clear()
            in_code = not in_code
            continue
        if in_code:
            code.append(line)
            continue
        if not line.startswith("- ") and in_list:
            blocks.append("</ul>"); in_list = False
        if not line.startswith("|") and in_table:
            blocks.append("</tbody></table></div>"); in_table = False
        if not line:
            flush()
        elif line.startswith("#"):
            flush()
            level = len(line) - len(line.lstrip("#"))
            title = line[level:].strip()
            anchor = re.sub(r"[^a-z0-9]+", "-", title.lower()).strip("-")
            blocks.append(f'<h{level} id="{anchor}">{inline(title)}</h{level}>')
            if level == 2: contents.append(f'<li><a href="#{anchor}">{inline(title)}</a></li>')
        elif line.startswith("- "):
            flush()
            if not in_list: blocks.append("<ul>"); in_list = True
            blocks.append("<li>" + inline(line[2:]) + "</li>")
        elif line.startswith("|"):
            flush()
            cells = [c.strip() for c in line.strip("|").split("|")]
            if all(re.fullmatch(r"[-: ]+", c) for c in cells): continue
            first = not in_table
            if first: blocks.append('<div class="table"><table><tbody>'); in_table = True
            tag = "th" if first else "td"
            blocks.append("<tr>" + "".join(f"<{tag}>{inline(c)}</{tag}>" for c in cells) + "</tr>")
        else:
            paragraph.append(line)
    if in_code: raise ValueError("Unclosed code fence")
    style = 'body{font:16px/1.6 system-ui;margin:0;color:#1f2937;background:#fff}nav{padding:24px;background:#f3f4f6}main{max-width:980px;margin:auto;padding:32px}h2{margin-top:2em;border-bottom:1px solid #ddd}a{color:#0759a7}pre{overflow:auto;padding:18px;background:#f3f4f6;border-radius:6px}code{font-family:ui-monospace,monospace;font-size:.9em}table{border-collapse:collapse;width:100%}td,th{border:1px solid #ddd;padding:9px;text-align:left}.table{overflow:auto}nav ul{columns:2}h1,h2,h3{line-height:1.3}'
    return header + '<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>RasterUtility documentation</title><style>' + style + '</style></head><body><nav><a href="API.html">API reference</a> · <a href="DISTRIBUTION.html">Binary distribution</a><ul>' + "".join(contents) + '</ul></nav><main>' + "\n".join(blocks) + '</main></body></html>\n'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Fail if checked-in HTML needs regeneration.")
    args = parser.parse_args()
    for name in ("API", "DISTRIBUTION"):
        path = ROOT / "docs" / (name + ".html")
        output = render(path.with_suffix(".md").read_text(encoding="utf-8"))
        if args.check:
            if not path.exists() or path.read_text(encoding="utf-8") != output:
                raise SystemExit(f"Stale documentation: {path}")
        else:
            path.write_text(output, encoding="utf-8", newline="\n")
    print("API and distribution HTML documentation " + ("verified." if args.check else "generated."))


if __name__ == "__main__":
    main()
