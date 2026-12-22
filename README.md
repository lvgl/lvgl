<p align="center">
  <a href="#features" title="What LVGL can do">Features</a> •
  <a href="#building-uis" title="The recommended way to build UIs">Building UIs</a> •
  <a href="#examples" title="C and XML examples">Examples</a> •
  <a href="#integration" title="How to add LVGL to your project">Integration</a> •
  <a href="#license" title="Licensing terms">License</a> •
  <a href="https://lvgl.io/docs/open/dev" title="Documentation">Docs</a> •
  <a href="https://forum.lvgl.io" title="Community forum">Forum</a> •
  <a href="https://blog.lvgl.io" title="News and articles">Blog</a>
  <img src="https://upload.wikimedia.org/wikipedia/commons/c/ca/1x1.png" alt="spacer" width="150px" height="1px">
  <b>EN</b> •
  <a href="./docs/README_zh.md">中文</a> •
  <a href="./docs/README_ja.md">日本語</a> •
  <a href="./docs/README_ko.md">한국어</a> •
  <a href="./docs/README_pt_BR.md">PT</a> •
  <a href="./docs/README_he.md">עברית</a>
</p>

<p align="center">
  <a href="https://lvgl.io"><img src="https://lvgl.io/github-assets/logo-colored.png" height="50" alt="LVGL" /></a>
</p>

<h1 align="center">Light and Versatile Graphics Library</h1>

<br/>
<br/>

<div align="center">
  <img src="https://github.com/user-attachments/assets/965e8b8b-d240-45ed-9744-bdd81785967d" height="220" alt="E-bike demo with vector graphics">
  &nbsp;
  <img src="https://github.com/user-attachments/assets/d83820ed-5448-494e-94c8-3ca1b4ddceb0" height="220" alt="ECG demo with animated 3D model">
</div>

<br/>
<br/>
<br/>

## Overview

**LVGL** is a free, open-source graphics library for building user interfaces on MCUs and MPUs across platforms and vendors.

