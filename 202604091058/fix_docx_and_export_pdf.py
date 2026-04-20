from pathlib import Path

from docx import Document
from docx.enum.section import WD_ORIENTATION
from docx.oxml.ns import qn
from docx.shared import Cm, Pt


def set_run_font(run, name="楷体", size=12, bold=None):
    run.font.name = name
    run._element.rPr.rFonts.set(qn("w:eastAsia"), name)
    run.font.size = Pt(size)
    if bold is not None:
        run.bold = bold


def main():
    root = Path(__file__).resolve().parent
    docx_files = sorted(root.glob("*.docx"), key=lambda p: p.stat().st_mtime, reverse=True)
    if not docx_files:
        raise FileNotFoundError("未找到 docx 文件")

    src = docx_files[0]
    pdf_out = src.with_suffix(".pdf")

    doc = Document(str(src))

    # 全局正文样式：楷体、小四
    normal = doc.styles["Normal"]
    normal.font.name = "楷体"
    normal._element.rPr.rFonts.set(qn("w:eastAsia"), "楷体")
    normal.font.size = Pt(12)

    # 版面设置：A4 纵向，上下左右2cm，装订线1cm
    for sec in doc.sections:
        sec.orientation = WD_ORIENTATION.PORTRAIT
        sec.page_width = Cm(21.0)
        sec.page_height = Cm(29.7)
        sec.top_margin = Cm(2.0)
        sec.bottom_margin = Cm(2.0)
        sec.left_margin = Cm(2.0)
        sec.right_margin = Cm(2.0)
        sec.gutter = Cm(1.0)

    # 段落统一：单倍行距，前后段距0；正文楷体小四
    for p in doc.paragraphs:
        fmt = p.paragraph_format
        fmt.line_spacing = 1.0
        fmt.space_before = Pt(0)
        fmt.space_after = Pt(0)
        for r in p.runs:
            set_run_font(r, "楷体", 12)

    # 标题单独增强（可按比赛自行调整）
    for p in doc.paragraphs:
        t = p.text.strip()
        if not t:
            continue
        if t == "概要介绍":
            for r in p.runs:
                set_run_font(r, "楷体", 16, bold=True)
        elif t in {"前言", "创意描述", "功能简介", "特色综述", "开发工具与技术", "应用对象", "应用环境", "结语"}:
            for r in p.runs:
                set_run_font(r, "楷体", 14, bold=True)

    doc.save(str(src))

    # 用 Word 导出 PDF（保留最终版式）
    import win32com.client  # type: ignore

    word = win32com.client.Dispatch("Word.Application")
    word.Visible = False
    word.DisplayAlerts = 0
    try:
        wdoc = word.Documents.Open(str(src))
        wdoc.ExportAsFixedFormat(
            OutputFileName=str(pdf_out),
            ExportFormat=17,  # wdExportFormatPDF
            OpenAfterExport=False,
            OptimizeFor=0,
            Range=0,
            Item=0,
            IncludeDocProps=True,
            KeepIRM=True,
            CreateBookmarks=1,
            DocStructureTags=True,
            BitmapMissingFonts=True,
            UseISO19005_1=False,
        )
        wdoc.Close(False)
    finally:
        word.Quit()

    print(f"docx_fixed: {src}")
    print(f"pdf_new: {pdf_out}")
    print(f"pdf_size_bytes: {pdf_out.stat().st_size}")


if __name__ == "__main__":
    main()
