from pathlib import Path

from docx import Document
from docx.enum.text import WD_PARAGRAPH_ALIGNMENT
from docx.oxml.ns import qn
from docx.shared import Pt


root = Path(__file__).resolve().parent
out = root / "\u9879\u76ee\u6982\u8981\u4ecb\u7ecd.docx"
content = """# 概要介绍

## 前言
“心想事成——基于大语言模型的文档理解与多源数据融合系统”面向真实办公场景中“文档多、格式杂、处理慢、协同难”的痛点，致力于将文档处理由人工检索与反复整理，升级为可交互、可复用、可追溯的智能流程，提升组织处理效率与决策质量。

## 创意描述
项目以“大语言模型理解能力”为核心，将自然语言交互、文档语义解析与结构化结果输出打通。用户仅需输入业务目标或操作意图，系统即可自动识别任务类型，完成信息提取、问答、摘要、报告生成及多文档综合分析，实现“从读文档到用数据”的一站式转化。

## 功能简介
系统支持多格式文档导入（`txt/md/docx/xlsx`）、用户登录与数据隔离、智能文档分析、自然语言指令执行、结构化字段提取、岗位信息整理、模板表格自动填充、JSON/CSV 导出、历史记录追踪及多文档融合分析。支持批量处理与拖拽上传，能够在同一工作台内完成“采集—理解—融合—输出”全流程。

## 特色综述
一是**目标导向**，聚焦“减少重复劳动、提升信息可用性”；二是**方案闭环**，从模型调用到表格落地形成端到端能力；三是**融合分析**，可对多源文档进行对比、差异识别与趋势归纳；四是**可解释与可追溯**，输出结果可查看、可编辑、可导出，且保留处理历史；五是**性能优化**，引入内容缓存、结果缓存与超时中断机制，保障响应稳定性。

## 开发工具与技术
项目采用 C++17 与 Qt 技术栈构建桌面端应用，集成 Qt Network、Qt SQL、Qt WebEngine、Qt WebChannel、Qt Concurrent 等模块；使用 SQLite 进行用户、文档、提取结果与缓存管理；通过 QXlsx 实现 Excel 读写与模板填充；通过兼容 OpenAI 风格接口接入大语言模型能力，并结合前端 HTML/CSS/JavaScript 构建交互工作台。

## 应用对象
适用于行政、人事、法务、运营、项目管理、数据整理等高频文档岗位，尤其适合需要从非结构化材料中快速提炼关键信息、生成报表与支撑决策的团队及中小型组织。

## 应用环境
系统可运行于 Windows/macOS 桌面环境，支持本地部署与业务终端使用。运行依赖包括 Qt 运行环境、SQLite 驱动及模型接口网络连接；在文档转换与表格处理场景下，可结合 Pandoc 与 Excel 模板进一步提升自动化效果。

## 结语
本项目围绕“文档理解 + 数据融合 + 业务落地”构建了可实践、可推广的智能办公方案。未来可继续在行业知识模板、权限体系与模型策略优化方面深化，形成面向更多细分场景的高质量智能文档处理平台。
"""
lines = content.splitlines()

doc = Document()
style = doc.styles["Normal"]
style.font.name = "楷体"
style._element.rPr.rFonts.set(qn("w:eastAsia"), "楷体")
style.font.size = Pt(12)

for raw in lines:
    line = raw.strip()
    if not line:
        doc.add_paragraph("")
        continue

    if line.startswith("# "):
        p = doc.add_paragraph(line[2:].strip())
        p.alignment = WD_PARAGRAPH_ALIGNMENT.CENTER
        run = p.runs[0]
        run.font.name = "楷体"
        run._element.rPr.rFonts.set(qn("w:eastAsia"), "楷体")
        run.font.size = Pt(16)
        run.bold = True
    elif line.startswith("## "):
        p = doc.add_paragraph(line[3:].strip())
        run = p.runs[0]
        run.font.name = "楷体"
        run._element.rPr.rFonts.set(qn("w:eastAsia"), "楷体")
        run.font.size = Pt(14)
        run.bold = True
    else:
        p = doc.add_paragraph(line)
        pf = p.paragraph_format
        pf.line_spacing = 1.0
        run = p.runs[0]
        run.font.name = "楷体"
        run._element.rPr.rFonts.set(qn("w:eastAsia"), "楷体")
        run.font.size = Pt(12)

doc.save(out)
print(f"generated: {out}")
