<p align="center">
  <a href="https://lvgl.io/docs" title="Documentation">文档</a> •
  <a href="https://forum.lvgl.io" title="Community forum">论坛</a> •
  <a href="https://blog.lvgl.io" title="News and articles">博客</a> •
  <a href="https://lvgl.io/services" title="Professional services">服务</a>
  <img src="https://upload.wikimedia.org/wikipedia/commons/c/ca/1x1.png" alt="spacer" width="250px" height="1px">
  <a href="../README.md">EN</a> •
  <b>中文</b> •
  <a href="./README_ja.md">日本語</a> •
  <a href="./README_ko.md">한국어</a> •
  <a href="./README_pt_BR.md">PT</a> •
  <a href="./README_he.md">עברית</a>
</p>

<p align="center">
  <a href="https://lvgl.io"><img src="https://lvgl.io/github-assets/logo-colored.png" height=50px/></a>
  <h1 align="center">轻量级多功能图形库</h1>
</p>

<br/>
<br/>

<div align="center">
  <img src="https://github.com/user-attachments/assets/965e8b8b-d240-45ed-9744-bdd81785967d" height="220" alt="采用矢量图形的电动自行车演示">
  &nbsp;
  <img src="https://github.com/user-attachments/assets/d83820ed-5448-494e-94c8-3ca1b4ddceb0" height="220" alt="带动画 3D 模型的心电图演示">
</div>

<br/>
<br/>
<br/>

<p align="center">
  <a href="#overview" title="What LVGL is">概述</a> •
  <a href="#features" title="What LVGL can do">功能特性</a> •
  <a href="#build-uis-with-xml" title="The recommended way to build UIs">LVML (XML)</a> •
  <a href="#examples" title="C and XML examples">示例</a> •
  <a href="#integration" title="How to add LVGL to your project">集成</a> •
  <a href="#contributing" title="How to get involved">参与贡献</a> •
  <a href="#license" title="Licensing terms">许可证</a>
</p>

<a id="overview"></a>
## 概述

