#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Convert the project user guide Markdown to a minimal .docx (stdlib only)."""

from __future__ import annotations

import re
import sys
import zipfile
from pathlib import Path
from xml.sax.saxutils import escape

CONTENT_TYPES = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
  <Default Extension="xml" ContentType="application/xml"/>
  <Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>
</Types>"""

RELS = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>
</Relationships>"""

DOC_RELS = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"/>"""


def paragraph(text: str, style: str | None = None) -> str:
    text = escape(text)
    ppr = ""
    if style:
        ppr = f'<w:pPr><w:pStyle w:val="{style}"/></w:pPr>'
    return (
        f"<w:p>{ppr}<w:r><w:rPr>"
        f'<w:rFonts w:ascii="宋体" w:hAnsi="宋体" w:eastAsia="宋体"/>'
        f'<w:sz w:val="24"/></w:rPr>'
        f"<w:t xml:space=\"preserve\">{text}</w:t></w:r></w:p>"
    )


def table_from_md(lines: list[str]) -> str:
    rows = []
    for line in lines:
        if not line.strip().startswith("|"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if all(set(c) <= set("-: ") for c in cells):
            continue
        tcs = "".join(
            f"<w:tc><w:p><w:r><w:t>{escape(c)}</w:t></w:r></w:p></w:tc>" for c in cells
        )
        rows.append(f"<w:tr>{tcs}</w:tr>")
    if not rows:
        return ""
    return (
        "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr>"
        + "".join(rows)
        + "</w:tbl>"
    )


def md_to_body(md: str) -> str:
    parts: list[str] = []
    lines = md.splitlines()
    i = 0
    table_buf: list[str] = []

    def flush_table() -> None:
        nonlocal table_buf
        if table_buf:
            tbl = table_from_md(table_buf)
            if tbl:
                parts.append(tbl)
            table_buf = []

    while i < len(lines):
        line = lines[i]
        stripped = line.strip()

        if stripped.startswith("|"):
            table_buf.append(line)
            i += 1
            continue
        flush_table()

        if stripped == "---":
            i += 1
            continue

        if stripped.startswith("#"):
            level = len(stripped) - len(stripped.lstrip("#"))
            title = stripped[level:].strip()
            style = {1: "Heading1", 2: "Heading2", 3: "Heading3"}.get(level, "Heading3")
            parts.append(paragraph(title, style))
            i += 1
            continue

        if stripped.startswith("- ") or stripped.startswith("* "):
            parts.append(paragraph("• " + stripped[2:].strip()))
            i += 1
            continue

        m = re.match(r"^\d+\.\s+(.*)", stripped)
        if m:
            parts.append(paragraph(stripped))
            i += 1
            continue

        if stripped.startswith("```"):
            i += 1
            code_lines = []
            while i < len(lines) and not lines[i].strip().startswith("```"):
                code_lines.append(lines[i])
                i += 1
            if i < len(lines):
                i += 1
            for cl in code_lines:
                parts.append(paragraph(cl.rstrip()))
            continue

        if not stripped:
            i += 1
            continue

        parts.append(paragraph(stripped))
        i += 1

    flush_table()
    return "".join(parts)


def build_document_xml(body: str) -> str:
    return (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        '<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">'
        f"<w:body>{body}<w:sectPr/></w:body></w:document>"
    )


def convert(md_path: Path, docx_path: Path) -> None:
    md = md_path.read_text(encoding="utf-8")
    body = md_to_body(md)
    document_xml = build_document_xml(body)

    docx_path.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(docx_path, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("[Content_Types].xml", CONTENT_TYPES)
        zf.writestr("_rels/.rels", RELS)
        zf.writestr("word/_rels/document.xml.rels", DOC_RELS)
        zf.writestr("word/document.xml", document_xml.encode("utf-8"))


def main() -> int:
    script_dir = Path(__file__).resolve().parent
    md_path = script_dir / "实验报告评语生成工具-使用说明.md"
    docx_path = script_dir / "实验报告评语生成工具-使用说明.docx"
    if len(sys.argv) >= 3:
        md_path = Path(sys.argv[1])
        docx_path = Path(sys.argv[2])
    elif len(sys.argv) == 2:
        md_path = Path(sys.argv[1])

    if not md_path.is_file():
        print(f"找不到 Markdown 文件: {md_path}", file=sys.stderr)
        return 1

    convert(md_path, docx_path)
    print(f"已生成: {docx_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
