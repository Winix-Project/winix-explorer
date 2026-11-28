# قوائم Winix Explorer السياقية | Winix Explorer Context Menu

مسودة تصميم ومراجعة لمكوّن **Context Menu**. الهدف توحيد مظهر القوائم في الوضعين الفاتح والغامق باستخدام قائمة File Explorer الكلاسيكية المفعّلة على آلة Windows 11 المحلية مرجعًا، ثم مراجعة أسماء الأوامر وترتيبها ووظائفها لكل قائمة.

Design and review draft for the **Context Menu** component. The goal is a consistent light and dark appearance based on the classic File Explorer menus enabled on the local Windows 11 guest, followed by a menu-by-menu review of command labels, order and behavior.

## جرد القوائم | Menu inventory

المعرّف ثابت لكل موضع أو حالة. قد تستخدم حالات متعددة التنفيذ نفسه. تُراجع القوائم الفرعية مع القائمة الأم، بما في ذلك ما تضيفه خدمات الملفات والإضافات.

Each ID identifies a stable surface or scenario. Several scenarios can share an implementation. Submenus are reviewed under their parent, including those supplied by file services and plugins.

### A — منطقة عرض الملفات | File view

| ID | العربية | English |
| --- | --- | --- |
| A1 | المساحة الفارغة داخل مجلد عادي، محلي أو بعيد | Empty space in a regular local or remote folder |
| A2 | ملف واحد | Single file |
| A3 | مجلد واحد | Single folder |
| A4 | رابط رمزي إلى ملف أو مجلد | Symbolic link to a file or folder |
| A5 | تحديد عدة ملفات | Multiple files selected |
| A6 | تحديد عدة مجلدات | Multiple folders selected |
| A7 | تحديد مختلط من ملفات ومجلدات | Mixed file and folder selection |
| A8 | عنصر من نتائج البحث | Search result item |
| A9 | عنصر من الملفات المستخدمة مؤخرًا | Recently used item |
| A10 | عنصر من عرض الخط الزمني | Timeline item |
| A11 | المساحة الفارغة داخل سلة المهملات | Recycle Bin background |
| A12 | عنصر واحد أو عدة عناصر داخل سلة المهملات | One or more items in the Recycle Bin |
| A13 | عنوان عمود في عرض التفاصيل | Column header in Details view |
| A14 | محرّر الاسم عند إعادة تسمية ملف أو مجلد داخل العرض | Inline file or folder name editor |

`قوائم عرض الملفات | File-view menus` · `عناوين الأعمدة | Column headers` · `محرّر الاسم | Inline editor`

### B — صفحة This PC ومدخلها الجانبي | This PC and its sidebar entry

| ID | العربية | English |
| --- | --- | --- |
| B1 | خلفية صفحة This PC | This PC background |
| B2 | عنوان مجموعة في This PC، ويعرض قائمة B1 | Section header in This PC, which opens B1 |
| B3 | مجلد مدمج مثل المستندات أو التنزيلات | Built-in folder such as Documents or Downloads |
| B4 | مجلد أضافه المستخدم | User-added folder |
| B5 | قسم النظام أو قسم المنزل إذا ظهر منفصلًا | System volume or separate home volume |
| B6 | قرص أو قسم محلي | Local drive or partition |
| B7 | جهاز تخزين قابل للإزالة أو وسيط ضوئي | Removable storage or optical media |
| B8 | قسم غير معروف | Unknown partition |
| B9 | وحدة مشفّرة مسجّلة، مقفلة أو مفتوحة | Registered encrypted volume, locked or unlocked |
| B10 | اختصار إلى موقع شبكة | Network location shortcut |
| B11 | محرك شبكة، بحسب حالة الاتصال والتركيب | Network drive, depending on connection and mount state |
| B12 | اختصار This PC في لوحة الأماكن، بامتداد لقائمة المكان | This PC entry in Places, with its additional actions |

