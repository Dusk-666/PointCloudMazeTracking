# -*- coding: utf-8 -*-
"""Build the minimal step-by-step stage sheet (DOCX)."""

from docx import Document
from docx.enum.table import WD_ALIGN_VERTICAL, WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor

NAVY = RGBColor(0x1F, 0x38, 0x64)
ACCENT = RGBColor(0x2E, 0x75, 0xB6)
GRAY = RGBColor(0x59, 0x59, 0x59)
WHITE = RGBColor(0xFF, 0xFF, 0xFF)
EA = "微软雅黑"


def set_ea(run, name=EA):
    rpr = run._element.get_or_add_rPr()
    rfonts = rpr.find(qn("w:rFonts"))
    if rfonts is None:
        rfonts = OxmlElement("w:rFonts")
        rpr.append(rfonts)
    rfonts.set(qn("w:eastAsia"), name)


def style_font(style, name, size, bold=None, color=None):
    style.font.name = name
    style.font.size = Pt(size)
    if bold is not None:
        style.font.bold = bold
    if color is not None:
        style.font.color.rgb = color
    rpr = style.element.get_or_add_rPr()
    rfonts = rpr.find(qn("w:rFonts"))
    if rfonts is None:
        rfonts = OxmlElement("w:rFonts")
        rpr.append(rfonts)
    rfonts.set(qn("w:ascii"), name)
    rfonts.set(qn("w:hAnsi"), name)
    rfonts.set(qn("w:eastAsia"), EA)


def shade(cell, fill):
    tcPr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), fill)
    tcPr.append(shd)


def add_table(doc, headers, rows, widths, size=10):
    table = doc.add_table(rows=1, cols=len(headers))
    table.style = "Table Grid"
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    table.autofit = False
    mar = OxmlElement("w:tblCellMar")
    for side, value in (("top", 45), ("left", 90), ("bottom", 45), ("right", 90)):
        el = OxmlElement(f"w:{side}")
        el.set(qn("w:w"), str(value))
        el.set(qn("w:type"), "dxa")
        mar.append(el)
    table._tbl.tblPr.append(mar)

    hdr = table.rows[0]
    trPr = hdr._tr.get_or_add_trPr()
    rep = OxmlElement("w:tblHeader")
    rep.set(qn("w:val"), "true")
    trPr.append(rep)
    for i, text in enumerate(headers):
        cell = hdr.cells[i]
        cell.vertical_alignment = WD_ALIGN_VERTICAL.CENTER
        shade(cell, "1F3864")
        p = cell.paragraphs[0]
        p.alignment = WD_ALIGN_PARAGRAPH.CENTER
        run = p.add_run(text)
        run.bold = True
        run.font.size = Pt(size)
        run.font.color.rgb = WHITE
        set_ea(run)

    for index, row in enumerate(rows):
        cells = table.add_row().cells
        for i, value in enumerate(row):
            cell = cells[i]
            cell.vertical_alignment = WD_ALIGN_VERTICAL.CENTER
            if index % 2 == 1:
                shade(cell, "EAF1F8")
            p = cell.paragraphs[0]
            p.paragraph_format.space_after = Pt(0)
            run = p.add_run(str(value))
            run.font.size = Pt(size)
            set_ea(run)

    for i, width in enumerate(widths):
        for row in table.rows:
            row.cells[i].width = Cm(width)
    return table


def para(doc, text, size=10.5, bold=False, color=None, italic=False, space_after=4):
    p = doc.add_paragraph()
    p.paragraph_format.space_after = Pt(space_after)
    run = p.add_run(text)
    run.font.size = Pt(size)
    run.bold = bold
    run.italic = italic
    if color is not None:
        run.font.color.rgb = color
    set_ea(run)
    return p


def bullet(doc, text):
    p = doc.add_paragraph(style="List Bullet")
    p.paragraph_format.space_after = Pt(2)
    run = p.add_run(text)
    run.font.size = Pt(10.5)
    set_ea(run)
    return p


