import re
import shutil
import zipfile
from pathlib import Path

SRC = Path(
    r"c:\Users\Lenovo\OneDrive\Desktop\第二次课设的实验数据\12李佳欣-实验报告一-线性表的基本运算在单链表中的实现.docx"
)


def read_xml(path):
    with zipfile.ZipFile(path) as z:
        return z.read("word/document.xml").decode("utf-8")


def write_xml(src, dst, xml):
    shutil.copy(src, dst)
    with zipfile.ZipFile(dst, "r") as zin:
        items = {n: zin.read(n) for n in zin.namelist()}
    items["word/document.xml"] = xml.encode("utf-8")
    with zipfile.ZipFile(dst, "w") as zout:
        for n, d in items.items():
            zout.writestr(n, d)


def is_blank(row_inner):
    return not re.search(r"<w:t[^>]*>\s*[^\s<][^<]*</w:t>", row_inner)


def is_lone_score(row_inner):
    return bool(re.match(r"^[\s\S]*?<w:t[^>]*>\s*\d{1,3}\s*</w:t>[\s\S]*?$", row_inner.strip()))


def remove_blank_before_reviewer(xml):
    pat = re.compile(r"(<w:tr>([\s\S]*?)</w:tr>)(\s*<w:tr>[\s\S]*?<w:t[^>]*>\s*批阅人)")
    while True:
        m = pat.search(xml)
        if not m or not is_blank(m.group(2)):
            break
        xml = xml[: m.start(1)] + xml[m.end(1) :]
    return xml


def remove_misplaced_score(xml):
    pat = re.compile(r"(实验[（(]践[）)]成绩[\s\S]*?</w:tr>\s*)(<w:tr>[\s\S]*?</w:tr>)")
    m = pat.search(xml)
    if not m:
        return xml
    inner = re.search(r"<w:tr[^>]*>([\s\S]*?)</w:tr>", m.group(2))
    if inner and is_lone_score(inner.group(1)):
        xml = xml[: m.start(2)] + xml[m.end(2) :]
    return xml


def write_score(xml, score):
    pat = re.compile(
        r"(实验[（(]践[）)]成绩</w:t></w:r>[\s\S]*?</w:tc>\s*<w:tc>[\s\S]*?<w:p(?:[^>]*)>)([\s\S]*?)(</w:p>)"
    )
    m = pat.search(xml)
    run = f"<w:r><w:t>{score}</w:t></w:r>"
    xml = xml[: m.start(2)] + run + xml[m.end(2) :]
    xml = remove_misplaced_score(xml)
    return remove_blank_before_reviewer(xml)


def table_tail(xml):
    for tbl in re.findall(r"<w:tbl>([\s\S]*?)</w:tbl>", xml):
        if "成绩" not in tbl:
            continue
        rows = re.findall(r"<w:tr[^>]*>([\s\S]*?)</w:tr>", tbl)
        out = []
        for row in rows[-5:]:
            cells = re.findall(r"<w:tc[\s>]([\s\S]*?)</w:tc>", row)
            texts = ["".join(re.findall(r"<w:t[^>]*>([^<]*)</w:t>", c)).strip()[:30] for c in cells]
            out.append(texts)
        return out


xml = read_xml(SRC)
xml2 = write_score(xml, 80)
out = Path(r"d:\SCJ design02-1\_test_blank_fix.docx")
write_xml(SRC, out, xml2)
rows = table_tail(read_xml(out))
print("Rows after cleanup:")
for i, r in enumerate(rows):
    print(f"  {r}")
assert not any(r == [""] or r == [] for r in rows if rows.index(r) < len(rows) - 1), "blank row remains"
print("OK")
