<p align="center">
  <a href="#features" title="What LVGL can do">功能特性</a> •
  <a href="#building-uis" title="The recommended way to build UIs">构建 UI</a> •
  <a href="#examples" title="C and XML examples">示例</a> •
  <a href="#integration" title="How to add LVGL to your project">集成</a> •
  <a href="#license" title="Licensing terms">许可证</a> •
  <a href="https://lvgl.io/docs/open/dev" title="Documentation">文档</a> •
  <a href="https://forum.lvgl.io" title="Community forum">论坛</a> •
  <a href="https://blog.lvgl.io" title="News and articles">博客</a>
  <img src="https://upload.wikimedia.org/wikipedia/commons/c/ca/1x1.png" alt="spacer" width="150px" height="1px">
  <a href="../README.md">EN</a> •
  <b>中文</b> •
  <a href="./README_ja.md">日本語</a> •
  <a href="./README_ko.md">한국어</a> •
  <a href="./README_pt_BR.md">PT</a> •
  <a href="./README_he.md">עברית</a>
</p>

<p align="center">
  <a href="https://lvgl.io"><img src="https://lvgl.io/github-assets/logo-colored.png" height="50" alt="LVGL" /></a>
</p>

<h1 align="center">轻量级多功能图形库</h1>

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

## 概述

**LVGL** 是一个免费的开源图形库，用于在各种平台和各家厂商的 MCU 和 MPU 上构建用户界面。