**Building UIs:** [LVML (LVGL XML)](#building-uis) is the recommended way to build new LVGL UIs.
Use the LVGL Pro Editor for live previews or the [CLI](https://lvgl.io/docs/pro/cli) to create and validate projects.
You can export your UI as plain LVGL C code or load it from XML at runtime. You can also write UIs directly in C.

**Requirements:** The core library has no external dependencies. It runs on devices ranging from small MCUs
to multicore Linux-based MPUs with 3D support. A typical UI needs about 100 kB of RAM and 200–300 kB of flash,
plus a draw buffer. For partial rendering, start with a buffer that holds one-tenth of the screen.

**Wide adoption:** Chip vendors such as NXP, Espressif, and Renesas, RTOS projects such as Zephyr and NuttX,
and board manufacturers including Riverdi, Seeed Studio, VIEWE, and Elecrow have integrated LVGL.

**To get started**, browse the [examples](#examples), try a [PC simulator](https://lvgl.io/docs/open/dev/platforms/pc),
explore the [LVGL Pro Online Viewer](https://viewer.lvgl.io/), or ask your AI agent to [create and validate a UI](#building-uis).

## Features

**Free, Portable, and Scalable**
  - A portable C library compatible with C++ with no external dependencies.
  - Works with or without an RTOS. Build with Make, CMake, or simple file globbing.
  - Supports monochrome, e-paper, OLED, and TFT [displays](https://lvgl.io/docs/open/dev/main-modules/display), as well as monitors.
  - Distributed under the MIT license, so you can easily use it in commercial projects too.
  - A minimal configuration can fit in 32 kB of RAM and 128 kB of flash, plus memory for display buffers.
  - An operating system, external memory, and a GPU are optional.

**Widgets, Styles, Layouts, and More**
  - 30+ built-in [widgets](https://lvgl.io/docs/open/dev/widgets): Button, Label, Slider, Chart, Keyboard, Scale, Arc, Table, and many more.
  - Flexible [style system](https://lvgl.io/docs/open/dev/common-widget-features/styles) with 100+ style properties for customizing widget parts and states.
  - [Flexbox](https://lvgl.io/docs/open/dev/common-widget-features/layouts/flex) and [Grid](https://lvgl.io/docs/open/dev/common-widget-features/layouts/grid) layouts that automatically size and position widgets.
  - [Data bindings](https://lvgl.io/docs/open/dev/main-modules/data_binding) to easily connect the UI with the application.
  - Supported [input devices](https://lvgl.io/docs/open/dev/main-modules/indev) include mice, touchscreens, touchpads, keypads, keyboards, external buttons, and encoders.
  - [Multiple displays](https://lvgl.io/docs/open/dev/main-modules/display/overview#how-many-displays-can-lvgl-use).

**Rendering**
  - Built-in 2D rendering engine supporting basic shapes, gradients, anti-aliasing, opacity, smooth scrolling, box and drop shadows, image transformation, etc.
  - [Powerful 3D rendering engine](https://lvgl.io/docs/open/dev/libs/gltf) to show [glTF models](https://sketchfab.com/) with OpenGL.
  - Vector graphics, SVG, and Lottie support.
  - Text is rendered with UTF-8 encoding, supporting CJK, Thai, Hindi, Arabic, and Persian writing systems.
  - Hardware acceleration with VG-Lite, D/AVE 2D, NeoChrom, and OpenGL, among others.

<a id="building-uis"></a>

## Build UIs in XML with LVML

As projects grow, keeping screens consistent and reviewing changes can get harder in plain C.
LVML (LVGL XML) is the recommended way to build new LVGL UIs using [LVGL Pro](https://lvgl.io/pro).
LVML lets you define reusable components and validate your UI automatically. The Editor and CLI of LVGL Pro
empower you with these when building LVML UIs:

- **Editor with live preview:** Build reusable components and screens in XML and see changes as you type.
- **Data bindings, translations, animations, and tests:** Define them alongside your UI in XML.
- **AI and automation:** Use the [CLI](https://lvgl.io/docs/pro/cli) to validate UIs, capture screenshots, and run tests.
- **Figma import:** Import screens, styles, and images from your designs.
- **C export or runtime loading:** Export plain LVGL C code or load LVML files at runtime with LVGL Runtime.
  Runtime loading lets you update the UI without reflashing the firmware and adds about 60–70 kB of flash usage and a few kB of RAM.

<p align="center">
  <img height="500" alt="Building a UI in the LVGL Pro Editor with live preview" src="https://github.com/user-attachments/assets/8cef0f05-0ff1-4766-8dfd-1d15e47f181a" />
</p>

### Get started

- **Try it in your browser** at [viewer.lvgl.io](https://viewer.lvgl.io/) without installing anything.
- **Build with AI** by asking your agent to use the [LVGL Pro CLI](https://lvgl.io/docs/pro/cli).
  It runs with `npx -y -p node@24 -p @lvgl/lvglpro lvglpro <command>`, or install it from
  [npm](https://www.npmjs.com/package/@lvgl/lvglpro). Without an account it creates projects and
  validates up to 10 XML files, so agents can use it right away.
- **Work visually** with the [LVGL Pro Editor](https://lvgl.io/pro#download). See [licensing](#license) for details.
- **Migrate an existing C UI** with the [C-to-XML converter](https://lvgl.io/docs/pro/migration/from-c-code).
- **Explore [lvgl/lvgl_pro](https://github.com/lvgl/lvgl_pro)** for built-in widget schemas, examples, and tutorials.

## Examples

Browse more than 100 [C and XML examples](https://lvgl.io/docs/open/dev/examples) or try them interactively in the
[LVGL Pro Online Viewer](https://viewer.lvgl.io/).

Both examples below create a centered button. Clicking it calls `button_clicked_cb`.

<p align="center">
  <img width="311" height="232" alt="A centered button that prints when clicked" src="https://github.com/user-attachments/assets/5948b485-e3f7-4a63-bb21-984381417c4a" />
</p>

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

The LVML example references the same C callback shown on the left. Implement it in your application and
connect it to the XML project. The [LVGL Pro Editor](#building-uis) previews the UI and exports C code.
The [CLI](https://lvgl.io/docs/pro/cli) can validate the XML.

## Integration

LVGL comes with built-in drivers and is available through many package managers and RTOS integrations.
You can also [port it manually](#porting-manually).

### Pre-integrated

- **Chip vendors**: [ESP32 component](https://components.espressif.com/components/lvgl/lvgl), [NXP MCUXpresso component](https://www.nxp.com/design/software/embedded-software/lvgl-open-source-graphics-library:LITTLEVGL-OPEN-SOURCE-GRAPHICS-LIBRARY), [Renesas FSP](https://lvgl.io/docs/open/dev/hardware/chip_vendors/renesas), [STM32](https://lvgl.io/docs/open/dev/hardware/chip_vendors/stm32)

- **RTOSes**: [Zephyr](https://lvgl.io/docs/open/dev/platforms/rtos/zephyr), [NuttX](https://lvgl.io/docs/open/dev/platforms/rtos/nuttx), [RT-Thread](https://lvgl.io/docs/open/dev/platforms/rtos/rt-thread)

- **Frameworks**: [Arduino](https://lvgl.io/docs/open/dev/platforms/frameworks/arduino), [PlatformIO](https://registry.platformio.org/libraries/lvgl/lvgl), [CMSIS-Pack](https://lvgl.io/docs/open/dev/integration/overview)

- **Board manufacturers**: [Seeed Studio](https://www.seeedstudio.com), [Elecrow](https://www.elecrow.com/display/esp-hmi-display.html), [Riverdi](https://lvgl.io/docs/open/dev/hardware/boards/riverdi), [VIEWE](https://lvgl.io/docs/open/dev/hardware/boards/viewe), and [many more](https://lvgl.io/boards)

### Built-in drivers
LVGL ships with ready-to-use drivers, so on common platforms you don't have to write display and input handling yourself:

- **Simulator / desktop**: [SDL](https://lvgl.io/docs/open/dev/platforms/pc/sdl), X11, and [Wayland](https://lvgl.io/docs/open/dev/platforms/embedded_linux/drivers/wayland) windows to develop and preview your UI on a PC.
- **Display controllers**: Generic MIPI-DBI/SPI LCDs ([ILI9341](https://lvgl.io/docs/open/dev/hardware/external_display_controllers/ili9341), ST7789, and similar), plus vendor controllers like ST's [LTDC](https://lvgl.io/docs/open/dev/hardware/chip_vendors/stm32/st_ltdc) and NXP's [eLCDIF](https://lvgl.io/docs/open/dev/hardware/chip_vendors/nxp/nxp_elcdif).
- **Embedded Linux**: framebuffer (fbdev), DRM/KMS, Wayland, and `libinput`/`evdev` for touch and pointer input. Learn more [here](https://lvgl.io/docs/open/dev/platforms/embedded_linux).
- **GPU / accelerators**: VG-Lite, NXP PXP, Think Silicon NemaGFX, Arm-2D, and [OpenGL ES](https://lvgl.io/docs/open/dev/hardware/gpu/opengles).

See the full list and setup guides in the [Integration docs](https://lvgl.io/docs/open/dev/integration).

### In LVGL Pro

Use LVGL Pro to create a UI-only, VS Code, Zephyr, or Linux project with a single click.

<img width="600" alt="Project templates in LVGL Pro" src="https://github.com/user-attachments/assets/5aadb850-6b40-49d1-ba96-2296041c7e27" />

### Porting manually

Add the LVGL sources to your build. Copy `lvgl/lv_conf_template.h` to `lv_conf.h` next to the `lvgl` directory,
change the first `#if 0` to `#if 1`, and adjust the settings for your hardware.
You can also [configure LVGL](https://lvgl.io/docs/open/dev/integration/configuration) with Kconfig.

This example assumes a 320 × 240 RGB565 display. Supply the hardware initialization, timing, and touch functions
and coordinates for your board, and implement the pixel transfer in `my_flush_cb`.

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

## Contributing

You can contribute by sharing your project, writing examples, improving the documentation, fixing bugs,
or hosting a project under the LVGL organization.

For a detailed description of contribution opportunities, visit the [Contributing](https://lvgl.io/docs/open/dev/contributing)
section of the documentation.

Hundreds of people have contributed to LVGL. Join us! 🙂

## License

The LVGL library is distributed under the **MIT license**, so you can use it freely in both
open-source and commercial products with no royalties. See [`LICENCE.txt`](LICENCE.txt).

All third-party libraries bundled with LVGL are released under MIT-compatible licenses too,
so you can use LVGL and its dependencies with confidence.

The [LVGL Pro Editor and CLI](https://lvgl.io/pro) are licensed separately.

- The **Community** license is free for non-commercial use and evaluation. Daily limits apply to CLI commands under this license. No login is needed in the CLI to validate up to 10 files.
- **Commercial use** requires a paid LVGL Pro license. See [plans and pricing](https://lvgl.io/pro/pricing).
