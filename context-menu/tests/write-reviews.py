#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Write the two review reports from ordered directories of successful captures."""
import json
import argparse
from pathlib import Path
import re
import sys

component = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('runs', nargs='+', type=Path)
parser.add_argument('--output-dir', type=Path, default=component.parent / 'work/menu-review')
args = parser.parse_args()
output = args.output_dir.resolve()
output.mkdir(parents=True, exist_ok=True)
runs = [name.resolve() for name in args.runs]
for run in runs:
    for theme in ("dark", "light"):
        log = run / f"{theme}.log"
        if not log.is_file() or not re.search(r"^Failures 0$", log.read_text(), re.MULTILINE):
            raise SystemExit(f"Use a successful two-theme run: {run}")
inventory = re.findall(
    r"^\| ([A-F]\d+) \| ([^|\n]+?) \| ([^|\n]+?) \|$",
    (component / "DESIGN-DRAFT.md").read_text(),
    re.MULTILINE,
)
scenarios = {f"B{number}": f"B{number}-fixture" for number in range(6, 12)}
scenarios["F2"] = "F2-item"
excluded = {"C11", "F3"}
reference = {
    "A1": "portrait-background-dark", "A2": "crop-dark-file", "A3": "crop-dark-folder",
    "A5": "crop-dark-files", "A6": "crop-dark-folders", "A7": "crop-dark-mixed",
    "A8": "search-result-only", "A11": "trash-background-only", "A12": "trash-item-only",
    "A13": "classic-columns-dark", "B1": "crop-dark-computer-background",
    "B3": "crop-dark-computer-folder", "B5": "crop-dark-system-volume",
    "B6": "crop-dark-local-volume", "B9": "crop-dark-encrypted-volume",
    "B11": "crop-dark-network-drive", "B12": "crop-dark-sidebar-computer",
    "C1": "Show This PC وShow Network خياران فعليان بعلامة تحديد وبلون النص العادي. يحفظان إظهار مدخلي This PC وNetwork أو إخفاءهما في سجل الأماكن بعد إعادة التشغيل، دون حذفهما أو إخفاء المواقع المثبّتة الأخرى. يبقى المدخل مخفيًا حتى أثناء فتح موقعه؛ يتيح Show All Entries إظهاره مؤقتًا.",
    "D1": "only-tab-menu", "D2": "crumb-only", "D3": "classic-address-dark",
    "D4": "crop-dark-search", "D5": "crop-dark-search",
    "D9": "only-ribbon-tab-menu", "D10": "only-ribbon-command-menu",
    "F1": "drop-only",
}
notes = {
    "A4": "يتبع الرابط مجموعات الفتح والعمليات والمسار والخصائص مثل A2 وA3، مع Show Target داخل مجموعة الفتح. تبقى التطبيقات الأصلية داخل Open with. حُذفت Activities وCreate New، وانتقل Compress قبل الحذف وCopy as path إلى مجموعة المسار. يحافظ الفتح والحذف والاستعادة على الرابط وهدفه؛ ولا يُضاف أمر Create shortcut جديد لهذه القائمة.",
    "A5": "تتبع الأوامر المشتركة ترتيب A2. تحتفظ التطبيقات الأصلية بقوائمها الفرعية ووسيطات التشغيل. لا يظهر Paste أو Open in Terminal أو Activities للتحديد المتعدد من الملفات. يظهر Copy To وMove To عند تفعيلهما، باللون العادي وفاصل رفيع.",
    "A6": "تتبع الأوامر المشتركة ترتيب A3 دون Paste للتحديد المتعدد. يظهر Share وAssign Tags عند إتاحتهما من الإضافات. يظهر Copy To وMove To في مجموعة الوجهات باللون العادي، مثل بقية القوائم. تستخدم الإضافات الأخرى لون النص العادي وفق حالة تفعيلها.",
    "A7": "ترتيب موحّد للتحديد المختلط، مع الاحتفاظ بالأوامر الأصلية ونطاق التحديد. لا يظهر Paste أو الطرفية أو Activities. يستخدم Copy To وMove To اللون العادي وفاصلًا رفيعًا، وتستخدم الأوامر الأخرى اللون العادي وفق حالة تفعيلها.",
    "A8": "تتبع نتيجة الملف A2 ونتيجة المجلد A3. تسمّى خيارات الملف Open file location مع نسختي التبويب والنافذة؛ وتبقى خيارات موقع المجلد داخل Open folder location. لا تُنشأ اختصارات أو ملفات جديدة داخل مسار النتائج الافتراضي. يحافظ الفتح والحذف على العنصر الأصلي وحالات إمكاناته.",
    "A9": "قائمة الملف الحديث تستخدم المعرّف A9.file، ويستخدم الموقع الحديث A9. يبقى Forget File أو Forget Location في مجموعة سجل مستقلة، ويزيل السجل دون حذف العنصر. تتبع الأوامر المشتركة مرجعي الملف والمجلد؛ تستخدم خيارات موقع الملف تسميات A8 نفسها. يعمل أمرا النقل إلى السلة والحذف النهائي المنفصلان على العنصر الأصلي، مع تأكيد KDE والتحقق من إمكاناته.",
    "A10": "يتبع ملف الخط الزمني ترتيب الملف الحديث دون أمر النسيان الخاص بالسجل، ويتبع المجلد A3. تستخدم خيارات موقع الملف تسميات A8 نفسها. لا يُضاف Create New أو اختصار وهمي إلى العرض الافتراضي، وتعمل أوامر الحذف على العنصر الأصلي.",
    "A11": "أوضاع View التسعة مثل A1. يسمّى أمر الإفراغ Empty Recycle Bin. تبدأ معايير الفرز المشتركة بالاسم والنوع والحجم، ثم Date deleted قبل بقية التواريخ، ثم Tags قبل Rating. يحتفظ اختيار تاريخ الحذف بالأحدث أولًا وباستقلال التجميع عن الفرز؛ ويظل محفوظًا بعد التهيئة السابقة لمرة واحدة.",
    "A12": "يتوفر Copy as path لعنصر واحد وللتحديد المتعدد عند تفعيل الإعداد الأصلي. يسمّى إجراء الحذف الأصلي Delete Permanently لبيان أثره. تبقى Restore وCopy وCut وإجراءات التأكيد والاستعادة الأصلية، مع اللون العادي والفواصل الرفيعة. تُحسب أبعاد القائمة من النص المعروض دون مساحة الاختصارات المخفية.",
    "A13": "ترتيب المعلومات الأساسية Name، Type، Size، Path، Permissions. يظهر Date deleted أول التواريخ في السلة، مثل الفرز والتجميع؛ ويأتي Tags قبل Rating. Name ظاهر دائمًا، والأعمدة الأخرى اختيارية. يحافظ Size Column to Fit على العمود المنقور وبقية العروض، ويضبط Size All Columns to Fit كل الأعمدة الظاهرة. تبقى المسارات التلقائية وخيارات العرض اليدوية الحالية محفوظة.",
    "A14": "الترتيب Undo ثم Redo؛ النسخ قبل القص، وClear بعد Delete؛ ثم Select All. أزيلت أوامر التدقيق والقراءة وAllow Tabulations. تبقى الاختصارات ووظائف التحرير الأصلية فعّالة، وتُخفى تلميحاتها من الرسم والقياس فقط.",
    "B2": "عنوان المجموعة في عرض التفاصيل. يستخدم بناء قائمة الخلفية نفسه.",
    "B3": "الفتح، ثم التثبيت، ثم Edit Folder… وHide، وأخيرًا Properties؛ بالترتيب نفسه في B4 وبفواصل رفيعة ولون عادي.",
    "B4": "تطابق B3: الفتح، ثم التثبيت، ثم Edit Folder… وHide، وأخيرًا Properties. التسمية والترتيب موحّدان مع بقاء وظائف المجلد المضاف.",
    "B6": "لقطة قرص قرص الاختبار الفعلي، تشمل Change Drive Letter وأوامر الجهاز الأصلية. الترتيب: الفتح، ثم العمليات عند إتاحتها، ثم التثبيت، ثم Open in KDE Partition Manager وتغيير الحرف، ثم التركيب والفصل والإخراج عند إتاحتها، وأخيرًا Properties.",
    "B7": "لقطة وسيط وسيط الاختبار الفعلي، تشمل Change Drive Letter. يتبع ترتيب B6 نفسه، مع تسميات الفصل أو الإزالة الآمنة أو الإخراج الأصلية بحسب الجهاز وحالته. لم تُفعّل أي عملية على الوسيط أثناء فحص الترتيب.",
    "B8": "قسم USB فعلي داخل ملف إعدادات معزول دون تسجيل B9. تأتي Open in KDE Partition Manager وChange Drive Letter في مجموعة الإدارة، ثم Safely Remove في مجموعة مستقلة، ثم Properties. لم يُغيّر التسجيل الحقيقي أو حالة الجهاز.",
    "B9": "الفتح بحسب القفل، ثم التثبيت، ثم Change Drive Letter، ثم أوامر حالة الوحدة وLock Volume عند إتاحتها، وأخيرًا Properties. لقطة الحالة المفتوحة من الفلاش الفعلي؛ بقيت شروط التشفير والتثبيت الأصلية.",
    "B10": "الفتح، ثم نسخ عنوان الشبكة والمسار المحلي، ثم التثبيت، ثم تحرير الاختصار وتغيير الحرف، ثم أوامر الاتصال والفصل، وأخيرًا Properties. تتطابق الأوامر المشتركة وترتيبها مع B11.",
    "B11": "مثل B10: الفتح، ثم النسخ والمسارات، ثم التثبيت، ثم تحرير القرص أو إعدادات الاتصال وتغيير الحرف، ثم الاتصال وإعادته أو الفصل، وأخيرًا Properties. تبقى شروط التركيب والاتصال الأصلية.",
    "B12": "الفتح، ثم التثبيت، ثم Hide وHide Section، ثم Open KDE Partition Manager في مجموعة إدارة أقراص مستقلة، وأخيرًا Properties. جميع الأوامر بلون عادي وفواصل رفيعة.",
    "C1": "Show This PC وShow Network خياران فعليان بعلامة تحديد وبلون النص العادي. يحفظان إظهار مدخلي This PC وNetwork أو إخفاءهما في سجل الأماكن بعد إعادة التشغيل، دون حذفهما أو إخفاء المواقع المثبّتة الأخرى. يبقى المدخل مخفيًا حتى أثناء فتح موقعه؛ يتيح Show All Entries إظهاره مؤقتًا.",
    "C2": "الخياران Show This PC وShow Network فعليان وباللون العادي، ويعكسان الحالة المحفوظة نفسها في C1 وأمر Hide الأصلي. تظهر المجموعة الحاوية عند إعادة إظهار مدخل داخل مجموعة مخفية، مع حفظ حالات الإخفاء الفردية لبقية الأماكن. يصبح Show This PC غير متاح إذا لم تكن إضافة This PC موجودة.",
    "C3": "حُذف Give access to. تبدأ القائمة بـOpen ثم أوامر الفتح الأخرى. يعمل Pin to Start للمجلد المحلي والموقع البعيد والافتراضي المدعوم عند توفر خدمات Plasma، ويحفظ الاسم والأيقونة والهدف دون كلمة مرور، مع هوية ثابتة لإعادة التثبيت. تظهر إزالة الاختصار للمدخل المضاف فقط، وتبقى Properties أخيرًا عند إتاحتها. جميع الأوامر بلون النص العادي.",
    "C5": "تبدأ أوامر الفتح بـOpen مع مسار التفعيل والتركيب الأصلي. تليها إدارة الجهاز والحرف، ثم أوامر التركيب والفصل المتاحة، ثم الإخفاء، وأخيرًا Properties عند توفرها. يظل Split View والخصائص مرتبطين بتوفر عنوان الجهاز كما في الأصل. جميع الأوامر باللون العادي والفواصل رفيعة؛ لم يفعّل الفحص تركيب جهاز حقيقي أو فصله أو إدارته.",
    "C8": "متابعة العنصر، ثم اختيار المعلومات وصيغة التاريخ، ثم قفل اللوحات. اللون عادي والفواصل رفيعة. تخص اللقطة لوحة التفاصيل الحالية؛ يحتفظ تخطيط WinixExplorer الأصلي بأمري Preview وAuto-Play عند استخدامه.",
    "C9": "تبقى Copy وSelect All الأصليتان للنص القابل للتحديد بلون النص العادي، مع شروط التحديد والتفعيل الأصلية.",
    "C10": "تبقى Copy وSelect All الأصليتان للنص للقراءة فقط بلون النص العادي. نجح تفعيل Select All على عنصر المعاينة النصي في الفحص.",
    "D1": "الترتيب الأصلي للتبويب: New Tab ثم Detach Tab ثم Close Other Tabs ثم Close Tab ثم Rename Tab، بلون النص العادي ومن دون أيقونات.",
    "D2": "أسماء Copy وPaste وEdit وNavigate وShow Full Path وترتيب KIO الأصلي. حُذف Copy address وDelete history المرجعيان؛ تبقى الفواصل الأصلية رفيعة.",
    "D3": "أوامر التحرير وText Completion بأسمائها وتقسيمها الأصلي. حُذفت خيارات اتجاه القراءة وUnicode المرجعية. تشمل الألوان العادية وغياب الأيقونات القوائم الفرعية أيضًا.",
    "D4": "البحث الكلاسيكي يحتفظ بأوامر Qt وترتيب Undo وRedo ثم مجموعة التحرير ثم Select All، بلون النص العادي وفواصل رفيعة.",
    "D5": "بحث Ribbon يحتفظ بأوامر Qt الأصلية وترتيبها وتقسيمها، بلون النص العادي وفواصل رفيعة ومن دون أيقونات.",
    "D6": "تحتفظ التصفية بأوامر Qt الأصلية وتقسيمها؛ حُذفت خيارات اتجاه القراءة وUnicode المرجعية، وتستخدم القائمة لون النص العادي.",
    "D7": "تبقى إعدادات شريط الأدوات بأسمائها وترتيبها الأصلي، وتشمل المظاهر المشتركة والفواصل الرفيعة وغياب الأيقونات قائمتي Text Position وIcon Size الفرعيتين.",
    "D8": "ترتيب اللوحات وأوامر قفلها الأصلي، بلون النص العادي وفواصل رفيعة ومن دون أيقونات. تتغير العناصر حسب اللوحات والإضافات المتاحة.",
    "D9": "تبدأ القائمة بـ Collapse Ribbon ثم Configure Toolbars… ثم Configure WinixExplorer… لفتح إعدادات التطبيق الأصلية. يبقى طي صف الأوامر وإظهاره كما هو.",
    "D10": "مثل D9: Collapse Ribbon ثم Configure Toolbars… ثم Configure WinixExplorer…، بلون النص العادي ومن دون أيقونات. يفتح الأمر الأخير إعدادات التطبيق الأصلية.",
    "D11": "يبقى Show Zoom Slider الأصلي بلون النص العادي ومن دون أيقونة؛ فُعّل الأمر من القائمة في الفحص.",
    "D12": "ترتيب أوامر شريط التمرير العمودي وتقسيمها الأصلي من Qt، بلون النص العادي وفواصل رفيعة. نجح Bottom في الانتقال إلى نهاية النطاق.",
    "D13": "ترتيب أوامر شريط التمرير الأفقي وتقسيمها الأصلي من Qt، بلون النص العادي وفواصل رفيعة. نجح Right edge في الانتقال إلى نهاية النطاق.",
    "E1": "تبقى أوامر التحرير الأصلية بترتيب Qt وتقسيمه، بلون النص العادي وفواصل رفيعة ومن دون أيقونات. حُذفت بنود اتجاه القراءة وإظهار محارف Unicode وإدراجها؛ فُحص Select All والنسخ فعليًا.",
    "E2": "تبقى أوامر كلمة المرور بترتيب Qt وحالات التفعيل الأصلية، بلون النص العادي وفواصل رفيعة. تظل قيود النسخ والقص الأصلية نافذة، مع بقاء اللصق وإخفاء النص.",
    "E3": "تبقى أوامر التحرير ثم أوامر زيادة القيمة ونقصانها في مجموعاتها الأصلية. اللون عادي والفواصل رفيعة ومن دون أيقونات أو بنود اتجاه وUnicode؛ نجح Step up في تغيير القيمة.",
    "E4": "تبقى أوامر محرر قائمة الاختيار بأسمائها وترتيبها وتقسيمها الأصلي، بلون النص العادي ومن دون أيقونات. حُذفت بنود اتجاه القراءة وUnicode؛ نجح تحديد النص ونسخه.",
    "E5": "تبقى أوامر النص القابل للتحديد أو الرابط كما يوفّرها الحوار، بأسمائها وألوانها العادية ومن دون أيقونات. نجح نسخ النص المحدد في فحص QLabel.",
    "E6": "يحتفظ منتقي الملفات بأوامره الأصلية وترتيبها وشروطها، مع المظهر المشترك ولون النص العادي والفواصل الرفيعة ومن دون أيقونات. تخص اللقطة حوار Qt داخل التطبيق؛ قد ترسم بوابة النظام حوارًا مستقلًا.",
    "E7": "تبقى Copy وPaste وEdit وNavigate وShow Full Path الأصلية في شريط مسار منتقي KDE، بترتيبها وتقسيمها المحلي ولون النص العادي ومن دون أيقونات.",
    "E8": "تبقى أوامر لوحة الأماكن في منتقي الملفات، وقائمة Icon Size الفرعية، بأسمائها وترتيبها وحالاتها الأصلية. المظهر مشترك ولون النص عادي والفواصل رفيعة ومن دون أيقونات.",
    "F1": "الترتيب Copy Here ثم Move Here ثم Create shortcut here ثم Link Here، وأخيرًا Cancel بعد فاصل رفيع، مع لون النص العادي ومن دون أيقونات. ينشئ الاختصار ملف desktop من نوع Link للمصادر المحلية داخل مجلد محلي قابل للكتابة؛ تبقى الملفات الأصلية والحافظة، وتُختار أسماء منفصلة عند التكرار. يحتفظ Link Here بوظيفة الرابط الرمزي الأصلية.",
    "F2": "قائمة مضيف اختباري متعدد الخيارات يستخدم WinixExplorerPart الحقيقي. تبقى الأوامر والأسماء والترتيب والتقسيم والحالات ووظائف النقر الأصلية للمضيف. اللون عادي والفواصل رفيعة، وتُخفى جميع أيقونات الأوامر، بما فيها أيقونات التطبيقات، في القائمة والقوائم الفرعية. تختلف الخيارات الفعلية وعددها حسب البرنامج المضيف والتحديد؛ الأسماء Host في اللقطة خاصة بالفحص.",
    "A1": "اللصق والتراجع والضغط في مجموعة واحدة، ثم أوامر الفتح، ثم المشاركة والوسوم والتثبيت. يأتي Assign Tags قبل Pin to Places مثل قوائم المجلدات. تبقى حالتا Paste وUndo الأصليتان، ويعرضان بالرمادي عند التعذّر.",
    "A2": "يفتح Open بالتطبيق الافتراضي مع الاحتفاظ بالإجراء الأصلي. يأتي النسخ قبل القص، والضغط قبل أمري Move to Recycle Bin وDelete Permanently. الطرفية وActivities مخفيتان للملف. يظهر Create shortcut للملفات المحلية داخل المجلد الحالي القابل للكتابة ويحافظ على الحافظة.",
    "A3": "ترتيب مرجعي لقوائم المجلدات. يظهر Paste بعد Cut عند توفر محتوى قابل للصق وإمكان الكتابة داخل المجلد المحدد. يحافظ Create shortcut على إجراء إنشاء الاختصار المحلي، وتبقى مشاركة المجلد والتثبيت وPin to Start عند إتاحته. Create New وActivities وعرض الشرائح مخفية.",
    "B5": "الفتح، ثم العمليات إن وجدت، ثم التثبيت، ثم إدارة الجهاز وتغيير الحرف، ثم عمليات التركيب والفصل عند إتاحتها، وأخيرًا Properties. شروط قسم النظام الأصلية محفوظة.",
}

