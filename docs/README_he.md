<p align="center">
  <a href="#features" title="What LVGL can do">תכונות</a> •
  <a href="#building-uis" title="The recommended way to build UIs">בניית ממשקי משתמש</a> •
  <a href="#examples" title="C and XML examples">דוגמאות</a> •
  <a href="#integration" title="How to add LVGL to your project">שילוב</a> •
  <a href="#license" title="Licensing terms">רישיון</a> •
  <a href="https://lvgl.io/docs/open/dev" title="Documentation">תיעוד</a> •
  <a href="https://forum.lvgl.io" title="Community forum">פורום</a> •
  <a href="https://blog.lvgl.io" title="News and articles">בלוג</a>
  <img src="https://upload.wikimedia.org/wikipedia/commons/c/ca/1x1.png" alt="spacer" width="150px" height="1px">
  <a href="../README.md">EN</a> •
  <a href="./README_zh.md">中文</a> •
  <a href="./README_ja.md">日本語</a> •
  <a href="./README_ko.md">한국어</a> •
  <a href="./README_pt_BR.md">PT</a> •
  <b>עברית</b>
</p>

<p align="center">
  <a href="https://lvgl.io"><img src="https://lvgl.io/github-assets/logo-colored.png" height="50" alt="LVGL" /></a>
</p>

<h1 align="center">ספריית גרפיקה קלה ורב-תכליתית</h1>

<br/>
<br/>

<div align="center">
  <img src="https://github.com/user-attachments/assets/965e8b8b-d240-45ed-9744-bdd81785967d" height="220" alt="הדגמת אופניים חשמליים עם גרפיקה וקטורית">
  &nbsp;
  <img src="https://github.com/user-attachments/assets/d83820ed-5448-494e-94c8-3ca1b4ddceb0" height="220" alt="הדגמת ECG עם מודל תלת-ממדי מונפש">
</div>

<br/>
<br/>
<br/>

<div dir="rtl">

## סקירה כללית

**LVGL** היא ספריית גרפיקה חופשית וקוד פתוח לבניית ממשקי משתמש על גבי MCU ו-MPU, בכל פלטפורמה ומכל יצרן.