[خلفية الصفحة | Dashboard background](../this-pc/src/views/thispcview.cpp#L952) · [عناصر الصفحة | Dashboard entries](../this-pc/src/views/thispcview.cpp#L778) · [المدخل الجانبي | Sidebar entry](../this-pc/src/thispcplugin.cpp#L201)

### C — اللوحات والمعاينة | Panels and preview

| ID | العربية | English |
| --- | --- | --- |
| C1 | المساحة الفارغة في لوحة الأماكن | Places panel background |
| C2 | عنوان مجموعة في لوحة الأماكن | Places section header |
| C3 | مدخل عادي في الأماكن، مثل المنزل أو مجلد مثبّت أو موقع شبكة | Regular Places entry, such as Home, a pinned folder or a network location |
| C4 | اختصار سلة المهملات في لوحة الأماكن | Recycle Bin entry in Places |
| C5 | قرص أو جهاز في لوحة الأماكن | Drive or device entry in Places |
| C6 | مجلد في لوحة شجرة المجلدات | Folder in the Folders panel |
| C7 | المساحة الفارغة في لوحة شجرة المجلدات | Folders panel background |
| C8 | محتوى لوحة المعلومات | Information panel content |
| C9 | نص قابل للتحديد في لوحة المعلومات، مثل اسم العنصر | Selectable text in the Information panel, such as the item name |
| C10 | النص للقراءة فقط في Winix Preview | Read-only text in Winix Preview |
| C11 | الطرفية المضمّنة، مستثناة من التخصيص | Embedded terminal, excluded from customization |

`الأماكن | Places` · `شجرة المجلدات | Folder tree` · `المعلومات | Information` · [المعاينة النصية | Text preview](../winixpreview/src/widgets/textview.cpp#L29) · `الطرفية | Terminal`

### D — التبويبات والأشرطة | Tabs and bars

| ID | العربية | English |
| --- | --- | --- |
| D1 | تبويب مجلد مفتوح | Open folder tab |
| D2 | شريط المسار في وضع التنقّل، بما فيه أجزاء المسار | Location bar in breadcrumb mode, including path segments |
| D3 | حقل كتابة المسار في وضع التحرير | Location text field in edit mode |
| D4 | حقل البحث في الواجهة الكلاسيكية | Classic search field |
| D5 | حقل البحث في Ribbon | Ribbon search field |
| D6 | حقل تصفية الملفات | File filter field |
| D7 | شريط الأدوات الكلاسيكي | Classic toolbar |
| D8 | عنوان لوحة مثبتة في النافذة | Docked panel title |
| D9 | المساحة التي تستقبل النقر في صف تبويبات Ribbon | Context-click area in the Ribbon tab row |
| D10 | المساحة التي تستقبل النقر في صف أوامر Ribbon | Context-click area in the Ribbon command row |
| D11 | شريط الحالة في وضعه الكامل | Full status bar |
| D12 | شريط تمرير عمودي من Qt | Qt vertical scrollbar |
| D13 | شريط تمرير أفقي من Qt | Qt horizontal scrollbar |

`التبويبات | Tabs` · `المسار | Location bar` · `أشرطة الأدوات | Toolbars` · [Ribbon](../ribbon/src/ribbonwindow.cpp#L427) · `الحالة | Status bar`

### E — الحوارات | Dialogs

| ID | العربية | English |
| --- | --- | --- |
| E1 | حقول النص في الحوارات والإعدادات | Text fields in dialogs and settings |
| E2 | حقول كلمات المرور | Password fields |
| E3 | حقول القيم الرقمية، بما فيها الزيادة والنقصان | Numeric fields, including step up and step down |
| E4 | الحقل النصي لقائمة اختيار قابلة للكتابة | Text editor in an editable combo box |
| E5 | نص قابل للتحديد أو رابط في حوار يدعم ذلك | Selectable text or a link in a compatible dialog |
| E6 | عنصر في عرض الملفات داخل منتقي ملف أو مجلد | File-view item inside a file or folder picker |
| E7 | شريط المسار في منتقي الملفات، بحسب نوع الحوار | Picker location bar, depending on the dialog implementation |
| E8 | لوحة الأماكن في منتقي الملفات، بما فيها المدخل أو العنوان أو الخلفية بحسب نوع الحوار | Picker Places panel, including entries, headers or background as supported |

[أمثلة تظهر عبر This PC | Examples reached from This PC](../this-pc/src/views/thispcview.cpp#L638) · `مثال من الإعدادات | Settings example`

### F — الإسقاط والواجهات المضيفة | Drop and host surfaces

| ID | العربية | English |
| --- | --- | --- |
| F1 | قائمة إسقاط العناصر، مثل نسخ هنا أو نقل هنا أو إنشاء اختصار أو رابط أو إلغاء | Drop menu with Copy Here, Move Here, Create shortcut here, Link Here and Cancel |
| F2 | قائمة الخلفية أو العناصر عندما يستضيف برنامج آخر WinixExplorerPart | Background or item menu when another application hosts WinixExplorerPart |
| F3 | قائمة عنوان النافذة الخارجي، مستثناة من التخصيص | Native window-title menu, excluded from customization |

`الإسقاط | Drop` · `WinixExplorerPart`

## مرجع ويندوز والقياسات | Windows reference and measurements

- المرجع الأساسي هو قائمة File Explorer الكلاسيكية الفعلية على الآلة المحلية، Windows 11 24H2 ‏(26100.9711). لقطات الفاتح والغامق مأخوذة من سطح المكتب نفسه عند 120 DPI ‏(125%). تستخدم مواد Windows 10 المرجعية لتأكيد وظيفة الأمر عند الحاجة. تُستبعد ملحقات الطرف الثالث مثل Cursor وAdobe PDF وUnlocker و7-Zip وVLC وWizTree من ترتيب الأوامر ومن العناصر المفقودة.
- The primary reference is the actual classic File Explorer menu on the local Windows 11 24H2 guest (26100.9711). Light and dark captures come from the same desktop at 120 DPI (125%). Windows 10 references supplement command semantics. Third-party extensions such as Cursor, Adobe PDF, Unlocker, 7-Zip, VLC and WizTree are omitted from the Windows order and missing-command review.
- لكل وضع، تُقاس الخلفية في حالتي الشفافية واللون المصمت عند توفرهما، لون الحد وسماكته ونصف قطر الزوايا، والظل بما فيه اللون والشفافية والإزاحة والامتداد. تُقاس أيضًا مساحة القائمة من الحافة، وعرضها الأدنى، وارتفاع السطر، وتباعد العناصر، وهوامش البداية والنهاية، والخط وألوانه، والفاصل وسماكته ولونه وامتداده.
- For each theme, measure translucent and solid backgrounds where available, border color and width, corner radius, and shadow color, opacity, offset and spread. Also measure edge padding, minimum width, row height, item spacing, leading and trailing insets, typography and colors, and separator thickness, color and length.
- تُراجع حالات التحويم والتركيز والتعطيل، وعلامة الاختيار وسهم القائمة الفرعية وحجمهما وموضعهما، وإزاحة القائمة الفرعية وموضع فتحها عند حواف الشاشة. تحفظ القياسات بالبكسل الفعلي وبالوحدة المنطقية، وتراجع بمحاذاة عربية من اليمين لليسار وإنجليزية من اليسار لليمين.
- Review hover, focus and disabled states, checkmark and submenu chevron size and placement, submenu offset, and opening near screen edges. Record physical pixels and logical units, and check Arabic RTL and English LTR layouts.
- تُحذف أيقونات الأوامر الجانبية ويُحفظ عرض عمودها كما في ويندوز. تبدأ كل التسميات عند الإزاحة نفسها، وتُرسم علامات الحالة داخل العمود. تبقى أسهم القوائم الفرعية عند الحافة المقابلة.
- Suppress row action icons while preserving the measured Windows icon gutter. Align all labels at the same inset. Draw state indicators within the gutter and keep submenu chevrons at the opposite edge.

[قوائم Win32 | Win32 menus](https://learn.microsoft.com/en-us/windows/win32/menurc/using-menus) · [مشاركة الملفات في مستكشف ويندوز | File Explorer sharing](https://support.microsoft.com/en-us/windows/experience/connectivity-networking/file-sharing-over-a-network-in-windows)

## ترتيب الأوامر النهائي | Production command layout

تُرتّب الإجراءات الأصلية وفق هوية القائمة ومعرّفات الأوامر. تستخدم جميع الإجراءات النص العادي، والمعطّلة الرمادي، والفواصل الرفيعة. لا تُحقن أوامر غير متاحة. تحتفظ الإضافات المحلية والخارجية بوظائفها وحالاتها وتُدرج قبل الخصائص. تأتي وجهات النسخ والنقل، بما فيها العرض المنقسم، في مجموعة مشتركة مرتبة. تُطبّق التسميات المخصصة المترجمة على الإجراء نفسه أثناء فتح القائمة لتتطابق مع الإتاحة، ثم تُستعاد بعد الإغلاق.

Arrange original actions using the surface and stable command keys. All commands use ordinary text, disabled actions use the disabled foreground, and separators are thin. Never inject unavailable commands. Preserve optional and third-party actions and their states before Properties. Keep copy/move destinations, including the other split view, in a shared ordered group. Apply translated labels to the original action during presentation so accessibility agrees, then restore them on close. Native D/E/F2 surfaces retain their order, groups and callbacks.

## نطاق المكوّن والتحقق | Component scope and verification

- المقترح طبقة مظهر مشتركة داخل Winix Explorer والقوائم الفرعية، وسياسة ترتيب حسب معرّف القائمة تستفيد من معرّفات الأوامر الأصلية. يتيح ذلك التحقق من التسمية والإتاحة داخل القائمة مع بقاء الإجراء نفسه مستخدمًا في الشريط والاختصارات.
- The proposed component shares a menu style within Winix Explorer and its submenus, with ordering keyed by menu and existing action IDs. Labels and colors can be reviewed in the menu while the toolbar and shortcuts keep using the same underlying action.
- تُراجع قوائم Qt وKIO عند نقاط دمجها. تستثنى الطرفية C11 وعنوان النافذة F3. يستضيف التطبيق الحاوي F2. تُسجّل الفروق التي تتأثر بدعم الشفافية والظلال في Wayland وX11 أو بمنتقي الملفات الأصلي.
- Review Qt and KIO menus at their integration points. C11 and F3 are excluded. The embedding application owns F2. Record differences caused by Wayland and X11 compositing support or native file pickers.
- المقترح قياس نموذج أولي في A1–A3 وB1 يدويًا، ثم نشر المظهر المشترك وإكمال الجرد مع اختبار المفاتيح والتنقل في القوائم الفرعية وتفعيل الأوامر. تقارن اللقطات في الفاتح والغامق، وبمقياس 100% و125% على الأقل، مع أمثلة عربية وإنجليزية وحالات أجهزة وتحديد وتوفر مختلفة.
- The proposed pilot measures A1–A3 and B1 before extending the shared appearance and checking remaining entries. Verify keyboard navigation, submenus and action dispatch. Compare light and dark captures at 100% and 125% or higher, with Arabic and English examples and relevant device, selection and availability states.