def relative(path):
    import os
    return Path(os.path.relpath(path, output)).as_posix()

def evidence(key):
    for run in runs:
        for scenario in dict.fromkeys((key, scenarios.get(key, key))):
            captures = {theme: run / f"{theme}-{scenario}.png" for theme in ("dark", "light")}
            if all(path.is_file() and path.with_suffix(".json").is_file() for path in captures.values()):
                return run, scenario, captures
    return None

def visual_links(captures):
    return " · ".join(f"[{theme}]({relative(path)})" for theme, path in captures.items())

def cell(value):
    return value.replace("|", "&#124;").replace("\n", " ")

def row_commands(run, scenario):
    rows = json.loads((run / f"dark-{scenario}.json").read_text())
    return "، ".join(cell(row["label"]) for row in rows if not row["separator"]) or "—"

def command_table(key, title, english, fields, *, capture=None, windows=None):
    screenshots = []
    for caption, path in (("لقطة WinixExplorer بالوضع الداكن", capture), ("لقطة ويندوز المرجعية", windows)):
        if path is not None:
            screenshots.extend([f"**{caption}**", "", f"![{caption} ({key})](<{path.as_posix()}>)", ""])
    if capture is not None:
        rows = json.loads(capture.with_suffix(".json").read_text())
        sections = [[]]
        for row in rows:
            if row["separator"]:
                if sections[-1]:
                    sections.append([])
            else:
                sections[-1].append(row)
        names = {
            "Open": "الفتح", "Pin to Start": "التثبيت", "Add Entry…": "إضافة مكان",
            "Show This PC": "إظهار الأماكن", "Icon Size": "إعدادات اللوحة",
            "Edit…": "إدارة العنصر", "Hide": "إدارة العنصر", "Properties": "الخصائص",
            "Empty Recycle Bin": "إدارة السلة", "Configure Recycle Bin…": "إدارة السلة",
            "Mount": "التركيب والفصل", "Unmount": "التركيب والفصل", "Safely Remove": "التركيب والفصل", "Eject": "التركيب والفصل",
            "Open in KDE Partition Manager": "إدارة الجهاز", "Change Drive Letter": "إدارة الجهاز",
            "Copy": "النسخ والتحرير", "Rename…": "عمليات المجلد", "Show Hidden Files": "عرض الشجرة",
            "Show item on hover": "متابعة العنصر", "Configure…": "المعلومات والتواريخ",
            "Lock Panels": "قفل اللوحات", "Preview": "المعاينة",
        }
        table = ["| المجموعة | الأوامر بالترتيب |", "| --- | --- |"]
        for number, section in enumerate(filter(None, sections), 1):
            first = section[0]["label"]
            name = "إدارة المجموعة" if first.startswith("Hide Section") else names.get(first, "إعدادات اللوحة")
            if key.startswith(("D", "E", "F")):
                name = f"المجموعة {number}"
            table.append(f"| {name} | {'، '.join(cell(row['label']) for row in section)} |")
        return [f"### {title} ({key})", "", english, "", *screenshots, *table, "", notes.get(key, ""), ""]
    return [
        f"### {title} ({key})", "",
        english, "",
        *screenshots,
        "| الأوامر أو الملاحظة |",
        "| --- |",
        f"| {fields} |", "",
    ]