**בניית ממשקי משתמש:** [LVML (LVGL XML)](#building-uis) היא הדרך המומלצת לבנות ממשקי משתמש חדשים של LVGL.
השתמשו בעורך LVGL Pro לתצוגה מקדימה חיה, או ב-[CLI](https://lvgl.io/docs/pro/cli) כדי ליצור ולאמת פרויקטים.
תוכלו לייצא את ממשק המשתמש כקוד C רגיל של LVGL או לטעון אותו מ-XML בזמן ריצה. ניתן גם לכתוב ממשקי משתמש ישירות ב-C.

**דרישות:** לספריית הליבה אין תלויות חיצוניות. היא רצה על התקנים החל מ-MCU קטנים
ועד MPU מרובי-ליבות מבוססי Linux עם תמיכה בתלת-ממד. ממשק משתמש טיפוסי צריך כ-100 kB של RAM וכ-200–300 kB של flash,
ובנוסף באפר ציור. עבור רינדור חלקי, התחילו עם באפר שמכיל עשירית מהמסך.

**אימוץ נרחב:** יצרני שבבים כמו NXP, Espressif ו-Renesas, פרויקטי RTOS כמו Zephyr ו-NuttX,
ויצרני לוחות כמו Riverdi, Seeed Studio, VIEWE ו-Elecrow שילבו את LVGL.

**כדי להתחיל**, עיינו ב[דוגמאות](#examples), נסו [סימולטור PC](https://lvgl.io/docs/open/dev/platforms/pc),
חקרו את [המציג המקוון של LVGL Pro](https://viewer.lvgl.io/), או בקשו מסוכן ה-AI שלכם [ליצור ולאמת ממשק משתמש](#building-uis).

<a id="features"></a>
## תכונות

**חופשית, ניידת וניתנת להרחבה**
  - ספריית C ניידת, תואמת C++, ללא תלויות חיצוניות.
  - עובדת עם RTOS או בלעדיו. ניתן לבנות עם Make, עם CMake או עם globbing פשוט של קבצים.
  - תומכת ב[תצוגות](https://lvgl.io/docs/open/dev/main-modules/display) מונוכרום, e-paper, OLED ו-TFT, וגם במסכים.
  - מופצת תחת רישיון MIT, כך שתוכלו להשתמש בה בקלות גם בפרויקטים מסחריים.
  - תצורה מינימלית יכולה להסתפק ב-32 kB של RAM וב-128 kB של flash, ובנוסף זיכרון עבור באפרי התצוגה.
  - מערכת הפעלה, זיכרון חיצוני ו-GPU הם אופציונליים.

**רכיבי ממשק, סגנונות, פריסות ועוד**
  - יותר מ-30 [רכיבי ממשק](https://lvgl.io/docs/open/dev/widgets) מובנים: Button, Label, Slider, Chart, Keyboard, Scale, Arc, Table ועוד רבים.
  - [מערכת סגנונות](https://lvgl.io/docs/open/dev/common-widget-features/styles) גמישה עם יותר מ-100 מאפייני סגנון להתאמה אישית של החלקים והמצבים של רכיבי הממשק.
  - פריסות [Flexbox](https://lvgl.io/docs/open/dev/common-widget-features/layouts/flex) ו-[Grid](https://lvgl.io/docs/open/dev/common-widget-features/layouts/grid) שקובעות באופן אוטומטי את הגודל והמיקום של רכיבי הממשק.
  - [קישורי נתונים](https://lvgl.io/docs/open/dev/main-modules/data_binding) לחיבור קל של ממשק המשתמש עם היישום.
  - [התקני הקלט](https://lvgl.io/docs/open/dev/main-modules/indev) הנתמכים כוללים עכברים, מסכי מגע, משטחי מגע, לוחות מקשים, מקלדות, לחצנים חיצוניים ו-Encoders.
  - [תצוגות מרובות](https://lvgl.io/docs/open/dev/main-modules/display/overview#how-many-displays-can-lvgl-use).

**רינדור**
  - מנוע רינדור דו-ממדי מובנה התומך בצורות בסיסיות, מעברי צבע, החלקת קצוות, שקיפות, גלילה חלקה, צללי תיבה וצללים מוטלים, טרנספורמציה של תמונות וכו'.
  - [מנוע רינדור תלת-ממדי עוצמתי](https://lvgl.io/docs/open/dev/libs/gltf) להצגת [מודלים של glTF](https://sketchfab.com/) עם OpenGL.
  - תמיכה בגרפיקה וקטורית, ב-SVG וב-Lottie.
  - הטקסט מרונדר בקידוד UTF-8, עם תמיכה במערכות הכתיבה CJK, תאית, הינדי, ערבית ופרסית.
  - האצת חומרה עם VG-Lite, D/AVE 2D, NeoChrom ו-OpenGL, בין היתר.

<a id="building-uis"></a>

## בניית ממשקי משתמש ב-XML עם LVML

ככל שפרויקטים גדלים, שמירה על עקביות בין המסכים וסקירת שינויים עלולות להיות קשות יותר ב-C רגיל.
LVML (LVGL XML) היא הדרך המומלצת לבנות ממשקי משתמש חדשים של LVGL באמצעות [LVGL Pro](https://lvgl.io/pro).
LVML מאפשרת להגדיר רכיבים לשימוש חוזר ולאמת את ממשק המשתמש באופן אוטומטי. העורך וה-CLI של LVGL Pro
נותנים לכם את היכולות הבאות בבניית ממשקי LVML:

- **עורך עם תצוגה מקדימה חיה:** בנו רכיבים ומסכים לשימוש חוזר ב-XML וראו את השינויים תוך כדי הקלדה.
- **קישורי נתונים, תרגומים, אנימציות ובדיקות:** הגדירו אותם לצד ממשק המשתמש ב-XML.
- **AI ואוטומציה:** השתמשו ב-[CLI](https://lvgl.io/docs/pro/cli) כדי לאמת ממשקי משתמש, לצלם צילומי מסך ולהריץ בדיקות.
- **ייבוא מ-Figma:** ייבאו מסכים, סגנונות ותמונות מהעיצובים שלכם.
- **ייצוא ל-C או טעינה בזמן ריצה:** ייצאו קוד C רגיל של LVGL או טענו קובצי LVML בזמן ריצה עם LVGL Runtime.
  טעינה בזמן ריצה מאפשרת לעדכן את ממשק המשתמש בלי לצרוב מחדש את הקושחה, ומוסיפה כ-60–70 kB לשימוש ב-flash וכמה kB של RAM.

<p align="center">
  <img height="500" alt="בניית ממשק משתמש בעורך LVGL Pro עם תצוגה מקדימה חיה" src="https://github.com/user-attachments/assets/8cef0f05-0ff1-4766-8dfd-1d15e47f181a" />
</p>

### איך להתחיל

- **נסו אותו בדפדפן** בכתובת [viewer.lvgl.io](https://viewer.lvgl.io/) ללא צורך בהתקנה.
- **בנו עם AI** על ידי כך שתבקשו מהסוכן שלכם להשתמש ב-[LVGL Pro CLI](https://lvgl.io/docs/pro/cli).
  הוא רץ עם `npx -y -p node@24 -p @lvgl/lvglpro lvglpro <command>`, או שתוכלו להתקין אותו
  מ-[npm](https://www.npmjs.com/package/@lvgl/lvglpro). ללא חשבון הוא יוצר פרויקטים
  ומאמת עד 10 קובצי XML, כך שסוכנים יכולים להשתמש בו מיד.
- **עבדו באופן חזותי** עם [עורך LVGL Pro](https://lvgl.io/pro#download). ראו [רישוי](#license) לפרטים.
- **העבירו ממשק משתמש קיים מ-C** באמצעות [ממיר C ל-XML](https://lvgl.io/docs/pro/migration/from-c-code).
- **עיינו ב-[lvgl/lvgl_pro](https://github.com/lvgl/lvgl_pro)** לסכמות של רכיבי הממשק המובנים, לדוגמאות ולמדריכים.

<a id="examples"></a>
## דוגמאות

עיינו ביותר מ-100 [דוגמאות C ו-XML](https://lvgl.io/docs/open/dev/examples) או נסו אותן באופן אינטראקטיבי
ב[מציג המקוון של LVGL Pro](https://viewer.lvgl.io/).

שתי הדוגמאות שלהלן יוצרות לחצן ממורכז. לחיצה עליו קוראת ל-`button_clicked_cb`.

<p align="center">
  <img width="311" height="232" alt="לחצן ממורכז שמדפיס בעת לחיצה" src="https://github.com/user-attachments/assets/5948b485-e3f7-4a63-bb21-984381417c4a" />
</p>

</div>

<!-- GitHub renders fenced code blocks inside table cells, so this shows C and XML side by side. -->
<table>
<tr>
<th>C</th>
<th>LVML (XML)</th>
</tr>
<tr>
<td width="50%">

```c
static void button_clicked_cb(lv_event_t * e)
{
    printf("Clicked\n");
}

/* ... */

lv_obj_t * button = lv_button_create(lv_screen_active());
lv_obj_center(button);
lv_obj_add_event_cb(button, button_clicked_cb,
                    LV_EVENT_CLICKED, NULL);

lv_obj_t * label = lv_label_create(button);
lv_label_set_text(label, "Hello from LVGL!");
lv_obj_center(label);
```

</td>
<td width="50%">

```xml
<screen>
  <view>
    <lv_button align="center">
      <event_cb callback="button_clicked_cb" trigger="clicked" />
      <lv_label text="Hello from LVGL!" />
    </lv_button>
  </view>
</screen>
```

</td>
</tr>
</table>

<div dir="rtl">

דוגמת ה-LVML מפנה לאותה פונקציית callback ב-C שמוצגת משמאל. ממשו אותה ביישום שלכם וחברו אותה
לפרויקט ה-XML. [עורך LVGL Pro](#building-uis) מציג תצוגה מקדימה של ממשק המשתמש ומייצא קוד C.
ה-[CLI](https://lvgl.io/docs/pro/cli) יכול לאמת את ה-XML.

<a id="integration"></a>
## שילוב

LVGL מגיעה עם מנהלי התקנים מובנים, וזמינה דרך מנהלי חבילות רבים ושילובים רבים ב-RTOS.
תוכלו גם [להסב אותה באופן ידני](#porting-manually).

### משולבת מראש

- **יצרני שבבים**: [ESP32 component](https://components.espressif.com/components/lvgl/lvgl), [NXP MCUXpresso component](https://www.nxp.com/design/software/embedded-software/lvgl-open-source-graphics-library:LITTLEVGL-OPEN-SOURCE-GRAPHICS-LIBRARY), [Renesas FSP](https://lvgl.io/docs/open/dev/hardware/chip_vendors/renesas), [STM32](https://lvgl.io/docs/open/dev/hardware/chip_vendors/stm32)

- **מערכות RTOS**: [Zephyr](https://lvgl.io/docs/open/dev/platforms/rtos/zephyr), [NuttX](https://lvgl.io/docs/open/dev/platforms/rtos/nuttx), [RT-Thread](https://lvgl.io/docs/open/dev/platforms/rtos/rt-thread)

- **מסגרות עבודה**: [Arduino](https://lvgl.io/docs/open/dev/platforms/frameworks/arduino), [PlatformIO](https://registry.platformio.org/libraries/lvgl/lvgl), [CMSIS-Pack](https://lvgl.io/docs/open/dev/integration/overview)

- **יצרני לוחות**: [Seeed Studio](https://www.seeedstudio.com), [Elecrow](https://www.elecrow.com/display/esp-hmi-display.html), [Riverdi](https://lvgl.io/docs/open/dev/hardware/boards/riverdi), [VIEWE](https://lvgl.io/docs/open/dev/hardware/boards/viewe), ו[עוד רבים](https://lvgl.io/boards)

### מנהלי התקנים מובנים
LVGL מגיעה עם מנהלי התקנים מוכנים לשימוש, כך שבפלטפורמות נפוצות אינכם צריכים לכתוב בעצמכם את הטיפול בתצוגה ובקלט:

- **סימולטור / שולחני**: חלונות [SDL](https://lvgl.io/docs/open/dev/platforms/pc/sdl), X11 ו-[Wayland](https://lvgl.io/docs/open/dev/platforms/embedded_linux/drivers/wayland) לפיתוח ולתצוגה מקדימה של ממשק המשתמש שלכם ב-PC.
- **בקרי תצוגה**: מסכי LCD גנריים מסוג MIPI-DBI/SPI ([ILI9341](https://lvgl.io/docs/open/dev/hardware/external_display_controllers/ili9341), ST7789 ודומים), בתוספת בקרים של יצרנים כמו [LTDC](https://lvgl.io/docs/open/dev/hardware/chip_vendors/stm32/st_ltdc) של ST ו-[eLCDIF](https://lvgl.io/docs/open/dev/hardware/chip_vendors/nxp/nxp_elcdif) של NXP.
- **Linux מוטמע**: framebuffer (fbdev), DRM/KMS, Wayland, ו-`libinput`/`evdev` עבור קלט מגע ומצביע. למדו עוד [כאן](https://lvgl.io/docs/open/dev/platforms/embedded_linux).
- **GPU / מאיצים**: VG-Lite, NXP PXP, Think Silicon NemaGFX, Arm-2D ו-[OpenGL ES](https://lvgl.io/docs/open/dev/hardware/gpu/opengles).

ראו את הרשימה המלאה ואת מדריכי ההגדרה ב[תיעוד השילוב](https://lvgl.io/docs/open/dev/integration).

### ב-LVGL Pro

השתמשו ב-LVGL Pro כדי ליצור פרויקט של ממשק משתמש בלבד, VS Code, Zephyr או Linux בלחיצה אחת.

<img width="600" alt="תבניות פרויקט ב-LVGL Pro" src="https://github.com/user-attachments/assets/5aadb850-6b40-49d1-ba96-2296041c7e27" />

<a id="porting-manually"></a>
### הסבה ידנית

הוסיפו את קובצי המקור של LVGL לבנייה שלכם. העתיקו את `lvgl/lv_conf_template.h` אל `lv_conf.h` לצד התיקייה `lvgl`,
שנו את `#if 0` הראשון ל-`#if 1`, והתאימו את ההגדרות לחומרה שלכם.
תוכלו גם [להגדיר את LVGL](https://lvgl.io/docs/open/dev/integration/configuration) עם Kconfig.

דוגמה זו מניחה תצוגת RGB565 בגודל 320 × 240. ספקו את פונקציות אתחול החומרה, התזמון והמגע
ואת הקואורדינטות עבור הלוח שלכם, וממשו את העברת הפיקסלים ב-`my_flush_cb`.

</div>

```c
#include "lvgl/lvgl.h"

#define TFT_HOR_RES 320
#define TFT_VER_RES 240

static uint32_t my_tick_cb(void)
{
    return my_get_millisec();
}

static void my_flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    /* Transfer px_map to the display region specified by area.
     * For asynchronous transfers, call lv_display_flush_ready()
     * from the completion callback instead of calling it here. */
    lv_display_flush_ready(disp);
}

static void my_touch_read_cb(lv_indev_t * indev, lv_indev_data_t * data)
{
   if(my_touch_is_pressed()) {
       data->point.x = touchpad_x;
       data->point.y = touchpad_y;
       data->state = LV_INDEV_STATE_PRESSED;
   } else {
       data->state = LV_INDEV_STATE_RELEASED;
   }
}

int main(void)
{
    my_hardware_init();

    /* Initialize LVGL */
    lv_init();

    /* Set millisecond-based tick source for LVGL so that it can track time. */
    lv_tick_set_cb(my_tick_cb);

    /* Create a display where screens and widgets can be added */
    lv_display_t * display = lv_display_create(TFT_HOR_RES, TFT_VER_RES);

    /* Use a partial draw buffer for one-tenth of the screen in RGB565. */
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    static uint8_t buf[TFT_HOR_RES * TFT_VER_RES / 10 * 2]; /* x2 because of 16-bit color depth */
    lv_display_set_buffers(display, buf, NULL, sizeof(buf), LV_DISPLAY_RENDER_MODE_PARTIAL);

    /* Add a callback that can flush the content from `buf` when it has been rendered */
    lv_display_set_flush_cb(display, my_flush_cb);

    /* Create an input device for touch handling */
    lv_indev_t * indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, my_touch_read_cb);

    /* Create the UI. */
    lv_obj_t * label = lv_label_create(lv_screen_active());
    lv_label_set_text(label, "Hello world");
    lv_obj_center(label);

    /* Execute the LVGL-related tasks in a loop */
    while(1) {
        lv_timer_handler();
        my_sleep_ms(5);         /* Wait a little to let the system breathe */
    }
}
```

<div dir="rtl">

## תרומה

תוכלו לתרום על ידי שיתוף הפרויקט שלכם, כתיבת דוגמאות, שיפור התיעוד, תיקון באגים,
או אירוח פרויקט תחת ארגון LVGL.

לתיאור מפורט של הזדמנויות התרומה, בקרו בסעיף [תרומה](https://lvgl.io/docs/open/dev/contributing)
בתיעוד.

מאות אנשים כבר תרמו ל-LVGL. הצטרפו אלינו! 🙂

<a id="license"></a>
## רישיון

ספריית LVGL מופצת תחת **רישיון MIT**, כך שתוכלו להשתמש בה בחופשיות גם במוצרים
בקוד פתוח וגם במוצרים מסחריים ללא תמלוגים. ראו [`LICENCE.txt`](../LICENCE.txt).

כל ספריות הצד השלישי המצורפות ל-LVGL משוחררות אף הן תחת רישיונות תואמי MIT,
כך שתוכלו להשתמש ב-LVGL ובתלויות שלה בביטחון מלא.

[העורך וה-CLI של LVGL Pro](https://lvgl.io/pro) מגיעים עם רישוי נפרד.

- רישיון ה-**Community** חופשי לשימוש לא מסחרי ולהערכה. תחת רישיון זה חלות מגבלות יומיות על פקודות CLI. אין צורך בהתחברות ב-CLI כדי לאמת עד 10 קבצים.
- **שימוש מסחרי** מחייב רישיון LVGL Pro בתשלום. ראו [תוכניות ותמחור](https://lvgl.io/pro/pricing).

</div>
