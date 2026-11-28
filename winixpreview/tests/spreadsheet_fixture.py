"""Write a small workbook with two visible sheets, RTL, and offscreen cells."""
from pathlib import Path
import sys
import zipfile

SHEET_NS = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"
REL_NS = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
PACKAGE_REL_NS = "http://schemas.openxmlformats.org/package/2006/relationships"
CONTENT_NS = "http://schemas.openxmlformats.org/package/2006/content-types"


def write_workbook(path):
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.writestr(
            "[Content_Types].xml",
            f'<Types xmlns="{CONTENT_NS}">'
            '<Override PartName="/xl/workbook.xml" '
            'ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>'
            + "".join(f'<Override PartName="/xl/worksheets/sheet{i}.xml" '
                      'ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
                      for i in range(1, 4))
            + '<Override PartName="/xl/styles.xml" '
            'ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>'
            '</Types>',
        )
        archive.writestr(
            "_rels/.rels",
            f'<Relationships xmlns="{PACKAGE_REL_NS}">'
            f'<Relationship Id="rId1" Type="{REL_NS}/officeDocument" Target="xl/workbook.xml"/>'
            '</Relationships>',
        )
        archive.writestr(
            "xl/workbook.xml",
            f'<workbook xmlns="{SHEET_NS}" xmlns:r="{REL_NS}"><sheets>'
            '<sheet name="الحسابات" sheetId="1" r:id="rId1"/>'
            '<sheet name="Summary" sheetId="2" r:id="rId2"/>'
            '<sheet name="Hidden" sheetId="3" state="hidden" r:id="rId3"/>'
            '</sheets></workbook>',
        )
        archive.writestr(
            "xl/_rels/workbook.xml.rels",
            f'<Relationships xmlns="{PACKAGE_REL_NS}">'
            + "".join(f'<Relationship Id="rId{i}" Type="{REL_NS}/worksheet" Target="worksheets/sheet{i}.xml"/>'
                      for i in range(1, 4))
            + f'<Relationship Id="rId4" Type="{REL_NS}/styles" Target="styles.xml"/></Relationships>',
        )
        archive.writestr(
            "xl/styles.xml",
            f'<styleSheet xmlns="{SHEET_NS}">'
            '<fonts count="7"><font><color rgb="FF505050"/></font><font><b/></font>'
            '<font><color rgb="FF000000"/></font><font><color rgb="00E00000"/></font>'
            '<font><color rgb="FFFFE000"/></font><font><color theme="3"/></font>'
            '<font><color auto="1"/></font></fonts>'
            '<fills count="3"><fill><patternFill patternType="none"/></fill>'
            '<fill><patternFill patternType="solid"><fgColor rgb="FFFFDE80"/></patternFill></fill>'
            '<fill><patternFill patternType="solid"><fgColor rgb="00CCDDF0"/></patternFill></fill></fills>'
            '<cellXfs count="9"><xf numFmtId="0" fontId="0" fillId="0"/>'
            '<xf numFmtId="10" fontId="1" fillId="1" applyNumberFormat="1" applyFont="1" applyFill="1"/>'
            '<xf numFmtId="14" fontId="0" fillId="0" applyNumberFormat="1"/>'
            + ''.join(f'<xf numFmtId="0" fontId="{font}" fillId="0" applyFont="1"/>' for font in range(2, 7))
            + '<xf numFmtId="0" fontId="0" fillId="2" applyFill="1"/></cellXfs>'
            '</styleSheet>',
        )
        archive.writestr(
            "xl/worksheets/sheet1.xml",
            f'<worksheet xmlns="{SHEET_NS}"><dimension ref="A1:T101"/>'
            '<sheetViews><sheetView rightToLeft="1" workbookViewId="0"/></sheetViews><sheetData>'
            '<row r="1"><c r="A1" t="inlineStr"><is><t>فاتورة ABC-123</t></is></c>'
            '<c r="B1" s="1"><v>0.125</v></c><c r="C1" s="7"><f>6*7</f><v>42</v></c>'
            '<c r="D1" s="2"><v>46152</v></c></row>'
            '<row r="2"><c r="A2" s="3" t="inlineStr"><is><t>Black</t></is></c>'
            '<c r="B2" s="4" t="inlineStr"><is><t>Red</t></is></c>'
            '<c r="C2" s="5" t="inlineStr"><is><t>Yellow</t></is></c>'
            '<c r="D2" s="6" t="inlineStr"><is><t>Theme</t></is></c></row>'
            '<row r="3"><c r="B3" s="8"/></row>'
            '<row r="70"><c r="A70" t="inlineStr"><is><t>بعد التمرير</t></is></c>'
            '<c r="T70" t="inlineStr"><is><t>far column</t></is></c></row>'
            '<row r="101"><c r="A101"><v>101</v></c></row></sheetData></worksheet>',
        )
        archive.writestr(
            "xl/worksheets/sheet2.xml",
            f'<worksheet xmlns="{SHEET_NS}"><sheetData>'
            '<row r="1"><c r="A1" t="inlineStr"><is><t>Second sheet</t></is></c></row>'
            '<row r="80"><c r="A80"><v>80</v></c></row></sheetData></worksheet>',
        )
        archive.writestr(
            "xl/worksheets/sheet3.xml",
            f'<worksheet xmlns="{SHEET_NS}"><sheetData/></worksheet>',
        )


if __name__ == "__main__":
    write_workbook(Path(sys.argv[1]))