visual = [
    "# التقرير البصري | Visual review", "",
    "المرجع هو مستكشف الملفات الكلاسيكي الفعلي في آلة Windows 11 24H2 المحلية، بقياس 120 DPI ‏(125%). استُخدمت القوائم الأصلية أساسًا وتركت إضافات التطبيقات جانبًا. اللقطات مرتبطة بكل موضع في الجدول. تصف ملاحظات الجهاز المُحاكى الحالات التي اختُبر فيها العرض فقط.",
    "",
    "## القياس والفروق", "",
    "- أُعيد الاختبار في الفاتح والغامق على X11 وWayland عند 125%، وعلى الواجهة الكلاسيكية وRibbon. تتوفر [مقارنة اللقطات](../work/qa-context-menu/comparison-125.png) وسجلات [X11](../work/qa-context-menu/xcb-release.log) و[Wayland](../work/qa-context-menu/wayland-release.log).",
    "- عينات الخلفية في المرجع هي `#F9F9F9` في الفاتح و`#2C2C2C` في الغامق. عينات الحد `#DADADA` و`#4B4B4B`، والتحويم `#EBEBEB` و`#414141`. ارتفاع صف عادي 31 بكسل فعليًا عند 125%، ويقابله 25 بكسل منطقيًا في التصميم. ظهر حد بعرض بكسل فعلي، وزوايا صغيرة وفواصل رفيعة. عينات حافة القائمة كانت بلون الخلفية المحيطة مباشرة، لذلك يستخدم المكوّن إطارًا بلا ظل مرسوم إضافي.",
    "- تبقى مساحة عمود الأيقونات محفوظة. في قائمة خلفية المجلد تبدأ حروف النص على مسافة 44 بكسل فعليًا من الحافة عند 125%، مثل اللقطة المرجعية. تُخفى أيقونات الأوامر وتبقى علامات التحديد داخل العمود. تسري الإزاحة نفسها على القوائم الفرعية وتنعكس في اتجاه العربية. الفواصل رفيعة، ويعتمد النص على حالة تفعيل الأمر فقط. تتأثر أطوال النصوص بخط النظام وعرض أطول أمر ومفاتيح الاختصار، وتختلف أبعاد القائمة تبعًا لذلك.",
    "- كشفت الجولة الأولى أن إعادة إدراج الإجراءات في القائمة الأصلية كانت تفصل وصلات Qt المرتبطة بها. تعرض القوائم المملوكة للتطبيق الإجراءات الأصلية في قائمة عرض مؤقتة، وتعيد هوية الإجراء نفسه إلى المستدعي. نجحت بعدها اختبارات فتح مجلد ونسخ ولصق ونسخ المسار وإعادة التسمية والاستعادة من السلة.",
    "- كشفت الجولات البصرية فرق حشو النص وحجمه، وسماكة السهم، ولون التحويم، وموضع القوائم الفرعية. صُححت القياسات وأُعيد الالتقاط. يفحص مسبار الاختبار لون اللوحة، ويتحقق من الاسم المرئي واسم الإتاحة وحالة التعطيل وتفعيل إجراءات مختارة بالضغط على Enter.",
    "- أُعيد إنتاج إخفاقات مجموعة النافذة العامة مع كود النافذة السابق. حُميت تحديثات شريط الحالة أثناء إغلاق آخر عرض. نجح اختبار الصورة المصغّرة بعد إعادة التسمية منفردًا، وتوقفت المجموعة الكاملة في حالة متراكمة أثناء الإغلاق. [اختبار المضيف](../work/qa-context-menu/host-fixed-suite.log)",
    "- لا تُستخدم هذه اللقطات شهادة مطابقة بكسلية عبر جميع الخطوط والحوارات وواجهات إدارة النوافذ. تتطابق تسمية الإجراء المرئية مع اسم الإتاحة أثناء فتح القائمة، ويُستعاد النص الأصلي بعد إغلاقها.",
    "",
    "## كل قائمة", "",
    "| ID | الموضع | لقطات WinixExplorer | مرجع ويندوز | الملاحظة |",
    "| --- | --- | --- | --- | --- |",
]
commands = [
    "# تقرير الأوامر | Command review", "",
    "تسجّل الجداول الأوامر الظاهرة وترتيبها ومجموعاتها. النص عادي، والأوامر غير المتاحة بالرمادي، والفواصل رفيعة. تتغير الخيارات مع نوع العنصر والصلاحيات والحافظة والإضافات. تتطابق أسماء الإتاحة مع التسميات المعروضة.",
    "", "## القوائم السياقية", "",
]
captured = 0
for key, title, english in inventory:
    if key in excluded:
        visual.append(f"| {key} | {title} | — | — | مستثناة بطلب المستخدم. |")
        commands.extend(command_table(key, title, english, "مستثناة بطلب المستخدم."))
        continue
    item = evidence(key)
    win = component.parent / "work/qa-context-menu/reference" / (reference.get(key, "") + ".png")
    windows = win if win.is_file() else None
    windows_link = f"[مرجع]({relative(windows)})" if windows is not None else "—"
    capture = None
    if item:
        run, scenario, captures = item
        captured += 1
        visual.append(f"| {key} | {title} | {visual_links(captures)} | {windows_link} | {notes.get(key, 'أُعيد فحص القائمة في الوضعين.')} |")
        fields = row_commands(run, scenario)
        capture = captures["dark"]
    else:
        visual.append(f"| {key} | {title} | — | {windows_link} | لم تتوفر لقطة مزدوجة صالحة في هذا الفحص. |")
        fields = "لم تتوفر بيانات فتح للقائمة في هذا الفحص."
    commands.extend(command_table(key, title, english, fields, capture=capture, windows=windows))