**LVGL** 是一个免费的开源 UI 库，让你能够为任何厂商、任何平台上的任何 MCU 和 MPU 创建图形用户界面。它也是 [LVML](#build-uis-with-xml) 的基础，LVML 是用 XML 构建 LVGL UI 的现代声明式方式。

**需求条件**：LVGL 没有任何外部依赖，因此可以轻松编译到任何现代目标平台，从小型 MCU 到支持 3D 的多核 Linux MPU 皆可。对于*典型*的 UI，你只需要约 100kB RAM、约 200–300kB flash，以及相当于屏幕 1/10 大小的缓冲区用于渲染。

**广泛采用**：芯片厂商（如 NXP、Espressif、Renesas 等）、RTOS 项目（Zephyr、NuttX 等）以及开发板制造商（Riverdi、Seeed Studio、VIEWE、Elecrow 等）都已经集成了 LVGL。如果一块开发板带有显示屏，那么厂商很可能也提供了 LVGL 支持。

**构建 UI**：你可以直接用 C 构建 UI，但对于新的 UI，我们推荐使用 [LVML](#build-uis-with-xml)（LVGL XML）。LVML UI 更短、更易于审查，并且可以由你或 AI 智能体自动进行验证、截图和测试。

**开始上手**，可以浏览[示例](#examples)、启动一个[模拟器项目](https://lvgl.io/docs/open/platforms/pc)、探索 LVGL Pro 的 [Online Viewer](https://viewer.lvgl.io/)，或者深入阅读我们面向 AI 就绪的[文档](https://lvgl.io/docs/open)。只需点击 [**Ask AI**](https://lvgl.io/docs/open)，即可尽情提问！

<a id="features"></a>
## 功能特性

**免费、可移植、可扩展**
  - 完全可移植的 C（兼容 C++）库，没有任何外部依赖。
  - 可为任何 MCU 或 MPU、任何 (RT)OS 编译。支持 Make、CMake 以及简单的通配（globbing）。
  - 支持单色屏、ePaper、OLED、TFT 显示屏，甚至显示器。[显示屏](https://lvgl.io/docs/open/main-modules/display)
  - 基于 MIT 许可证发布，因此你也可以轻松将其用于商业项目。
  - 最低仅需 32kB RAM 和 128kB Flash、一个帧缓冲区，以及至少屏幕 1/10 大小的缓冲区用于渲染。
  - 支持 OS、外部内存和 GPU，但并非必需。

**控件、样式、布局及更多**
  - 30 多种内置[控件](https://lvgl.io/docs/open/widgets)：Button、Label、Slider、Chart、Keyboard、Meter、Arc、Table 等等。
  - 灵活的[样式系统](https://lvgl.io/docs/open/common-widget-features/styles)，拥有 100 多个样式属性，可在任何状态下定制控件的任何部分。
  - 类似 [Flexbox](https://lvgl.io/docs/open/common-widget-features/layouts/flex) 和 [Grid](https://lvgl.io/docs/open/common-widget-features/layouts/grid) 的布局引擎，可自动地响应式调整控件的尺寸和位置。
  - [数据绑定](https://lvgl.io/docs/open/main-modules/data_binding)，可轻松将 UI 与应用程序连接起来。
  - 支持鼠标、触摸板、小键盘、键盘、外部按钮、编码器等[输入设备](https://lvgl.io/docs/open/main-modules/indev)。
  - 支持[多显示屏](https://lvgl.io/docs/open/main-modules/display/overview#how-many-displays-can-lvgl-use)。

**渲染**
  - 内置 2D 渲染引擎，支持基本形状、渐变、抗锯齿、不透明度、平滑滚动、盒子阴影和投影阴影、图像变换等。
  - [强大的 3D 渲染引擎](https://lvgl.io/docs/open/libs/gltf)，可通过 OpenGL 展示 [glTF 模型](https://sketchfab.com/)。
  - 支持矢量图形、SVG 和 Lottie。
  - 文本采用 UTF-8 编码渲染，支持 CJK、泰文、印地文、阿拉伯文和波斯文书写系统。
  - 内置对 VG-Lite、Dave2D、NeoChrome、OpenGL 等 GPU 的支持。

<a id="build-uis-with-xml"></a>
## 使用 LVML 以 XML 构建 UI

LVGL 是基础，但随着项目变大，用 C 编写的 UI 会变得冗长、难以审查，也难以保持一致。用 LVML（LVGL 的 XML 语言）编写的 UI 始终简短易读，并且可以由工具检查。因此我们推荐使用 [LVGL Pro](https://lvgl.io/pro)，以 LVML 开始构建新的 UI。

你将获得：
  - **带实时预览的 Editor**：用 XML 构建可复用的组件和屏幕，边输入边查看结果。
  - **绑定、翻译、动画、测试**：全部描述在同一组 XML 文件中。
  - **Figma 导入**：从你的设计中导入屏幕、样式和图片。
  - **AI 就绪**：AI 智能体可以通过 [CLI](https://lvgl.io/docs/pro/cli) 验证、截图和测试 UI，并通过 [MCP 服务器](https://lvgl.io/docs/pro/ai)从最新文档中获取答案。
  - **纯 C 或运行时加载**：导出纯粹的 LVGL C 代码，或者使用 LVGL Runtime 在运行时加载 LVML（`.xml`）文件，无需更新固件即可更新 UI，只需额外 60-70 kB Flash 和几 kB RAM。

<p align="center">
  <img height="500" alt="在 LVGL Pro 编辑器中构建 UI 并实时预览" src="https://github.com/user-attachments/assets/8cef0f05-0ff1-4766-8dfd-1d15e47f181a" />
</p>

**快速开始**
  - 在浏览器中通过 [viewer.lvgl.io](https://viewer.lvgl.io) 试用，无需安装任何东西。
  - [下载 Editor](https://lvgl.io/pro#download) 并安装 [CLI](https://lvgl.io/docs/pro/cli)。两者在 Community 许可证下均可免费用于非商业用途。
  - 使用[转换器](https://lvgl.io/docs/pro/migration/from-c-code)将现有的 C UI 迁移到 XML。
  - 在 [lvgl/lvgl_pro](https://github.com/lvgl/lvgl_pro) 中查看每个内置控件的 XML schema、示例和教程。

<a id="examples"></a>
## 示例

你可以在 https://lvgl.io/docs/open/examples 查看 100 多个 C 和 XML 示例

LVGL Pro 的 [Online Viewer](https://viewer.lvgl.io/) 还包含许多教程以及这些相同的示例，你可以进行交互式体验。

作为预告，下面是用 C 和 LVML（XML）编写的同一个简单 UI：

<p align="center">
  <img width="311" height="232" alt="一个居中的按钮，点击时会打印" src="https://github.com/user-attachments/assets/5948b485-e3f7-4a63-bb21-984381417c4a" />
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
```

</td>
<td width="50%">

```xml
<screen>
  <view>
    <lv_button align="center">
      <event_cb callback="button_clicked_cb" />
      <lv_label text="Hello from LVGL!" />
    </lv_button>
  </view>
</screen>
```

</td>
</tr>
</table>

上面的 LVML 代码正是你在 [LVGL Pro](#build-uis-with-xml) 中编写的内容。Editor 会显示实时预览，并为你导出 C 代码。

<a id="integration"></a>
## 集成

LVGL 没有任何外部依赖，因此可以轻松地为任何设备编译。它自带内置驱动，可在众多包管理器和 RTOS 中获取，也很容易移植到任何新设备上。

### 预集成

- **芯片厂商**：[ESP32](https://components.espressif.com/components/lvgl/lvgl)、[NXP MCUXpresso 组件](https://www.nxp.com/design/software/embedded-software/lvgl-open-source-graphics-library:LITTLEVGL-OPEN-SOURCE-GRAPHICS-LIBRARY)、[Renesas FSP](https://lvgl.io/docs/open/integration/chip_vendors/renesas)、[STM32](https://lvgl.io/docs/open/integration/chip_vendors/stm32)

- **RTOS**：[Zephyr](https://lvgl.io/docs/open/integration/rtos/zephyr)、[NuttX](https://lvgl.io/docs/open/integration/rtos/nuttx)、[RT-Thread](https://lvgl.io/docs/open/integration/rtos/rt-thread)

- **框架**：[Arduino](https://lvgl.io/docs/open/integration/frameworks/arduino)、[PlatformIO](https://registry.platformio.org/libraries/lvgl/lvgl)、[CMSIS-Pack](https://lvgl.io/docs/open/integration/framework/cmsis-pack)

- **开发板制造商**：[Seeed Studio](https://www.seeedstudio.com)、[Elecrow](https://www.elecrow.com/display/esp-hmi-display.html)、[Riverdi](https://lvgl.io/docs/open/hardware/boards/manufacturers/riverdi)、[VIEWE](https://lvgl.io/docs/open/hardware/boards/manufacturers/viewe)，以及[更多](https://lvgl.io/boards)

### 内置驱动
LVGL 附带了开箱即用的驱动，因此在常见平台上，你无需自己编写显示和输入处理代码：

- **模拟器 / 桌面**：[SDL](https://lvgl.io/docs/open/platforms/pc/sdl)、X11 和 [Wayland](https://lvgl.io/docs/open/platforms/embedded_linux/drivers/wayland) 窗口，可在 PC 上开发和预览你的 UI。
- **显示控制器**：通用的 MIPI-DBI/SPI LCD（[ILI9341](https://lvgl.io/docs/open/hardware/external_display_controllers/ili9341)、ST7789 及类似型号），以及厂商控制器，如 ST 的 [LTDC](https://lvgl.io/docs/open/hardware/chip_vendors/stm32/st_ltdc) 和 NXP 的 [eLCDIF](https://lvgl.io/docs/open/hardware/chip_vendors/nxp/nxp_elcdif)。
- **嵌入式 Linux**：framebuffer (fbdev)、DRM/KMS、Wayland，以及用于触摸和指针输入的 `libinput`/`evdev`。在[这里](https://lvgl.io/docs/open/platforms/embedded_linux)进一步了解。
- **GPU / 加速器**：VG-Lite、NXP PXP、ThinkSilicon NemaGFX、Arm-2D 和 [OpenGL ES](https://lvgl.io/docs/open/platforms/embedded_linux/drivers/opengl_driver)

在[集成文档](https://lvgl.io/docs/open/integration)中查看完整列表和设置指南。

### 在 LVGL Pro 中

在 LVGL Pro 中，你只需单击一下即可创建开箱即用的纯 UI、VSCode、Zephyr 和 Linux 项目。
<img width="600" alt="image" src="https://github.com/user-attachments/assets/5aadb850-6b40-49d1-ba96-2296041c7e27" />

### 手动移植

集成 LVGL 非常简单。只需将它放入任何项目，像编译其他文件一样编译它即可。要配置 LVGL，将 `lv_conf_template.h` 复制为 `lv_conf.h`，启用开头的 `#if 0`，并根据需要调整配置。（默认配置通常就够用了。）如果可用，LVGL 也可以配合 Kconfig 使用。

进入项目后，你可以按如下方式初始化 LVGL 并创建显示设备和输入设备：

```c
#include "lvgl/lvgl.h" /*Define LV_LVGL_H_INCLUDE_SIMPLE to include as "lvgl.h"*/

#define TFT_HOR_RES 320
#define TFT_VER_RES 240

static uint32_t my_tick_cb(void)
{
    return my_get_millisec();
}

static void my_flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map)
{
    /*Write px_map to the area->x1, area->x2, area->y1, area->y2 area of the
     *frame buffer or external display controller. */

    /* signal LVGL that we're done */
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

void main(void)
{
    my_hardware_init();

    /*Initialize LVGL*/
    lv_init();

    /*Set millisecond-based tick source for LVGL so that it can track time.*/
    lv_tick_set_cb(my_tick_cb);

    /*Create a display where screens and widgets can be added*/
    lv_display_t * display = lv_display_create(TFT_HOR_RES, TFT_VER_RES);

    /*Add rendering buffers to the screen.
     *Here adding a smaller partial buffer assuming 16-bit (RGB565 color format)*/
    static uint8_t buf[TFT_HOR_RES * TFT_VER_RES / 10 * 2]; /* x2 because of 16-bit color depth */
    lv_display_set_buffers(display, buf, NULL, sizeof(buf), LV_DISPLAY_RENDER_MODE_PARTIAL);

    /*Add a callback that can flush the content from `buf` when it has been rendered*/
    lv_display_set_flush_cb(display, my_flush_cb);

    /*Create an input device for touch handling*/
    lv_indev_t * indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, my_touch_read_cb);

    /*The drivers are in place; now we can create the UI*/
    lv_obj_t * label = lv_label_create(lv_screen_active());
    lv_label_set_text(label, "Hello world");
    lv_obj_center(label);

    /*Execute the LVGL-related tasks in a loop*/
    while(1) {
        lv_timer_handler();
        my_sleep_ms(5);         /*Wait a little to let the system breathe*/
    }
}
```


<a id="contributing"></a>
## 参与贡献

LVGL 是一个开放的项目，非常欢迎大家贡献。贡献的方式有很多，从简单地谈论你的项目、编写示例、改进文档、修复 bug，甚至到在 LVGL 组织下托管你自己的项目。

有关贡献机会的详细说明，请访问文档的[参与贡献](https://lvgl.io/docs/open/contributing)章节。

已经有数百人在 LVGL 上留下了他们的印记。快来成为其中一员吧！我们在这里等你！🙂


<a id="license"></a>
## 许可证

LVGL 库基于 **MIT 许可证**发布，因此你可以在开源和商业产品中自由使用它，无需支付任何版税。参见 [`LICENCE.txt`](../LICENCE.txt)。

与 LVGL 捆绑的所有第三方库也都在与 MIT 兼容的许可证下发布，因此你可以放心地使用 LVGL 及其依赖。

**[LVGL Pro 和 CLI](https://lvgl.io/pro)** 采用单独的许可授权：
- **Community** 层级对**非商业用途免费**，非常适合学习、业余项目以及评估这些工具。
- LVGL Pro 的商业用途需要付费许可证。参见[价格与详情](https://lvgl.io/pro#pricing)。
