import argparse
import re
import shutil
import sys
import zipfile
from pathlib import Path


def read_xml(path: Path) -> str:
    try:
        with zipfile.ZipFile(path) as archive:
            return archive.read("word/document.xml").decode("utf-8")
    except (FileNotFoundError, KeyError, UnicodeDecodeError, zipfile.BadZipFile) as exc:
        raise ValueError(f"cannot read a valid DOCX document: {exc}") from exc


def write_xml(src: Path, dst: Path, xml: str) -> None:
    shutil.copy2(src, dst)
    try:
        with zipfile.ZipFile(dst, "r") as source:
            items = {name: source.read(name) for name in source.namelist()}
        items["word/document.xml"] = xml.encode("utf-8")
        with zipfile.ZipFile(dst, "w", compression=zipfile.ZIP_DEFLATED) as output:
            for name, data in items.items():
                output.writestr(name, data)
    except (OSError, zipfile.BadZipFile) as exc:
        raise ValueError(f"cannot write test DOCX: {exc}") from exc


def is_blank(row_inner: str) -> bool:
    return not re.search(r"<w:t[^>]*>\s*[^\s<][^<]*</w:t>", row_inner)


def is_lone_score(row_inner: str) -> bool:
    return bool(re.match(r"^[\s\S]*?<w:t[^>]*>\s*\d{1,3}\s*</w:t>[\s\S]*?$", row_inner.strip()))


def remove_blank_before_reviewer(xml: str) -> str:
    pattern = re.compile(r"(<w:tr>([\s\S]*?)</w:tr>)(\s*<w:tr>[\s\S]*?<w:t[^>]*>\s*批阅人)")
    while True:
        match = pattern.search(xml)
        if not match or not is_blank(match.group(2)):
            return xml
        xml = xml[: match.start(1)] + xml[match.end(1) :]


def remove_misplaced_score(xml: str) -> str:
    pattern = re.compile(r"(实验[（(]践[）)]成绩[\s\S]*?</w:tr>\s*)(<w:tr>[\s\S]*?</w:tr>)")
    match = pattern.search(xml)
    if not match:
        return xml
    inner = re.search(r"<w:tr[^>]*>([\s\S]*?)</w:tr>", match.group(2))
    if inner and is_lone_score(inner.group(1)):
        return xml[: match.start(2)] + xml[match.end(2) :]
    return xml


def write_score(xml: str, score: int) -> str:
    pattern = re.compile(
        r"(实验[（(]践[）)]成绩</w:t></w:r>[\s\S]*?</w:tc>\s*<w:tc>[\s\S]*?<w:p(?:[^>]*)>)([\s\S]*?)(</w:p>)"
    )
    match = pattern.search(xml)
    if not match:
        raise ValueError("score cell was not found in this DOCX")
    run = f"<w:r><w:t>{score}</w:t></w:r>"
    xml = xml[: match.start(2)] + run + xml[match.end(2) :]
    return remove_blank_before_reviewer(remove_misplaced_score(xml))


def table_tail(xml: str):
    for table in re.findall(r"<w:tbl>([\s\S]*?)</w:tbl>", xml):
        if "成绩" not in table:
            continue
        rows = re.findall(r"<w:tr[^>]*>([\s\S]*?)</w:tr>", table)
        return [
            ["".join(re.findall(r"<w:t[^>]*>([^<]*)</w:t>", cell)).strip()[:30]
             for cell in re.findall(r"<w:tc[\s>]([\s\S]*?)</w:tc>", row)]
            for row in rows[-5:]
        ]
    return []


def main() -> int:
    parser = argparse.ArgumentParser(description="Safely exercise the DOCX score-cell cleanup logic.")
    parser.add_argument("input", type=Path, help="input DOCX; it is never modified")
    parser.add_argument("--output", type=Path, help="output DOCX path (default: input sibling with _test_blank_fix)")
    args = parser.parse_args()
    source = args.input.expanduser().resolve()
    if not source.is_file():
        parser.error(f"input DOCX does not exist: {source}")
    if source.suffix.lower() != ".docx":
        parser.error("input must be a .docx file")
    output = args.output.expanduser().resolve() if args.output else source.with_name(source.stem + "_test_blank_fix.docx")
    if output == source:
        parser.error("output must differ from input")
    try:
        updated = write_score(read_xml(source), 80)
        write_xml(source, output, updated)
        rows = table_tail(read_xml(output))
    except ValueError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2
    if not rows:
        print("ERROR: score table was not found after writing", file=sys.stderr)
        return 2
    if any(not row for row in rows[:-1]):
        print("ERROR: a blank row remains before the table tail", file=sys.stderr)
        return 2
    print(f"OK: wrote isolated test output: {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())