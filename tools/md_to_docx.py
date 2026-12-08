"""把 docs/项目说明.md 转成 Word 文档（保留标题层级、表格、图片、代码块）。

用法： python tools/md_to_docx.py
输出： docs/项目说明.docx
"""
import os
import re

from docx import Document
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.shared import Cm, Pt, RGBColor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MD = os.path.join(ROOT, 'docs', '项目说明.md')
OUT = os.path.join(ROOT, 'docs', '项目说明.docx')


def strip_inline(text):
    text = re.sub(r'`([^`]*)`', r'\1', text)
    text = re.sub(r'\*\*([^*]+)\*\*', r'\1', text)
    text = re.sub(r'\*([^*]+)\*', r'\1', text)
    text = re.sub(r'\[([^\]]+)\]\([^)]+\)', r'\1', text)
    return text


def add_rich(par, text):
    """支持 **加粗** 与 `代码` 的最小解析。"""
    for chunk in re.split(r'(\*\*[^*]+\*\*|`[^`]+`)', text):
        if not chunk:
            continue
        if chunk.startswith('**') and chunk.endswith('**'):
            run = par.add_run(chunk[2:-2])
            run.bold = True
        elif chunk.startswith('`') and chunk.endswith('`'):
            run = par.add_run(chunk[1:-1])
            run.font.name = 'Consolas'
            run.font.size = Pt(9.5)
        else:
            par.add_run(chunk)


def main():
    with open(MD, encoding='utf-8') as f:
        lines = f.read().split('\n')

    doc = Document()
    style = doc.styles['Normal']
    style.font.name = '微软雅黑'
    style.font.size = Pt(10.5)
    style.paragraph_format.space_after = Pt(4)
    style.paragraph_format.line_spacing = 1.25

    i = 0
    in_code = False
    code_buf = []
    table_buf = []

    def flush_table():
        nonlocal table_buf
        if not table_buf:
            return
        rows = [r for r in table_buf if not re.match(r'^\|[\s:\-|]+\|$', r)]
        cells = [[strip_inline(c.strip()) for c in r.strip().strip('|').split('|')] for r in rows]
        cols = max(len(r) for r in cells)
        t = doc.add_table(rows=len(cells), cols=cols)
        t.style = 'Light Grid Accent 1'
        for r, row in enumerate(cells):
            for c in range(cols):
                cell = t.cell(r, c)
                cell.text = row[c] if c < len(row) else ''
                for p in cell.paragraphs:
                    p.paragraph_format.space_after = Pt(0)
                    for run in p.runs:
                        run.font.size = Pt(9)
                        if r == 0:
                            run.bold = True
        doc.add_paragraph()
        table_buf = []

    def flush_code():
        nonlocal code_buf
        if not code_buf:
            return
        par = doc.add_paragraph()
        par.paragraph_format.left_indent = Cm(0.5)
        par.paragraph_format.space_before = Pt(2)
        run = par.add_run('\n'.join(code_buf))
        run.font.name = 'Consolas'
        run.font.size = Pt(9)
        code_buf = []

    while i < len(lines):
        line = lines[i]

        if line.startswith('```'):
            if in_code:
                flush_code()
                in_code = False
            else:
                flush_table()
                in_code = True
            i += 1
            continue
        if in_code:
            code_buf.append(line)
            i += 1
            continue

        if line.startswith('|'):
            table_buf.append(line)
            i += 1
            continue
        flush_table()

        if not line.strip():
            i += 1
            continue

        if line.startswith('---'):
            doc.add_paragraph()
            i += 1
            continue

        m = re.match(r'^(#{1,4})\s+(.*)$', line)
        if m:
            level = len(m.group(1))
            text = strip_inline(m.group(2))
            if level == 1:
                h = doc.add_heading(text, level=0)
                h.alignment = WD_ALIGN_PARAGRAPH.CENTER
            else:
                doc.add_heading(text, level=level - 1)
            i += 1
            continue

        # 图片
        m = re.match(r'^!\[([^\]]*)\]\(([^)]+)\)', line)
        if m:
            alt, src = m.group(1), m.group(2)
            path = os.path.join(os.path.dirname(MD), src)
            if os.path.exists(path):
                doc.add_picture(path, width=Cm(16))
                doc.paragraphs[-1].alignment = WD_ALIGN_PARAGRAPH.CENTER
            i += 1
            # 紧跟的说明行
            if i < len(lines) and lines[i].startswith('>'):
                quote = []
                while i < len(lines) and lines[i].startswith('>'):
                    quote.append(strip_inline(lines[i].lstrip('> ').strip()))
                    i += 1
                p = doc.add_paragraph()
                p.alignment = WD_ALIGN_PARAGRAPH.CENTER
                run = p.add_run('\n'.join(quote))
                run.italic = True
                run.font.size = Pt(9)
                run.font.color.rgb = RGBColor(0x44, 0x44, 0x44)
            continue

        if line.startswith('> '):
            buf = []
            while i < len(lines) and lines[i].startswith('>'):
                buf.append(strip_inline(lines[i].lstrip('> ').strip()))
                i += 1
            p = doc.add_paragraph()
            p.paragraph_format.left_indent = Cm(0.6)
            run = p.add_run('\n'.join(buf))
            run.italic = True
            run.font.color.rgb = RGBColor(0x44, 0x44, 0x44)
            continue

        m = re.match(r'^(\s*)[-*]\s+(.*)$', line)
        if m:
            indent = len(m.group(1)) // 2
            p = doc.add_paragraph(style='List Bullet' if indent == 0 else 'List Bullet 2')
            add_rich(p, m.group(2))
            i += 1
            continue

        m = re.match(r'^\s*\d+\.\s+(.*)$', line)
        if m:
            p = doc.add_paragraph(style='List Number')
            add_rich(p, m.group(1))
            i += 1
            continue

        p = doc.add_paragraph()
        add_rich(p, line.strip())
        i += 1

    flush_table()
    flush_code()
    doc.save(OUT)
    print('written', OUT)


if __name__ == '__main__':
    main()