def step(doc, number, action, say=None):
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Cm(0.8)
    p.paragraph_format.first_line_indent = Cm(-0.8)
    p.paragraph_format.space_after = Pt(3)
    run = p.add_run(f"{number}. ")
    run.bold = True
    run.font.size = Pt(11)
    run.font.color.rgb = ACCENT
    run = p.add_run(action)
    run.font.size = Pt(11)
    set_ea(run)
    if say:
        run = p.add_run("　说：")
        run.font.size = Pt(9.5)
        run.font.color.rgb = GRAY
        run = p.add_run(f"“{say}”")
        run.font.size = Pt(9.5)
        run.font.color.rgb = GRAY
        run.italic = True
        set_ea(run)
    return p


def person(doc, title, steps):
    h = doc.add_heading(title, level=2)
    h.paragraph_format.space_before = Pt(12)
    for i, (action, say) in enumerate(steps, 1):
        step(doc, i, action, say)


def build():
    doc = Document()
    s = doc.sections[0]
    s.page_width = Cm(21.0)
    s.page_height = Cm(29.7)
    s.top_margin = Cm(2.0)
    s.bottom_margin = Cm(1.8)
    s.left_margin = Cm(2.2)
    s.right_margin = Cm(2.2)
    s.different_first_page_header_footer = False

    styles = doc.styles
    normal = styles["Normal"]
    style_font(normal, "Microsoft YaHei", 10.5, color=RGBColor(0x22, 0x22, 0x22))
    normal.paragraph_format.line_spacing = 1.12
    normal.paragraph_format.space_after = Pt(3)

    h1 = styles["Heading 1"]
    style_font(h1, "Microsoft YaHei", 15, bold=True, color=NAVY)
    h1.paragraph_format.space_before = Pt(14)
    h1.paragraph_format.space_after = Pt(6)
    h1.paragraph_format.keep_with_next = True

    h2 = styles["Heading 2"]
    style_font(h2, "Microsoft YaHei", 12, bold=True, color=ACCENT)
    h2.paragraph_format.space_before = Pt(10)
    h2.paragraph_format.space_after = Pt(3)
    h2.paragraph_format.keep_with_next = True

    doc.core_properties.title = "Coding Day 上台步骤"
    doc.core_properties.author = "Coding Day Team"

    p = doc.add_paragraph()
    run = p.add_run("CODING DAY  ·  NUCLEO-F446RE")
    run.font.name = "Consolas"
    run.font.size = Pt(9)
    run.bold = True
    run.font.color.rgb = ACCENT

    p = doc.add_paragraph()
    run = p.add_run("上台步骤")
    run.font.size = Pt(26)
    run.bold = True
    run.font.color.rgb = NAVY
    set_ea(run)

    p = doc.add_paragraph()
    run = p.add_run("只做 Member 1 / 2 / 3 / 5  ·  没有提问环节，说完就交给下一位")
    run.font.size = Pt(10.5)
    run.font.color.rgb = GRAY
    set_ea(run)

    p = doc.add_paragraph()
    p.paragraph_format.space_before = Pt(4)
    pPr = p._p.get_or_add_pPr()
    borders = OxmlElement("w:pBdr")
    bottom = OxmlElement("w:bottom")
    bottom.set(qn("w:val"), "single")
    bottom.set(qn("w:sz"), "10")
    bottom.set(qn("w:space"), "4")
    bottom.set(qn("w:color"), "2E75B6")
    borders.append(bottom)
    pPr.append(borders)

    doc.add_heading("谁做哪题", level=1)
    add_table(
        doc,
        ["主题", "上台人", "做什么"],
        [
            ["Member 1", "你", "翻四页、按 K1/K2、开 SWV，最后收尾"],
            ["Member 5", "同学 A", "翻到第 5 页、拧电位器"],
            ["Member 3", "同学 B + C", "B 指示波器讲配置，C 按 K1/K2 验证"],
            ["Member 2", "同学 D + E", "D 指按键讲中断，E 演示消抖和翻页"],
        ],
        widths=[3.0, 3.0, 10.2],
        size=10,
    )

    doc.add_heading("上台前", level=1)
    bullet(doc, "车轮架空，12 V 接好，NUCLEO、驱动板、OLED 共地。")
    bullet(doc, "SWV 连好（16 MHz、Port 0），Debug 已 Resume。")
    bullet(doc, "示波器探头接 PB6，地线接好。")
    bullet(doc, "电位器放中间，上电确认屏幕在第 1 页。")

    doc.add_heading("一步步做什么", level=1)

    person(doc, "你 — 开场 + Member 1", [
        ("上电，确认 LD2 亮、屏幕在第 1 页。", "这是我们四个主题的完整系统。"),
        ("指 NUCLEO、驱动板、OLED、电位器、按键。", "按键选方向，电位器给占空比，TIM4 出 PWM，OLED 和 SWV 显示数据。"),
        ("按 K3 走一圈四页，回到第 1 页。", "四页对应四个人：1、2、3、5。"),
        ("电位器拧到中间，按 K1。", "K1 正转；主循环 1 ms 采 ADC、10 ms 更新编码器、25 ms 消抖、200 ms 刷屏。"),
        ("按 K2。", "中断只置标志，方向和 PWM 在主循环处理。"),
        ("打开 SWV，指一行数据。", "每 200 ms 一行，和屏幕是同一份数据。"),
        ("说“OLED 坏了也不影响电机”，交给 A。", None),
    ])

    person(doc, "同学 A — Member 5", [
        ("按 K3 到 MEMBER 5。", "ADC1_IN0 接 PA0，12 位，4 MHz。"),
        ("电位器从最小拧到最大。", "1 ms 触发一次，480 周期约 123 µs，ADC RAW 从 0 到 4095。"),
        ("指屏幕 PWM PCT 跟着变。", "ADC 直接映射成 CCR，拧电位器就是改占空比。"),
        ("交给 B。", None),
    ])

    person(doc, "同学 B — Member 3 前半", [
        ("示波器探头接 PB6。", "TIM4_CH1，PSC=0，ARR=799，20 kHz。"),
        ("指 50 µs 周期。", "PWM 模式 1，CNT 小于 CCR 输出高。"),
        ("拧一下电位器，指占空比变化。", "CCR 预装载，1 个 CCR 是 0.125%。"),
        ("交给 C。", None),
    ])

    person(doc, "同学 C — Member 3 后半", [
        ("按 K1，指 PB6 有波、PB7 低。", "正转只给一路 PWM，另一路低。"),
        ("按 K2，指两路互换。", "反转两路互换，两路都低就是滑行。"),
        ("电位器 0→100%，指示波器占空比。", "占空比线性变化，屏幕同步。"),
        ("说“单路驱动不需要死区”，交给 D。", None),
    ])

    person(doc, "同学 D — Member 2 前半", [
        ("指 PB1、PB15、PB14。", "K1 是 EXTI1，K2/K3 在 EXTI15_10，下降沿触发。"),
        ("按 K1。", "中断只置标志，方向在主循环锁存。"),
        ("按 K2。", "再按 K2 就反转。"),
        ("交给 E。", None),
    ])

    person(doc, "同学 E — Member 2 后半", [
        ("按住 K1 不放，再松开。", "25 ms 消抖，按住只触发一次。"),
        ("连按 K3 翻页，停在 MEMBER 2。", "K3 翻四页，第 2 页显示 DIR 和 CCR。"),
        ("交给队长。", None),
    ])

    person(doc, "你 — 收尾", [
        ("指整台车。", "四个主题共用一条调度和一条数据通路。"),
        ("电位器回零或断电。", "演示结束，谢谢。"),
    ])

    doc.save("上台步骤.docx")
    return doc


if __name__ == "__main__":
    build()
