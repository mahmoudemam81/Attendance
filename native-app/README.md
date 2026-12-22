# Attendance — نسخة native Win32 (ويندوز 7 / 32-bit)

تطبيق سطح مكتب لتسجيل حضور العاملين والإجازات والأذونات، مبني بـ **C++ / Win32 + GDI+ + SQLite مدمج**.
ملف exe واحد، **بدون .NET وبدون أي runtime أو DLL خارجي** — يشتغل على ويندوز 7 build 7600 (RTOS/RTM) 32-bit وعلى ما بعده.

## ليه native؟
نسخة Electron كانت بترفض تشتغل على جهاز العمل (ويندوز 7 build 7600، 32-bit) بخطأ Chromium، ونسخة .NET كانت بترفض بـ `0xc000007b`.
الحل: exe native بالكامل، static CRT (`/MT`)، SQLite مترابط ساكن جوّه الملف.

## التشغيل
1. انسخ `Attendance.exe` في أي فولدر (فلاشة أو قرص).
2. شغّله — أول تشغيل بينشئ `data\attendance.db` جوّه نفس الفولدر (مجلد البيانات لازم يكون قابل للكتابة).
3. كل البيانات محلية في الملف ده. للنقل: انسخ الفولدر كله.

## البناء
### GitHub Actions (الطريقة المستخدمة)
الـworkflow: `.github/workflows/build-native-app.yml` — على `windows-latest`، MSVC، x86، `/MT`، Release.
بيبني، بيتحقق من الـPE (machine 0x14C، subsystem GUI، مفيش CLR header، imports من system DLLs بس)،
وبيشغّل التطبيق بـ `--screenshots` لتوليد صور الشاشات، وبعدها بيعمل commit للـexe في `dist/native/`.

### محليًا
افتح **x86 Native Tools Command Prompt for VS** في جذر الريبو وشغّل:

```
native-app\build.bat
```

الناتج: `dist\native\Attendance.exe`.

## هيكل الكود
```
native-app/
  src/app.h, app.cpp        أدوات عامة: UTF-8، تواريخ ISO، مسارات، تنسيق أرقام
  src/models.h, models.cpp  الكيانات والقيم النصية العربية الثابتة
  src/db.h, db.cpp          SQLite: المخطط، الاستعلامات، المعاملات
  src/business.h            واجهة قواعد العمل
  src/biz_rules.cpp         الحضور والإجازات والأذونات والأرصدة والمزامنة
  src/biz_reports.cpp       التقارير الخمسة + CSV + HTML للطباعة
  src/biz_backup.cpp        تصدير/استعادة JSON (نفس صيغة النسخة القديمة)
  src/ui.h, ui.cpp          إطار الواجهة: رسم GDI+، تابات، جداول، أزرار، حقول
  src/screens.cpp           الشاشات السبع (رسم + تفاعل)
  src/dialogs.cpp           القوائم المنسدلة ونوافذ الإدخال
  src/commands.cpp          أوامر الأزرار وربط الشاشات بالخدمات
  src/main.cpp              نقطة الدخول، نسخة واحدة، فتح قاعدة البيانات
  sqlite/sqlite3.c, .h      SQLite amalgamation (مدمج)
  app.manifest              dpiAware + Win7 compatibility
  build.bat                 بناء محلي بـ MSVC
```

## قاعدة البيانات
`data\attendance.db` — جداول: `Employees`, `EmployeeAnnualBalances`, `Attendance`, `Leaves`, `Permissions`, `AuditLog`, `Settings`
+ فهرس فريد على `(EmpId, AttDate)`، ومفاتيح خارجية، و`PRAGMA journal_mode=DELETE` و`synchronous=FULL` (مناسب للفلاشة).

## قواعد العمل المنفذة
- الراحة الأسبوعية (الجمعة/السبت) **إجراء صريح** بزر «تطبيق الراحة الأسبوعية»، مش كتابة صامتة عند فتح التاريخ.
- الحالة الافتراضية لليوم: جمعة/سبت → راحة أسبوعية، غير كده → حاضر.
- أيام الإجازة: المرضية أيام تقويمية، الاعتيادية والعارضة أيام عمل (الجمعة والسبت مستبعدين إلا لو فيه سجل حضور يدوي).
- منع عبور الإجازة لرأس السنة، ورفض الإجازة صفر أيام.
- الأرصدة: اعتيادي يدوي لكل سنة، عارضة 7 أيام ثابتة، المرضية لا تُخصم.
- الأذونات: 3 لكل عامل في الشهر الميلادي.
- المزامنة: حالة «إجازة»/«إذن» في الحضور تعمل/تحدّث السجل المرتبط بفحص الرصيد والحد، وأي حالة أخرى تلغي السجل المرتبط.
- الفشل الكامل: أي سطر يفشل في الفحص يرجّع الحفظ كله (transaction rollback).
- سجل عمليات لكل تعديل، وآخر 30 عملية في شاشة النسخ الاحتياطي.
- التقارير: CSV بترميز UTF-8 مع BOM ونهايات CRLF وكل خلية بين علامتي تنصيص، والطباعة عبر HTML في المتصفح (اطبع أو احفظ PDF).

## الثيمات
كل الألوان معرّفة في `src/theme.h` في مكان واحد، وفيه 3 ثيمات:
- `dark` — خلفية #1E252B وكروت #26303A وأكسنت #17A2B8 (الافتراضي في هذه النسخة).
- `high-contrast` — خلفية #E9EEF2 وكروت بيضاء وأكسنت #0F4C81.
- `slate` — خلفية #DFE6EC وهيدر #2C3E50 بنص أبيض وأكسنت #2E6DA4.

الاختيار وقت البناء: `/DATT_THEME_DEFAULT=0|1|2`، أو وقت التشغيل: `Attendance.exe --theme dark|high-contrast|slate`.

## أمان البيانات (فتح قاعدة موجودة)
- البرنامج **بيفتح** `data\attendance.db` لو موجود، ومبينشئه من جديد إلا لو مش موجود.
- كل عبارات المخطط `CREATE TABLE/INDEX/VIEW IF NOT EXISTS` — مفيش أي `DROP` أو `DELETE` أو إعادة إنشاء عند التشغيل.
- أي ترقية للمخطط **إضافية فقط**: إنشاء الجداول الناقصة، و`ALTER TABLE ADD COLUMN` للأعمدة الناقصة.
- أول تشغيل على قاعدة موجودة بياخد نسخة تلقائية في `data\backups\attendance-YYYYMMDD-HHMMSS.db` **مرة واحدة بس** (بيتسجل في `Settings.FirstRunBackupDone`).
- ملف تالف بيتحرك جانبًا باسم `attendance.db.corrupt-YYYYMMDD-HHMMSS` — مش بيتمسح.
- قبل أي «استعادة نسخة احتياطية» بيتاخد ملف أمان إضافي `data\backups\pre-restore-...db`.
- المسار الوحيد اللي بيستبدل البيانات هو «استعادة نسخة احتياطية» وبيحتاج تأكيد من المستخدم.

## ملاحظات
- `--screenshots <folder>`: وضع تشخيصي بيرسم الشاشات السبع كصور PNG من غير ما يفتح نافذة (يستخدم في البناء الآلي للتحقق البصري).
- الطباعة لـPDF تحتاج طابعة PDF على الجهاز (ويندوز 7 مفيهوش Microsoft Print to PDF).
