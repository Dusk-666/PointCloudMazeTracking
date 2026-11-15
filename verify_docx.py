# -*- coding: utf-8 -*-
from docx import Document
from docx.shared import Cm

doc = Document("任务分工.docx")
print("paragraphs:", len(doc.paragraphs))
print("tables:", len(doc.tables))
print("sections:", len(doc.sections))
sec = doc.sections[0]
print("page (cm):", round(sec.page_width.cm, 1), "x", round(sec.page_height.cm, 1))
print("margins (cm):", round(sec.left_margin.cm, 1), round(sec.right_margin.cm, 1),
      round(sec.top_margin.cm, 1), round(sec.bottom_margin.cm, 1))

text = "\n".join(p.text for p in doc.paragraphs)
for tbl in doc.tables:
    for row in tbl.rows:
        text += "\n" + " | ".join(c.text for c in row.cells)

checks = [
    "任务分工与演示手册",
    "1  分工总表",
    "Member 1: Complete application",
    "Member 4（Input Capture）",
    "12  附：公式与常数",
    "为什么这样分",
    "交接句",
]
for item in checks:
    print(("OK  " if item in text else "MISS"), item)

for i, tbl in enumerate(doc.tables):
    width = sum(c.width.cm for c in tbl.rows[0].cells if c.width)
    print(f"table {i}: rows={len(tbl.rows)} cols={len(tbl.columns)} width={width:.1f}cm")

print("last text:", doc.paragraphs[-1].text[:60])
