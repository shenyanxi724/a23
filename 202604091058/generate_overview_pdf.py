from pathlib import Path

from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle, getSampleStyleSheet
from reportlab.lib.units import cm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import Paragraph, SimpleDocTemplate, Spacer


ROOT = Path(__file__).resolve().parent
SRC = ROOT / "项目概要介绍.md"
OUT = ROOT / "项目概要介绍.pdf"


def register_font() -> str:
    candidates = [
        Path("C:/Windows/Fonts/simkai.ttf"),
        Path("C:/Windows/Fonts/kaiti.ttf"),
        Path("C:/Windows/Fonts/STKAITI.TTF"),
    ]
    for fp in candidates:
        if fp.exists():
            pdfmetrics.registerFont(TTFont("KaiTiStd", str(fp)))
            return "KaiTiStd"
    return "Helvetica"


def parse_md(lines: list[str]) -> list[tuple[str, str]]:
    blocks: list[tuple[str, str]] = []
    for raw in lines:
        line = raw.strip()
        if not line:
            continue
        if line.startswith("# "):
            blocks.append(("h1", line[2:].strip()))
        elif line.startswith("## "):
            blocks.append(("h2", line[3:].strip()))
        else:
            blocks.append(("p", line))
    return blocks


def draw_binding_line(canvas, doc):
    canvas.saveState()
    canvas.setLineWidth(0.6)
    # 左侧装订线：距纸张左边 1cm
    x = 1 * cm
    canvas.line(x, 1.5 * cm, x, A4[1] - 1.5 * cm)
    canvas.restoreState()


def main():
    font_name = register_font()
    text = SRC.read_text(encoding="utf-8").splitlines()
    blocks = parse_md(text)

    doc = SimpleDocTemplate(
        str(OUT),
        pagesize=A4,
        # A4 竖向；上2、下2、右2；左2 + 1cm 装订线
        leftMargin=3 * cm,
        rightMargin=2 * cm,
        topMargin=2 * cm,
        bottomMargin=2 * cm,
        title="概要介绍",
    )

    styles = getSampleStyleSheet()
    title_style = ParagraphStyle(
        "title_style",
        parent=styles["Title"],
        fontName=font_name,
        fontSize=16,
        leading=16,
        alignment=1,
        spaceAfter=10,
    )
    heading_style = ParagraphStyle(
        "heading_style",
        parent=styles["Heading2"],
        fontName=font_name,
        fontSize=13,
        leading=13,
        spaceBefore=6,
        spaceAfter=4,
    )
    body_style = ParagraphStyle(
        "body_style",
        parent=styles["Normal"],
        fontName=font_name,
        # 小四约 12pt，单倍行距
        fontSize=12,
        leading=12,
        spaceBefore=0,
        spaceAfter=0,
        firstLineIndent=0,
    )

    story = []
    for kind, content in blocks:
        safe = content.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
        if kind == "h1":
            story.append(Paragraph(safe, title_style))
            story.append(Spacer(1, 4))
        elif kind == "h2":
            story.append(Paragraph(safe, heading_style))
        else:
            story.append(Paragraph(safe, body_style))
            story.append(Spacer(1, 2))

    doc.build(story, onFirstPage=draw_binding_line, onLaterPages=draw_binding_line)
    print(f"PDF generated: {OUT}")
    print(f"PDF size bytes: {OUT.stat().st_size}")


if __name__ == "__main__":
    main()
