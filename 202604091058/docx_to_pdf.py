from pathlib import Path


def main():
    root = Path(__file__).resolve().parent
    docx_files = sorted(root.glob("*.docx"), key=lambda p: p.stat().st_mtime, reverse=True)
    if not docx_files:
        raise FileNotFoundError("未找到 docx 文件")

    src = docx_files[0]
    dst = src.with_suffix(".pdf")

    try:
        import win32com.client  # type: ignore
    except Exception as e:
        raise RuntimeError("当前环境缺少 pywin32，无法调用 Word 导出 PDF") from e

    word = win32com.client.Dispatch("Word.Application")
    word.Visible = False
    word.DisplayAlerts = 0
    try:
        doc = word.Documents.Open(str(src))
        # 17 = wdExportFormatPDF
        doc.ExportAsFixedFormat(
            OutputFileName=str(dst),
            ExportFormat=17,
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
        doc.Close(False)
    finally:
        word.Quit()

    print(f"source: {src}")
    print(f"pdf: {dst}")
    print(f"pdf_size_bytes: {dst.stat().st_size}")


if __name__ == "__main__":
    main()
