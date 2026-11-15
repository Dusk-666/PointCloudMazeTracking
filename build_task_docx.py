# -*- coding: utf-8 -*-
"""Build the Coding Day task-assignment Word document."""

from docx import Document
from docx.enum.table import WD_ALIGN_VERTICAL, WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor

NAVY = RGBColor(0x1F, 0x38, 0x64)
ACCENT = RGBColor(0x2E, 0x75, 0xB6)
GRAY = RGBColor(0x59, 0x59, 0x59)
WHITE = RGBColor(0xFF, 0xFF, 0xFF)
BODY_FONT = "Microsoft YaHei"
EA_FONT = "微软雅黑"
CODE_FONT = "Consolas"


def set_run_eastasia(run, name):
    rpr = run._element.get_or_add_rPr()
    rfonts = rpr.find(qn("w:rFonts"))
    if rfonts is None:
        rfonts = OxmlElement("w:rFonts")
        rpr.append(rfonts)
    rfonts.set(qn("w:eastAsia"), name)


def style_font(style, ascii_name, ea_name, size, bold=None, color=None):
    style.font.name = ascii_name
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
    rfonts.set(qn("w:ascii"), ascii_name)
    rfonts.set(qn("w:hAnsi"), ascii_name)
    rfonts.set(qn("w:eastAsia"), ea_name)


def shade(cell, fill):
    tcPr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), fill)
    tcPr.append(shd)


def cell_margins(table, left=90, right=90, top=40, bottom=40):
    tblPr = table._tbl.tblPr
    mar = OxmlElement("w:tblCellMar")
    for side, value in (("top", top), ("left", left), ("bottom", bottom), ("right", right)):
        el = OxmlElement(f"w:{side}")
        el.set(qn("w:w"), str(value))
        el.set(qn("w:type"), "dxa")
        mar.append(el)
    tblPr.append(mar)


def add_table(doc, headers, rows, widths, font_size=9, header=True):
    cols = len(headers)
    table = doc.add_table(rows=1, cols=cols)
    table.style = "Table Grid"
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    table.autofit = False
    cell_margins(table)

    if header:
        hdr = table.rows[0]
        trPr = hdr._tr.get_or_add_trPr()
        tbl_header = OxmlElement("w:tblHeader")
        tbl_header.set(qn("w:val"), "true")
        trPr.append(tbl_header)
        for i, text in enumerate(headers):
            cell = hdr.cells[i]
            cell.vertical_alignment = WD_ALIGN_VERTICAL.CENTER
            shade(cell, "1F3864")
            para = cell.paragraphs[0]
            para.alignment = WD_ALIGN_PARAGRAPH.CENTER
            run = para.add_run(text)
            run.bold = True
            run.font.size = Pt(font_size)
            run.font.color.rgb = WHITE
            set_run_eastasia(run, EA_FONT)

    for r_index, row in enumerate(rows):
        cells = table.add_row().cells
        for i, value in enumerate(row):
            cell = cells[i]
            cell.vertical_alignment = WD_ALIGN_VERTICAL.CENTER
            if r_index % 2 == 1:
                shade(cell, "EAF1F8")
            para = cell.paragraphs[0]
            para.paragraph_format.space_after = Pt(0)
            run = para.add_run(str(value))
            run.font.size = Pt(font_size)
            set_run_eastasia(run, EA_FONT)

    for i, width in enumerate(widths):
        for row in table.rows:
            row.cells[i].width = Cm(width)
    return table


def heading(doc, text, level=1):
    return doc.add_heading(text, level=level)


def para(doc, text, size=10.5, bold=False, color=None, italic=False, align=None, space_after=4):
    p = doc.add_paragraph()
    p.paragraph_format.space_after = Pt(space_after)
    if align is not None:
        p.alignment = align
    run = p.add_run(text)
    run.font.size = Pt(size)
    run.bold = bold
    run.italic = italic
    if color is not None:
        run.font.color.rgb = color
    set_run_eastasia(run, EA_FONT)
    return p


def bullet(doc, text, lead=None, size=10.5):
    p = doc.add_paragraph(style="List Bullet")
    p.paragraph_format.space_after = Pt(2)
    if lead:
        run = p.add_run(lead)
        run.bold = True
        run.font.size = Pt(size)
        set_run_eastasia(run, EA_FONT)
    run = p.add_run(text)
    run.font.size = Pt(size)
    set_run_eastasia(run, EA_FONT)
    return p


def numbered(doc, number, text, lead=None, size=10.5):
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Cm(0.75)
    p.paragraph_format.first_line_indent = Cm(-0.75)
    p.paragraph_format.space_after = Pt(2)
    run = p.add_run(f"{number}. ")
    run.bold = True
    run.font.size = Pt(size)
    run.font.color.rgb = ACCENT
    if lead:
        run = p.add_run(lead)
        run.bold = True
        run.font.size = Pt(size)
        set_run_eastasia(run, EA_FONT)
    run = p.add_run(text)
    run.font.size = Pt(size)
    set_run_eastasia(run, EA_FONT)
    return p