visual += ["", f"التغطية الموثقة هي **{captured} من {len(inventory) - len(excluded)}** موضعًا مشمولًا، بالإضافة إلى القوائم الفرعية أدناه.",
           "", "## القوائم الفرعية", ""]
commands += ["## القوائم الفرعية لقائمة خلفية المجلد (A1)", ""]
for name, title, english in (
    ("view", "عرض", "View"),
    ("sort", "فرز حسب", "Sort By"),
    ("group", "تجميع حسب", "Group By"),
    ("new", "جديد", "New"),
):
    scenario = f"A1-{name}-submenu"
    item = evidence(scenario)
    if item:
        run, _, captures = item
        visual.append(f"- {scenario} · {visual_links(captures)}")
        commands.extend(command_table(scenario, title, english, row_commands(run, scenario), capture=captures["dark"]))

commands += ["## التفعيل الفعلي", "",
             "فُتحت القوائم وشُغّلت إجراءات فعلية في مساحة ملفات مؤقتة. أكد الفحص الانتقال إلى مجلد بواسطة Open، ونسخ الملف إلى الحافظة ثم لصقه في مجلد آخر، ونسخ المسار كنص، وتغيير اسم ملف، واستعادة ملف من السلة، ونسخه من قائمة الإسقاط. فُحص تحديد النص في خانة التحرير والمعاينة، وتغيير قيمة خانة رقمية، والتمرير إلى نهاية النطاق وضبط عرض الأعمدة وطيّ Ribbon وإظهاره. الأجهزة والشبكة في الصفوف الموسومة ببيانات مُحاكاة تغطي المظهر والتصنيف حسب الحالة المعروضة.",
             "",
             "أوامر Cursor وAdobe وUnlocker و7-Zip وVLC وWizTree وسائر امتدادات التطبيقات الاختيارية في ويندوز ليست أوامر مرجعية في الجداول. روابط لقطات الاختبار تُراجع في [التقرير البصري](VISUAL-REVIEW.md)."]
(output / "VISUAL-REVIEW.md").write_text("\n".join(visual) + "\n")
(output / "COMMAND-REVIEW.md").write_text("\n".join(commands) + "\n")
print(f"Wrote two reports for {len(inventory)} inventory entries, {captured} with paired captures")