**构建 UI**：[LVML（LVGL XML）](#building-uis)是构建新 LVGL UI 的推荐方式。
使用 LVGL Pro Editor 进行实时预览，或使用 [CLI](https://lvgl.io/docs/pro/cli) 创建和验证项目。
你可以将 UI 导出为纯 LVGL C 代码，也可以在运行时从 XML 加载。你也可以直接用 C 编写 UI。

**需求条件**：核心库没有任何外部依赖。它可以运行在从小型 MCU
到支持 3D 的多核 Linux MPU 等各种设备上。典型的 UI 需要约 100 kB RAM 和 200–300 kB flash，
外加一个绘制缓冲区。对于局部渲染，可以先使用能容纳屏幕 1/10 大小的缓冲区。

**广泛采用**：芯片厂商（如 NXP、Espressif 和 Renesas）、RTOS 项目（如 Zephyr 和 NuttX），
以及开发板制造商（包括 Riverdi、Seeed Studio、VIEWE 和 Elecrow）都已经集成了 LVGL。

**开始上手**，可以浏览[示例](#examples)、试用 [PC 模拟器](https://lvgl.io/docs/open/dev/platforms/pc)、
探索 [LVGL Pro Online Viewer](https://viewer.lvgl.io/)，或者让你的 AI 智能体[创建并验证一个 UI](#building-uis)。

<a id="features"></a>

## 功能特性

**免费、可移植、可扩展**
  - 可移植的 C 库，兼容 C++，没有任何外部依赖。
  - 可以配合 RTOS 使用，也可以不用 RTOS。可使用 Make、CMake 或简单的文件通配（globbing）进行构建。
  - 支持单色屏、电子纸、OLED 和 TFT [显示屏](https://lvgl.io/docs/open/dev/main-modules/display)，也支持显示器。
  - 基于 MIT 许可证发布，因此你也可以轻松将其用于商业项目。
  - 最小配置仅需 32 kB RAM 和 128 kB flash，外加显示缓冲区所需的内存。
  - 操作系统、外部内存和 GPU 都是可选的。

**控件、样式、布局及更多**
  - 30 多种内置[控件](https://lvgl.io/docs/open/dev/widgets)：Button、Label、Slider、Chart、Keyboard、Scale、Arc、Table 等等。
  - 灵活的[样式系统](https://lvgl.io/docs/open/dev/common-widget-features/styles)，拥有 100 多个样式属性，可定制控件的各个部分和状态。
  - [Flexbox](https://lvgl.io/docs/open/dev/common-widget-features/layouts/flex) 和 [Grid](https://lvgl.io/docs/open/dev/common-widget-features/layouts/grid) 布局，可自动调整控件的尺寸和位置。
  - [数据绑定](https://lvgl.io/docs/open/dev/main-modules/data_binding)，可轻松将 UI 与应用程序连接起来。
  - 支持的[输入设备](https://lvgl.io/docs/open/dev/main-modules/indev)包括鼠标、触摸屏、触摸板、小键盘、键盘、外部按钮和编码器。
  - [多显示屏](https://lvgl.io/docs/open/dev/main-modules/display/overview#how-many-displays-can-lvgl-use)。

**渲染**
  - 内置 2D 渲染引擎，支持基本形状、渐变、抗锯齿、不透明度、平滑滚动、盒子阴影和投影阴影、图像变换等。
  - [强大的 3D 渲染引擎](https://lvgl.io/docs/open/dev/libs/gltf)，可通过 OpenGL 展示 [glTF 模型](https://sketchfab.com/)。
  - 支持矢量图形、SVG 和 Lottie。
  - 文本采用 UTF-8 编码渲染，支持 CJK、泰文、印地文、阿拉伯文和波斯文书写系统。
  - 支持 VG-Lite、D/AVE 2D、NeoChrom、OpenGL 等硬件加速。

<a id="building-uis"></a>

## 使用 LVML 以 XML 构建 UI

随着项目变大，用纯 C 保持屏幕一致、审查改动都会变得更难。
LVML（LVGL XML）是使用 [LVGL Pro](https://lvgl.io/pro) 构建新 LVGL UI 的推荐方式。
LVML 让你可以定义可复用的组件，并自动验证你的 UI。在构建 LVML UI 时，LVGL Pro 的 Editor 和 CLI
为你提供以下能力：

- **带实时预览的 Editor**：用 XML 构建可复用的组件和屏幕，边输入边查看变化。
- **数据绑定、翻译、动画和测试**：在 XML 中与 UI 一起定义。
- **AI 与自动化**：使用 [CLI](https://lvgl.io/docs/pro/cli) 验证 UI、截图并运行测试。
- **Figma 导入**：从你的设计中导入屏幕、样式和图片。
- **C 导出或运行时加载**：导出纯 LVGL C 代码，或者使用 LVGL Runtime 在运行时加载 LVML 文件。
  运行时加载让你无需重新烧录固件即可更新 UI，只需额外约 60–70 kB flash 和几 kB RAM。

<p align="center">
  <img height="500" alt="在 LVGL Pro Editor 中构建 UI 并实时预览" src="https://github.com/user-attachments/assets/8cef0f05-0ff1-4766-8dfd-1d15e47f181a" />
</p>

### 快速开始

- **在浏览器中试用**：访问 [viewer.lvgl.io](https://viewer.lvgl.io/)，无需安装任何东西。
- **借助 AI 构建**：让你的智能体使用 [LVGL Pro CLI](https://lvgl.io/docs/pro/cli)。
  用 `npx -y -p node@24 -p @lvgl/lvglpro lvglpro <command>` 即可运行，也可以从
  [npm](https://www.npmjs.com/package/@lvgl/lvglpro) 安装。无需账号即可创建项目并
  验证最多 10 个 XML 文件，因此智能体可以立即使用。
- **可视化工作**：使用 [LVGL Pro Editor](https://lvgl.io/pro#download)。详情参见[许可](#license)。
- **迁移现有的 C UI**：使用 [C 到 XML 转换器](https://lvgl.io/docs/pro/migration/from-c-code)。
- **探索 [lvgl/lvgl_pro](https://github.com/lvgl/lvgl_pro)**：查看内置控件的 schema、示例和教程。

<a id="examples"></a>

## 示例

浏览 100 多个 [C 和 XML 示例](https://lvgl.io/docs/open/dev/examples)，或者在
[LVGL Pro Online Viewer](https://viewer.lvgl.io/) 中进行交互式体验。

下面两个示例都会创建一个居中的按钮。点击它会调用 `button_clicked_cb`。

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

LVML 示例引用的是左侧所示的同一个 C 回调。在你的应用程序中实现它，
并将其连接到 XML 项目。[LVGL Pro Editor](#building-uis) 可以预览 UI 并导出 C 代码。
[CLI](https://lvgl.io/docs/pro/cli) 可以验证 XML。

<a id="integration"></a>

## 集成

LVGL 自带内置驱动，并可通过众多包管理器和 RTOS 集成获取。
你也可以[手动移植](#porting-manually)。

### 预集成

- **芯片厂商**：[ESP32 组件](https://components.espressif.com/components/lvgl/lvgl)、[NXP MCUXpresso 组件](https://www.nxp.com/design/software/embedded-software/lvgl-open-source-graphics-library:LITTLEVGL-OPEN-SOURCE-GRAPHICS-LIBRARY)、[Renesas FSP](https://lvgl.io/docs/open/dev/hardware/chip_vendors/renesas)、[STM32](https://lvgl.io/docs/open/dev/hardware/chip_vendors/stm32)

- **RTOS**：[Zephyr](https://lvgl.io/docs/open/dev/platforms/rtos/zephyr)、[NuttX](https://lvgl.io/docs/open/dev/platforms/rtos/nuttx)、[RT-Thread](https://lvgl.io/docs/open/dev/platforms/rtos/rt-thread)

- **框架**：[Arduino](https://lvgl.io/docs/open/dev/platforms/frameworks/arduino)、[PlatformIO](https://registry.platformio.org/libraries/lvgl/lvgl)、[CMSIS-Pack](https://lvgl.io/docs/open/dev/integration/overview)

- **开发板制造商**：[Seeed Studio](https://www.seeedstudio.com)、[Elecrow](https://www.elecrow.com/display/esp-hmi-display.html)、[Riverdi](https://lvgl.io/docs/open/dev/hardware/boards/riverdi)、[VIEWE](https://lvgl.io/docs/open/dev/hardware/boards/viewe)，以及[更多](https://lvgl.io/boards)

### 内置驱动
LVGL 附带了开箱即用的驱动，因此在常见平台上，你无需自己编写显示和输入处理代码：

- **模拟器 / 桌面**：[SDL](https://lvgl.io/docs/open/dev/platforms/pc/sdl)、X11 和 [Wayland](https://lvgl.io/docs/open/dev/platforms/embedded_linux/drivers/wayland) 窗口，可在 PC 上开发和预览你的 UI。
- **显示控制器**：通用的 MIPI-DBI/SPI LCD（[ILI9341](https://lvgl.io/docs/open/dev/hardware/external_display_controllers/ili9341)、ST7789 及类似型号），以及厂商控制器，如 ST 的 [LTDC](https://lvgl.io/docs/open/dev/hardware/chip_vendors/stm32/st_ltdc) 和 NXP 的 [eLCDIF](https://lvgl.io/docs/open/dev/hardware/chip_vendors/nxp/nxp_elcdif)。
- **嵌入式 Linux**：framebuffer (fbdev)、DRM/KMS、Wayland，以及用于触摸和指针输入的 `libinput`/`evdev`。在[这里](https://lvgl.io/docs/open/dev/platforms/embedded_linux)进一步了解。
- **GPU / 加速器**：VG-Lite、NXP PXP、Think Silicon NemaGFX、Arm-2D 和 [OpenGL ES](https://lvgl.io/docs/open/dev/hardware/gpu/opengles)。

在[集成文档](https://lvgl.io/docs/open/dev/integration)中查看完整列表和设置指南。

### 在 LVGL Pro 中

使用 LVGL Pro，只需单击一下即可创建纯 UI、VS Code、Zephyr 或 Linux 项目。

<img width="600" alt="LVGL Pro 中的项目模板" src="https://github.com/user-attachments/assets/5aadb850-6b40-49d1-ba96-2296041c7e27" />

<a id="porting-manually"></a>

### 手动移植

将 LVGL 源文件加入你的构建。将 `lvgl/lv_conf_template.h` 复制为 `lvgl` 目录旁边的 `lv_conf.h`，
把开头的 `#if 0` 改为 `#if 1`，并根据你的硬件调整设置。
你也可以使用 Kconfig [配置 LVGL](https://lvgl.io/docs/open/dev/integration/configuration)。

本示例假设使用一块 320 × 240 的 RGB565 显示屏。请为你的开发板提供硬件初始化、计时和触摸函数
以及坐标，并在 `my_flush_cb` 中实现像素传输。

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

## 参与贡献

你可以通过分享你的项目、编写示例、改进文档、修复 bug，
或者在 LVGL 组织下托管项目来参与贡献。

有关贡献机会的详细说明，请访问文档的[参与贡献](https://lvgl.io/docs/open/dev/contributing)章节。

已经有数百人为 LVGL 做出了贡献。快来加入我们吧！🙂

<a id="license"></a>

## 许可证

LVGL 库基于 **MIT 许可证**发布，因此你可以在开源和商业产品中自由使用它，无需支付任何版税。参见 [`LICENCE.txt`](../LICENCE.txt)。

与 LVGL 捆绑的所有第三方库也都在与 MIT 兼容的许可证下发布，因此你可以放心地使用 LVGL 及其依赖。

[LVGL Pro Editor 和 CLI](https://lvgl.io/pro) 采用单独的许可授权。

- **Community** 许可证可免费用于非商业用途和评估。在此许可证下，CLI 命令有每日使用限制。在 CLI 中验证最多 10 个文件无需登录。
- **商业用途**需要付费的 LVGL Pro 许可证。参见[方案与价格](https://lvgl.io/pro/pricing)。