def qa(doc, question, answer, label="Q"):
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Cm(0.4)
    p.paragraph_format.space_after = Pt(3)
    run = p.add_run(f"{label}  ")
    run.bold = True
    run.font.size = Pt(10)
    run.font.color.rgb = ACCENT
    run = p.add_run(question)
    run.bold = True
    run.font.size = Pt(10)
    set_run_eastasia(run, EA_FONT)
    run = p.add_run("\nA  ")
    run.bold = True
    run.font.size = Pt(10)
    run.font.color.rgb = GRAY
    run = p.add_run(answer)
    run.font.size = Pt(10)
    set_run_eastasia(run, EA_FONT)
    return p


def check(doc, text):
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Cm(0.6)
    p.paragraph_format.first_line_indent = Cm(-0.6)
    p.paragraph_format.space_after = Pt(1)
    run = p.add_run("☐  ")
    run.font.size = Pt(11)
    run.font.color.rgb = ACCENT
    run = p.add_run(text)
    run.font.size = Pt(10.5)
    set_run_eastasia(run, EA_FONT)
    return p


def code_block(doc, lines):
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Cm(0.3)
    p.paragraph_format.space_before = Pt(4)
    p.paragraph_format.space_after = Pt(8)
    pPr = p._p.get_or_add_pPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), "F3F5F8")
    pPr.append(shd)
    for index, line in enumerate(lines):
        run = p.add_run(line)
        run.font.name = CODE_FONT
        run.font.size = Pt(9)
        set_run_eastasia(run, CODE_FONT)
        if index < len(lines) - 1:
            run.add_break()


def add_field(paragraph, instruction, placeholder="1"):
    run = paragraph.add_run()
    begin = OxmlElement("w:fldChar")
    begin.set(qn("w:fldCharType"), "begin")
    instr = OxmlElement("w:instrText")
    instr.set(qn("xml:space"), "preserve")
    instr.text = f" {instruction} "
    sep = OxmlElement("w:fldChar")
    sep.set(qn("w:fldCharType"), "separate")
    text = OxmlElement("w:t")
    text.text = placeholder
    end = OxmlElement("w:fldChar")
    end.set(qn("w:fldCharType"), "end")
    for element in (begin, instr, sep, text, end):
        run._r.append(element)
    run.font.size = Pt(8)
    run.font.color.rgb = GRAY
    set_run_eastasia(run, EA_FONT)


def page_setup(doc):
    section = doc.sections[0]
    section.page_width = Cm(21.0)
    section.page_height = Cm(29.7)
    section.top_margin = Cm(2.2)
    section.bottom_margin = Cm(2.0)
    section.left_margin = Cm(2.2)
    section.right_margin = Cm(2.2)
    section.header_distance = Cm(1.0)
    section.footer_distance = Cm(1.0)
    section.different_first_page_header_footer = True

    header = section.header
    hp = header.paragraphs[0]
    hp.alignment = WD_ALIGN_PARAGRAPH.RIGHT
    run = hp.add_run("Coding Day 任务分工  ·  NUCLEO-F446RE")
    run.font.size = Pt(8)
    run.font.color.rgb = GRAY
    set_run_eastasia(run, EA_FONT)
    pPr = hp._p.get_or_add_pPr()
    borders = OxmlElement("w:pBdr")
    bottom = OxmlElement("w:bottom")
    bottom.set(qn("w:val"), "single")
    bottom.set(qn("w:sz"), "4")
    bottom.set(qn("w:space"), "4")
    bottom.set(qn("w:color"), "BFBFBF")
    borders.append(bottom)
    pPr.append(borders)

    footer = section.footer
    fp = footer.paragraphs[0]
    fp.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = fp.add_run("第 ")
    run.font.size = Pt(8)
    run.font.color.rgb = GRAY
    add_field(fp, "PAGE")
    run = fp.add_run(" 页 / 共 ")
    run.font.size = Pt(8)
    run.font.color.rgb = GRAY
    add_field(fp, "NUMPAGES")
    run = fp.add_run(" 页")
    run.font.size = Pt(8)
    run.font.color.rgb = GRAY


def build():
    doc = Document()
    page_setup(doc)

    styles = doc.styles
    normal = styles["Normal"]
    style_font(normal, BODY_FONT, EA_FONT, 10.5, color=RGBColor(0x22, 0x22, 0x22))
    normal.paragraph_format.line_spacing = 1.15
    normal.paragraph_format.space_after = Pt(4)

    h1 = styles["Heading 1"]
    style_font(h1, BODY_FONT, EA_FONT, 17, bold=True, color=NAVY)
    h1.paragraph_format.space_before = Pt(16)
    h1.paragraph_format.space_after = Pt(8)
    h1.paragraph_format.keep_with_next = True

    h2 = styles["Heading 2"]
    style_font(h2, BODY_FONT, EA_FONT, 12.5, bold=True, color=ACCENT)
    h2.paragraph_format.space_before = Pt(10)
    h2.paragraph_format.space_after = Pt(4)
    h2.paragraph_format.keep_with_next = True

    doc.core_properties.title = "Coding Day 任务分工与演示手册"
    doc.core_properties.author = "Coding Day Team"
    doc.core_properties.subject = "NUCLEO-F446RE 四人主题、六人分工"

    # ---------------- Cover ----------------
    for _ in range(5):
        doc.add_paragraph()

    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = p.add_run("CODING DAY  ·  NUCLEO-F446RE")
    run.font.size = Pt(10)
    run.font.bold = True
    run.font.color.rgb = ACCENT
    run.font.name = "Consolas"

    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(10)
    run = p.add_run("任务分工与演示手册")
    run.font.size = Pt(32)
    run.bold = True
    run.font.color.rgb = NAVY
    set_run_eastasia(run, EA_FONT)

    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = p.add_run("4 个保留主题  ·  6 人  ·  2 单讲 + 2 双讲")
    run.font.size = Pt(13)
    run.font.color.rgb = GRAY
    set_run_eastasia(run, EA_FONT)

    # divider
    p = doc.add_paragraph()
    p.paragraph_format.space_before = Pt(18)
    pPr = p._p.get_or_add_pPr()
    borders = OxmlElement("w:pBdr")
    bottom = OxmlElement("w:bottom")
    bottom.set(qn("w:val"), "single")
    bottom.set(qn("w:sz"), "12")
    bottom.set(qn("w:space"), "1")
    bottom.set(qn("w:color"), "2E75B6")
    borders.append(bottom)
    pPr.append(borders)

    info = [
        ("依据", "Marking Criteria: Student and TA Responsibilities → Demonstration Procedure"),
        ("保留主题", "Member 1 / Member 2 / Member 3 / Member 5（Member 4、6 已划掉）"),
        ("演示对象", "NUCLEO-F446RE · STM32F446RET6 · AT8236 · SSD1306"),
        ("版本 / 日期", "v1.0 · 2026-10-22"),
    ]
    table = doc.add_table(rows=0, cols=2)
    table.autofit = False
    cell_margins(table, left=120, right=120, top=60, bottom=60)
    for label, value in info:
        cells = table.add_row().cells
        cells[0].width = Cm(3.6)
        cells[1].width = Cm(12.0)
        p0 = cells[0].paragraphs[0]
        run = p0.add_run(label)
        run.bold = True
        run.font.size = Pt(9.5)
        run.font.color.rgb = NAVY
        set_run_eastasia(run, EA_FONT)
        p1 = cells[1].paragraphs[0]
        run = p1.add_run(value)
        run.font.size = Pt(9.5)
        run.font.color.rgb = GRAY
        set_run_eastasia(run, EA_FONT)

    for _ in range(4):
        doc.add_paragraph()
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = p.add_run("内部资料  ·  答辩准备用")
    run.font.size = Pt(9)
    run.font.color.rgb = GRAY
    set_run_eastasia(run, EA_FONT)

    doc.add_page_break()

    # ---------------- 1 分工总表 ----------------
    heading(doc, "1  分工总表", 1)
    para(doc, "评分标准原列 6 个主题，其中 Member 4（Input Capture）与 Member 6（Encoder computations）已被划掉，本次只需覆盖 Member 1/2/3/5。6 人分 4 题：2 题单讲、2 题双讲。")
    add_table(
        doc,
        ["成员", "保留主题", "形式", "负责部分", "OLED 页", "难度"],
        [
            ["你", "Member 1: Complete application functionality and data display/visualisation", "单讲", "全部", "APP LEAD", "★★★★★"],
            ["同学 A", "Member 5: ADC operation and interrupt handling", "单讲", "全部", "ADC SAMPLE", "★★★"],
            ["同学 B", "Member 3: Timer PWM configuration, generation and operation", "双讲", "配置与计算", "PWM TIMER", "★★★★"],
            ["同学 C", "Member 3: Timer PWM configuration, generation and operation", "双讲", "运行与验证", "PWM TIMER", "★★★★"],
            ["同学 D", "Member 2: Push-button handling and interrupts", "双讲", "中断配置", "BUTTON INT", "★★"],
            ["同学 E", "Member 2: Push-button handling and interrupts", "双讲", "消抖/应用/演示", "BUTTON INT", "★★"],
        ],
        widths=[1.6, 7.2, 1.3, 2.4, 2.2, 1.5],
        font_size=8.5,
    )

    heading(doc, "为什么这样分", 2)
    bullet(doc, "它是唯一同时覆盖调度、数据通路、四页可视化和故障隔离的题，还要把另外三题串起来讲。", "最难（M1）给你：")
    bullet(doc, "它比 PWM 简单、比按键难，正好“难度适中”，一个人能讲透（分辨率、采样时间、EOC 中断、1 kHz 触发）。", "单讲选 M5（ADC）：")
    bullet(doc, "M3（PWM）是剩余题里第二难的，两个人拆成“配置计算 + 运行验证”；M2（按键）最轻，两个人拆成“中断配置 + 消抖应用”，其中 E 兼现场操作。", "双讲选 M3 和 M2：")
    bullet(doc, "只能整体对调两个人的半场，不要让一个人讲一半就走。", "调整规则：")

    # ---------------- 2 12 facts ----------------
    heading(doc, "2  所有人都要背下来的 12 个事实", 1)
    facts = [
        ("1", "系统时钟", "HSI 16 MHz，无 PLL"),
        ("2", "定时器时钟", "APB1/APB2 均为 16 MHz"),
        ("3", "PWM", "TIM4 CH1/CH2，PB6/PB7，ARR=799 → 20 kHz / 50 µs"),
        ("4", "PWM 占空比", "CCR = ADC×800/4095，0→0%，800→100%"),
        ("5", "ADC", "ADC1_IN0，PA0，12 位，4 MHz，采样 480 周期，约 123 µs"),
        ("6", "ADC 触发", "主循环每 1 ms 软触发一次，EOC 中断"),
        ("7", "按键", "K1=PB1/EXTI1，K2=PB15/EXTI15_10，K3=PB14/EXTI15_10；K4 未启用"),
        ("8", "消抖", "主循环 25 ms"),
        ("9", "主循环节拍", "1 ms ADC，10 ms 编码器，25 ms 按键，200 ms OLED/SWV"),
        ("10", "中断优先级", "EXTI/TIM3=5，ADC=6，SysTick=15"),
        ("11", "OLED", "4 页，K3 循环，200 ms 全帧刷新（软件 I2C 一帧约 150 ms）"),
        ("12", "数据显示", "OLED + SWV ITM Port 0（Core Clock 16 MHz）"),
    ]
    add_table(doc, ["#", "事实", "数值"], facts, widths=[1.0, 4.2, 11.0], font_size=9)
    para(doc, "构建 / 烧录：STM32CubeIDE → Build → Debug（SWD）。不改 Option Bytes/RDP/WRP，不动 BOOT0 与 SWD 引脚。", size=10)
    para(doc, "安全：车轮架空；先只给 NUCLEO 供电确认 OLED，再接 12 V；K1/K2 不按，电机默认不转。", size=10)

    # ---------------- 3 Member 1 ----------------
    heading(doc, "3  Member 1（你，单讲）— 完整应用与数据展示", 1)
    heading(doc, "3.1  评分点", 2)
    numbered(doc, 1, "完整应用能跑：上电 → 四页界面 → 按键 → 电机 → 电位器 → 数据输出。")
    numbered(doc, 2, "数据从哪来、经过谁、显示到哪。")
    numbered(doc, 3, "调度和实时性：为什么这些周期、为什么中断只置标志。")
    numbered(doc, 4, "故障隔离：OLED 坏了、按键抖动、外设异常时系统还活不活。")

    heading(doc, "3.2  你要讲的代码", 2)
    bullet(doc, "HAL_Init → SystemClock_Config → Board_Init → App_Init → while(1) App_RunOnce()。", "main.c：")
    bullet(doc, "App_Init（约 199–226 行）：LED、100 ms 等待、OLED 初始化、编码器启动、状态清零、SWV 初始化、画第一页。", "App.c：")
    bullet(doc, "App_RunOnce（约 228–309 行）：调度器。")
    bullet(doc, "App_DrawEncoderStatus（约 146–197 行）：四页内容和实时值。")
    bullet(doc, "Oled.c/h：软件 I2C、双缓冲、分帧发送。")
    bullet(doc, "stm32f4xx_it.c：EXTI/TIM3/ADC 中断入口，只做分发。")

    heading(doc, "3.3  四页界面", 2)
    add_table(
        doc,
        ["页", "标题", "实时值"],
        [
            ["MEMBER 1", "APP LEAD", "PWM PCT"],
            ["MEMBER 2", "BUTTON INT", "DIR（FWD/REV/STOP）+ CCR"],
            ["MEMBER 3", "PWM TIMER", "PWM PCT + CCR"],
            ["MEMBER 5", "ADC SAMPLE", "ADC RAW"],
        ],
        widths=[3.0, 5.0, 8.2],
        font_size=9,
    )
    para(doc, "K3（PB14）循环翻页；成员编号保留官方 1/2/3/5（M4、M6 已撤销）。", size=10)

    heading(doc, "3.4  调度表", 2)
    add_table(
        doc,
        ["周期", "做什么", "位置"],
        [
            ["1 ms", "触发 ADC", "App_RunOnce 开头"],
            ["10 ms", "Encoder_Update", "ENCODER_NOMINAL_SAMPLE_PERIOD_MS"],
            ["25 ms", "按键/翻页消抖", "BUTTON_DEBOUNCE_MS"],
            ["200 ms", "OLED 重绘 + SWV 输出", "OLED_TRACK_REFRESH_PERIOD_MS"],
            ["1000 ms", "捕获超时清零", "App_RunOnce 末尾"],
        ],
        widths=[1.8, 6.2, 8.2],
        font_size=9,
    )

    heading(doc, "3.5  现场演示（100 秒）", 2)
    numbered(doc, 1, "上电，LD2 亮，OLED 显示 MEMBER 1 / APP LEAD。")
    numbered(doc, 2, "按 K3 走一圈四页，说明每页对应哪道题、谁来讲。")
    numbered(doc, 3, "回第 1 页，电位器拧到中间，按 K1：电机正转，PWM PCT 变化；按 K2 反转。")
    numbered(doc, 4, "打开 SWV，展示每 200 ms 一行的 CSV。")
    numbered(doc, 5, "补一句：OLED 初始化失败时 g_oled_initialized=0，控制继续——故障隔离。")
    para(doc, "英文一句话：One main loop schedules a 1 kHz ADC trigger, 10 ms encoder update, 25 ms debounce and 200 ms OLED/SWV refresh; every ISR only sets a flag.", italic=True, color=GRAY, size=9.5)

    heading(doc, "3.6  答辩题库", 2)
    qa(doc, "为什么用 HSI 不配 PLL？", "16 MHz 够用；TIM4 16 MHz/800 正好 20 kHz；少一层时钟风险。")
    qa(doc, "为什么 OLED 200 ms 才刷？", "软件 I2C 一帧约 150 ms，再快会挤占 10 ms 采样。")
    qa(doc, "数据怎么保证不丢？", "中断只置标志/写 volatile；主循环消费；SWV 用 256 字节环形缓冲。")
    qa(doc, "OLED 初始化失败会怎样？", "跳过显示，电机/采样继续跑。")
    qa(doc, "为什么用 SWV 不用 UART？", "不占引脚、不需要波特率；缺点是必须连调试器。")
    qa(doc, "四页怎么对应四位成员？", "member_number[4] = {1,2,3,5}，K3 对 4 取模。")
    qa(doc, "中断优先级为什么这样排？", "EXTI/TIM3=5 高于 ADC=6，按键/边沿不被 ADC 打断。")
    qa(doc, "SWV 里为什么还有 ENC/捕获数据？", "固件保留的额外遥测，不属于评分主题；被问到就说是 extra diagnostics。")
    qa(doc, "如果现场 SWV 连不上？", "退回 OLED 四页，所有关键数据都在屏上。")

    heading(doc, "3.7  自测清单", 2)
    for item in [
        "上电 3 秒内出第一页",
        "K3 四页循环，无花屏",
        "K1/K2 正反转，DIR 与 CCR 同步",
        "电位器 0→100%，PWM PCT 跟随",
        "SWV 每 200 ms 一行",
        "拔掉 OLED，电机仍能转",
    ]:
        check(doc, item)

    heading(doc, "3.8  风险与兜底", 2)
    add_table(
        doc,
        ["风险", "兜底"],
        [
            ["OLED 花屏/不亮", "重新上电；查 PA4/PB0、3V3；改讲代码与 SWV"],
            ["SWV 无输出", "查 Core Clock=16 MHz、Port 0、是否 Resume"],
            ["电机不转", "先看电位器是否 0，再按 K1/K2，再查 12 V 与共地"],
        ],
        widths=[5.0, 11.2],
        font_size=9,
    )

    # ---------------- 4 Member 5 ----------------
    heading(doc, "4  Member 5（同学 A，单讲）— ADC", 1)
    heading(doc, "4.1  评分点", 2)
    para(doc, "ADC 操作与中断。TA 会问：分辨率、采样时间、为什么 1 kHz、为什么不用 DMA、精度和分辨率区别。")

    heading(doc, "4.2  要讲的代码", 2)
    bullet(doc, "ADC 段（约 149–158 行）：ADCPRE=/4、SMP0=7、EOCIE、SQR3=0。", "Board.c：")
    bullet(doc, "App_StartADCConversion、App_ADCCompleteIRQ。", "App.c：")
    bullet(doc, "ADC_IRQHandler。", "stm32f4xx_it.c：")

    heading(doc, "4.3  必须讲清", 2)
    numbered(doc, 1, "12 位，0–4095，VREF 3.3 V，LSB=0.806 mV。")
    numbered(doc, 2, "ADC 时钟 = PCLK2/4 = 4 MHz；采样 480+12=492 周期 ≈ 123 µs。")
    numbered(doc, 3, "主循环每 1 ms 软触发（SWSTART），EOC 中断读 DR。")
    numbered(doc, 4, "单通道、无 DMA、无校准；480 周期给电位器足够建立时间。")
    numbered(doc, 5, "ADC→PWM：CCR = value×800/4095。")
    numbered(doc, 6, "为什么 1 kHz：远高于人手调节速度，又不占 CPU。")
    numbered(doc, 7, "精度 ≠ 分辨率：12 位是分辨率，精度还受 VREF、噪声、源阻抗影响。")

    heading(doc, "4.4  演示（80 秒）", 2)
    bullet(doc, "第 4 页 ADC RAW，拧电位器 0→4095。")
    bullet(doc, "SWV 看 ADC= 与 PWM= 同步变化。")
    bullet(doc, "说明 4095 映射到 CCR 800，占空比分辨率为 0.125%。")

    heading(doc, "4.5  答辩题库", 2)
    qa(doc, "分辨率和精度区别？", "12 位是分辨率；精度受 VREF、噪声、源阻抗影响。")
    qa(doc, "为什么 480 周期？", "高源阻抗下保证建立；123 µs 对 1 kHz 足够。")
    qa(doc, "为什么不用 DMA？", "单通道 1 kHz，中断开销可忽略。")
    qa(doc, "为什么不用连续转换？", "软触发可控，避免抢总线。")
    qa(doc, "ADC 时钟上限？", "F446 最高 36 MHz，这里 4 MHz 很保守。")
    qa(doc, "读数抖怎么办？", "可加均值滤波；当前显示原始值。")
    qa(doc, "为什么 12 位不是 10 位？", "需要 0–4095 分辨率映射到 800 级 PWM。")
    qa(doc, "PA0 冲突吗？", "只作 ADC1_IN0 模拟输入，不与其他外设复用。")

    heading(doc, "4.6  自测清单", 2)
    for item in [
        "电位器两端 0/4095",
        "中间线性",
        "PWM% 与 ADC 同步",
        "电位器两端接 3V3/GND，不浮空",
    ]:
        check(doc, item)

    # ---------------- 5 Member 3 ----------------
    heading(doc, "5  Member 3（同学 B + C，双讲）— Timer PWM", 1)
    heading(doc, "5.1  评分点", 2)
    para(doc, "PWM 的配置、生成、运行。TA 会问：频率怎么来、占空比怎么算、两路怎么配合、有没有死区、怎么验证。")

    heading(doc, "5.2  分工", 2)
    add_table(
        doc,
        ["人", "负责部分", "内容", "时长"],
        [
            ["同学 B", "配置与计算", "时钟、PSC/ARR、PWM 模式、CCR 映射、预装载、AF2、20 kHz 由来", "60 s"],
            ["同学 C", "运行与验证", "单路驱动、两路互斥、0%/100%、示波器测量、故障排查", "50 s"],
        ],
        widths=[1.8, 3.4, 9.2, 1.8],
        font_size=9,
    )
    para(doc, "交接句（C 开场用）：“B 讲完了配置，我来讲它跑起来是什么样、怎么证明。”", italic=True, color=GRAY, size=9.5)

    heading(doc, "5.3  要讲的代码", 2)
    bullet(doc, "TIM4 段（约 104–117 行）：PSC=0、ARR=799、PWM1、ARPE+OCxPE、AF2。", "Board.c：")
    bullet(doc, "App_RunOnce 占空比映射（约 256–263 行）。", "App.c：")
    bullet(doc, "Board_SetMotorPwm / Board_MotorAllOff。")

    heading(doc, "5.4  B 必须讲清（配置与计算）", 2)
    numbered(doc, 1, "16 MHz / (799+1) = 20 kHz，周期 50 µs。")
    numbered(doc, 2, "PWM 模式 1：CNT < CCR 输出高。")
    numbered(doc, 3, "CCR = ADC×800/4095；0→0%，800→100%；1 CCR = 0.125%。")
    numbered(doc, 4, "ARPE + OCxPE 预装载：CCR 在更新事件生效，避免半周期毛刺。")
    numbered(doc, 5, "为什么 20 kHz：高于人耳、电流平滑；太低啸叫，太高开关损耗大。")
    numbered(doc, 6, "为什么 PB6/PB7：TIM4_CH1/CH2 的 AF2 引脚。")

    heading(doc, "5.5  C 必须讲清（运行与验证）", 2)
    numbered(doc, 1, "单路驱动：正转 CCR1=PWM、CCR2=0；反转相反。")
    numbered(doc, 2, "两路都低 = 滑行；两路都高 = 制动（不要用）。")
    numbered(doc, 3, "不需要死区：不是互补半桥。")
    numbered(doc, 4, "0%/100% 边界：常低/常高。")
    numbered(doc, 5, "示波器验证：频率 20 kHz、占空比跟随电位器。")
    numbered(doc, 6, "故障排查：没波形先查 PB6/PB7 配置与 TIM4 使能，再查地线。")

    heading(doc, "5.6  演示（110 秒，B 60 s + C 50 s）", 2)
    numbered(doc, 1, "B：示波器接 PB6，说明 20 kHz/50 µs；K1 时 PB6 有 PWM、PB7 低。")
    numbered(doc, 2, "C：K2 反转，两路互换；拧电位器 0→100%，屏幕 PWM PCT/CCR 同步。")
    numbered(doc, 3, "C：说明 0% 滑行、100% 全速，示波器占空比线性。")

    heading(doc, "5.7  答辩题库（B）", 2)
    qa(doc, "为什么 ARR=799 不是 800？", "计数 0..799 共 800 个。")
    qa(doc, "占空比怎么算？", "CCR/(ARR+1) = CCR/800。")
    qa(doc, "CCR 什么时候生效？", "预装载，更新事件时。")
    qa(doc, "为什么 20 kHz？", "高于人耳、电流平滑；开关损耗可接受。")

    heading(doc, "5.8  答辩题库（C）", 2)
    qa(doc, "0%/100% 会怎样？", "0% 常低滑行，100% 常高全速。")
    qa(doc, "要不要死区？", "单路驱动不需要。")
    qa(doc, "怎么验证？", "示波器看频率/占空比，SWV 看 PWM 值。")
    qa(doc, "两路同时为高？", "AT8236 制动，不要这么用。")

    heading(doc, "5.9  自测清单", 2)
    for item in [
        "PB6 测得 20 kHz",
        "占空比随电位器线性变化",
        "K1/K2 两路互斥",
        "0% 时电机不转",
        "B 和 C 的交接不卡顿（彩排时掐表）",
    ]:
        check(doc, item)

    # ---------------- 6 Member 2 ----------------
    heading(doc, "6  Member 2（同学 D + E，双讲）— Push-button", 1)
    heading(doc, "6.1  评分点", 2)
    para(doc, "按键处理与中断。TA 会问：为什么用 EXTI、消抖在哪、共享向量怎么区分、同时按会怎样、按住不放会怎样。")

    heading(doc, "6.2  分工", 2)
    add_table(
        doc,
        ["人", "负责部分", "内容", "时长"],
        [
            ["同学 D", "中断配置", "引脚、下降沿、上拉、EXTI1/EXTI15_10、NVIC 优先级、共享向量分发", "40 s"],
            ["同学 E", "消抖与应用", "25 ms 状态机、方向锁存、K3 翻页、DIR/CCR 显示、现场操作", "45 s"],
        ],
        widths=[1.8, 3.4, 9.2, 1.8],
        font_size=9,
    )
    para(doc, "交接句（E 开场用）：“中断只负责把事件记下来，真正的消抖和方向判断在主循环里，我来讲这一段。”", italic=True, color=GRAY, size=9.5)

    heading(doc, "6.3  要讲的代码", 2)
    bullet(doc, "按键段（约 86–93 行）：PB1/PB14/PB15，下降沿，上拉，EXTI1 + EXTI15_10。", "Board.c：")
    bullet(doc, "App_ButtonExti、App_RunOnce 25 ms 消抖（约 243–255 行）。", "App.c：")
    bullet(doc, "EXTI1_IRQHandler、EXTI15_10_IRQHandler。", "stm32f4xx_it.c：")

    heading(doc, "6.4  D 必须讲清（中断配置）", 2)
    numbered(doc, 1, "K1=PB1（EXTI1）、K2=PB15、K3=PB14（EXTI15_10）；K4=PB13 未启用。")
    numbered(doc, 2, "下降沿 + 内部上拉：按下接地产生下降沿。")
    numbered(doc, 3, "ISR 只置位：g_button_events bit0/bit1，g_task_next_event。")
    numbered(doc, 4, "共享向量 EXTI15_10 里分别调用 PIN_14/PIN_15，回调按 GPIO_Pin 区分。")
    numbered(doc, 5, "NVIC 优先级 EXTI=5，高于 ADC=6。")

    heading(doc, "6.5  E 必须讲清（消抖与应用）", 2)
    numbered(doc, 1, "25 ms 消抖状态机放在主循环，ISR 不延时。")
    numbered(doc, 2, "方向锁存：松手后保持，直到另一个方向键。")
    numbered(doc, 3, "同时按 K1/K2：代码顺序决定，当前反转优先。")
    numbered(doc, 4, "按住不放只响应一次。")
    numbered(doc, 5, "K3 翻页对 4 取模；第 2 页显示 DIR/CCR。")
    numbered(doc, 6, "故障排查：按键没反应先量电平、看 NVIC、看 g_button_events。")

    heading(doc, "6.6  演示（85 秒，D 40 s + E 45 s）", 2)
    numbered(doc, 1, "D：指 PB1/PB15/PB14，说明 EXTI 与共享向量；按 K1，说明 ISR 只置标志。")
    numbered(doc, 2, "E：按 K2 反转，DIR/CCR 跟随；连按 K3 翻页，每次只翻一页。")
    numbered(doc, 3, "E：按住 K1 不放，说明只触发一次；松手后再按才再次生效。")

    heading(doc, "6.7  答辩题库（D）", 2)
    qa(doc, "为什么不用轮询？", "中断响应快，主循环不用扫键。")
    qa(doc, "共享向量怎么区分？", "HAL_GPIO_EXTI_IRQHandler 按 pin 分发，回调判断 GPIO_Pin。")
    qa(doc, "优先级？", "EXTI=5，高于 ADC=6。")
    qa(doc, "K4 为什么不用？", "只演示 K3 翻页；PB13 在 .ioc 里配置但未初始化。")

    heading(doc, "6.8  答辩题库（E）", 2)
    qa(doc, "消抖为什么放主循环？", "ISR 要短，25 ms 定时需要时基。")
    qa(doc, "抖动会怎样？", "一次按下可能触发多次，25 ms 消抖解决。")
    qa(doc, "同时按 K1/K2？", "代码顺序决定，当前反转优先。")
    qa(doc, "按住不放？", "只响应一次，直到松开再按。")

    heading(doc, "6.9  自测清单", 2)
    for item in [
        "K1/K2 切换方向",
        "K3 每次只翻一页",
        "长按不重复触发",
        "松手后方向保持",
        "D 和 E 的交接不卡顿（彩排时掐表）",
    ]:
        check(doc, item)

    # ---------------- 7 demo flow ----------------
    heading(doc, "7  演示流程（约 7 分钟）", 1)
    add_table(
        doc,
        ["时间", "内容", "人"],
        [
            ["0:00–0:20", "开场：系统组成、接线、上电", "你"],
            ["0:20–2:00", "Member 1：完整应用 + 四页 + SWV", "你"],
            ["2:00–3:20", "Member 5：ADC + 电位器", "A"],
            ["3:20–5:10", "Member 3：PWM + 示波器", "B → C"],
            ["5:10–6:35", "Member 2：按键 + DIR/CCR", "D → E"],
            ["6:35–7:00", "收尾：四个主题共用一条调度和数据通路", "你"],
        ],
        widths=[2.2, 10.0, 4.0],
        font_size=9,
    )
    para(doc, "收尾一句话：Four topics, one scheduler: buttons set direction, the ADC sets duty, the timer generates PWM, and the OLED/SWV show the same data.", italic=True, color=GRAY, size=9.5)

    # ---------------- 8 deleted topics ----------------
    heading(doc, "8  被删除主题的速答（防追问）", 1)
    p = doc.add_paragraph()
    run = p.add_run("为什么固件里还有输入捕获和编码器代码？")
    run.bold = True
    run.font.size = Pt(10.5)
    set_run_eastasia(run, EA_FONT)
    run = p.add_run("答：这两项是早期实现，硬件仍在跑，作为额外遥测保留在 SWV 里；本次评分只要求四个主题，所以 OLED 已缩成四页。")
    run.font.size = Pt(10.5)
    set_run_eastasia(run, EA_FONT)

    para(doc, "如果 TA 追问技术细节，30 秒答完即可：", size=10)
    bullet(doc, "TIM3_CH2/PA7，PSC=15 → 1 MHz，16 位 + 溢出扩展成 32 位 µs 时间戳，交替极性测周期和高电平。", "输入捕获：")
    bullet(doc, "TIM1（PA8/PA9）、TIM8（PC6/PC7）硬件正交 x4；11 线 × 30 减速比 × 4 = 1320 counts/圈；速度 = Δcounts/Δt × 60/1320。", "编码器：")
    bullet(doc, "10 ms 窗口下正交法量化 ±4.55 RPM；捕获法误差约 n²×5.5×10⁻⁶ RPM，两者在约 900 RPM 交叉。", "测量极限：")
    para(doc, "不要主动展开，除非 TA 明确问“为什么代码里还有”。", italic=True, color=GRAY, size=9.5)

    # ---------------- 9 rehearsal ----------------
    heading(doc, "9  彩排时间线", 1)
    add_table(
        doc,
        ["时间", "事项", "负责人"],
        [
            ["D-5", "代码冻结；六人各自跑通自己负责的页面和 SWV 字段", "你"],
            ["D-3", "联调：四页 + 电机 + 电位器 + 示波器", "全员"],
            ["D-2", "彩排 1（掐表、录屏，重点看 B/C、D/E 的交接）", "你"],
            ["D-1", "彩排 2 + 备用方案（SWV 不通、OLED 不亮）", "你"],
            ["当天", "提前 30 分钟上电、烧录、SWV 连接", "你"],
        ],
        widths=[2.0, 10.2, 4.0],
        font_size=9,
    )

    # ---------------- 10 checklist ----------------
    heading(doc, "10  现场检查清单", 1)
    for item in [
        "电池、共地、12 V 只接驱动板",
        "车轮架空",
        "SWV：Core Clock 16 MHz、Port 0、Debug 已 Resume",
        "四页都能翻到（MEMBER 1/2/3/5）",
        "K1/K2 方向正确，DIR/CCR 显示",
        "电位器 0→100%",
        "示波器能看 PB6/PB7",
        "SWV 一行字段齐全",
        "备用：手机录屏/截图",
    ]:
        check(doc, item)

    # ---------------- 11 faults ----------------
    heading(doc, "11  故障速查", 1)
    add_table(
        doc,
        ["现象", "先查", "再查"],
        [
            ["OLED 不亮", "3V3/GND、PA4/PB0", "初始化 100 ms、地址 0x3C"],
            ["电机不转", "电位器是否 0、K1/K2 是否按过", "12 V、共地、PB6/PB7"],
            ["ADC 不变", "电位器中间脚是否接 PA0", "3V3/GND 两端"],
            ["K3 不翻页", "PB14 电平", "EXTI15_10 中断"],
            ["PWM 没有波形", "PB6/PB7 配置、TIM4 使能", "示波器地线"],
            ["SWV 无输出", "Debug 是否运行", "ITM Port 0"],
        ],
        widths=[4.0, 6.2, 6.0],
        font_size=9,
    )

    # ---------------- 12 formulas ----------------
    heading(doc, "12  附：公式与常数", 1)
    code_block(doc, [
        "PWM: 16 MHz / 800 = 20 kHz, 50 µs",
        "CCR = ADC × 800 / 4095, 1 CCR = 0.125%",
        "ADC: 4 MHz, 492 cycles ≈ 123 µs, LSB = 3.3/4096 ≈ 0.806 mV",
        "（保留功能）编码器: 11 × 30 × 4 = 1320 counts/rev; RPM = Δcounts/Δt × 60/1320",
        "（保留功能）捕获: 1 µs/tick, 16 位 = 65.535 ms, 32 位扩展 ≈ 71 min",
    ])

    doc.save("任务分工.docx")
    return doc


if __name__ == "__main__":
    build()
