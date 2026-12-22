<p align="center">
  <a href="#features" title="LVGL로 할 수 있는 것">기능</a> •
  <a href="#building-uis" title="UI를 만드는 권장 방법">UI 만들기</a> •
  <a href="#examples" title="C 및 XML 예제">예제</a> •
  <a href="#integration" title="LVGL을 프로젝트에 추가하는 방법">통합</a> •
  <a href="#license" title="라이선스 조건">라이선스</a> •
  <a href="https://lvgl.io/docs/open/dev" title="문서">문서</a> •
  <a href="https://forum.lvgl.io" title="커뮤니티 포럼">포럼</a> •
  <a href="https://blog.lvgl.io" title="뉴스 및 기사">블로그</a>
  <img src="https://upload.wikimedia.org/wikipedia/commons/c/ca/1x1.png" alt="spacer" width="150px" height="1px">
  <a href="../README.md">EN</a> •
  <a href="./README_zh.md">中文</a> •
  <a href="./README_ja.md">日本語</a> •
  <b>한국어</b> •
  <a href="./README_pt_BR.md">PT</a> •
  <a href="./README_he.md">עברית</a>
</p>

<p align="center">
  <a href="https://lvgl.io"><img src="https://lvgl.io/github-assets/logo-colored.png" height="50" alt="LVGL" /></a>
</p>

<h1 align="center">가볍고 다재다능한 그래픽 라이브러리</h1>

<br/>
<br/>

<div align="center">
  <img src="https://github.com/user-attachments/assets/965e8b8b-d240-45ed-9744-bdd81785967d" height="220" alt="벡터 그래픽을 사용한 전기 자전거 데모">
  &nbsp;
  <img src="https://github.com/user-attachments/assets/d83820ed-5448-494e-94c8-3ca1b4ddceb0" height="220" alt="애니메이션 3D 모델을 사용한 ECG 데모">
</div>

<br/>
<br/>
<br/>

<a id="overview"></a>

## 개요

**LVGL**은 플랫폼과 벤더에 관계없이 MCU 및 MPU에서 사용자 인터페이스를 만들 수 있는 무료 오픈소스 그래픽 라이브러리입니다.

**UI 만들기:** 새 LVGL UI를 만들 때는 [LVML (LVGL XML)](#building-uis)을 권장합니다.
실시간 미리 보기에는 LVGL Pro Editor를, 프로젝트를 만들고 검증하려면 [CLI](https://lvgl.io/docs/pro/cli)를 사용하세요.
UI를 일반 LVGL C 코드로 내보내거나 런타임에 XML에서 로드할 수 있습니다. UI를 C로 직접 작성할 수도 있습니다.

**요구 사항:** 코어 라이브러리는 외부 의존성이 없습니다. 소형 MCU부터 3D를 지원하는 멀티코어 리눅스 기반 MPU까지
다양한 장치에서 동작합니다. 일반적인 UI에는 약 100 kB RAM과 200~300 kB 플래시, 그리고 드로우 버퍼가 필요합니다.
부분 렌더링의 경우 화면의 1/10 크기 버퍼로 시작하세요.

**광범위한 채택:** NXP, Espressif, Renesas 같은 칩 벤더, Zephyr, NuttX 같은 RTOS 프로젝트,
그리고 Riverdi, Seeed Studio, VIEWE, Elecrow를 포함한 보드 제조사가 LVGL을 통합했습니다.

**시작하려면** [예제](#examples)를 둘러보고, [PC 시뮬레이터](https://lvgl.io/docs/open/dev/platforms/pc)를 실행해 보고,
[LVGL Pro Online Viewer](https://viewer.lvgl.io/)를 탐색하거나, AI 에이전트에게 [UI를 만들고 검증](#building-uis)하도록 요청하세요.

<a id="features"></a>

## 기능

**무료, 이식 가능, 확장 가능**
  - 외부 의존성이 없고 C++와 호환되는 이식 가능한 C 라이브러리입니다.
  - RTOS가 있든 없든 동작합니다. Make, CMake 또는 간단한 파일 globbing으로 빌드하세요.
  - 흑백, e-paper, OLED, TFT [디스플레이](https://lvgl.io/docs/open/dev/main-modules/display)와 모니터를 지원합니다.
  - MIT 라이선스로 배포되므로 상업 프로젝트에서도 손쉽게 사용할 수 있습니다.
  - 최소 구성은 32 kB RAM과 128 kB 플래시, 그리고 디스플레이 버퍼용 메모리에 들어갑니다.
  - 운영 체제, 외부 메모리, GPU는 선택 사항입니다.

**위젯, 스타일, 레이아웃 등**
  - 30개 이상의 내장 [위젯](https://lvgl.io/docs/open/dev/widgets): Button, Label, Slider, Chart, Keyboard, Scale, Arc, Table 등 다수.
  - 위젯의 부분과 상태를 커스터마이징할 수 있는 100개 이상의 스타일 속성을 갖춘 유연한 [스타일 시스템](https://lvgl.io/docs/open/dev/common-widget-features/styles).
  - 위젯의 크기와 위치를 자동으로 조정하는 [Flexbox](https://lvgl.io/docs/open/dev/common-widget-features/layouts/flex) 및 [Grid](https://lvgl.io/docs/open/dev/common-widget-features/layouts/grid) 레이아웃.
  - UI를 애플리케이션과 손쉽게 연결하는 [데이터 바인딩](https://lvgl.io/docs/open/dev/main-modules/data_binding).
  - 지원되는 [입력 장치](https://lvgl.io/docs/open/dev/main-modules/indev): 마우스, 터치스크린, 터치패드, 키패드, 키보드, 외부 버튼, 엔코더.
  - [다중 디스플레이](https://lvgl.io/docs/open/dev/main-modules/display/overview#how-many-displays-can-lvgl-use).

**렌더링**
  - 기본 도형, 그라디언트, 안티앨리어싱, 불투명도, 부드러운 스크롤, 박스 및 드롭 섀도, 이미지 변환 등을 지원하는 내장 2D 렌더링 엔진.
  - OpenGL로 [glTF 모델](https://sketchfab.com/)을 표시하는 [강력한 3D 렌더링 엔진](https://lvgl.io/docs/open/dev/libs/gltf).
  - 벡터 그래픽, SVG, Lottie 지원.
  - 텍스트는 UTF-8 인코딩으로 렌더링되며, CJK, 태국어, 힌디어, 아랍어, 페르시아어 문자 체계를 지원합니다.
  - VG-Lite, D/AVE 2D, NeoChrom, OpenGL 등을 사용한 하드웨어 가속.

<a id="building-uis"></a>

## LVML을 사용해 XML로 UI 만들기

프로젝트가 커질수록 일반 C에서는 화면의 일관성을 유지하고 변경 사항을 리뷰하기가 어려워질 수 있습니다.
새 LVGL UI는 [LVGL Pro](https://lvgl.io/pro)와 함께 LVML (LVGL XML)로 만드는 것을 권장합니다.
LVML로 재사용 가능한 컴포넌트를 정의하고 UI를 자동으로 검증할 수 있습니다. LVGL Pro의 Editor와 CLI는
LVML UI를 만들 때 다음 기능을 제공합니다:

- **실시간 미리 보기가 있는 Editor:** 재사용 가능한 컴포넌트와 화면을 XML로 만들고, 입력하는 동안 변경 사항을 확인하세요.
- **데이터 바인딩, 번역, 애니메이션, 테스트:** UI와 함께 XML로 정의하세요.
- **AI 및 자동화:** [CLI](https://lvgl.io/docs/pro/cli)로 UI를 검증하고, 스크린샷을 찍고, 테스트를 실행하세요.
- **Figma 가져오기:** 디자인에서 화면, 스타일, 이미지를 가져오세요.
- **C 내보내기 또는 런타임 로딩:** 일반 LVGL C 코드를 내보내거나, LVGL Runtime으로 LVML 파일을 런타임에 로드하세요.
  런타임 로딩을 사용하면 펌웨어를 다시 플래시하지 않고 UI를 업데이트할 수 있으며, 약 60~70 kB의 플래시와 몇 kB의 RAM이 추가로 필요합니다.

<p align="center">
  <img height="500" alt="실시간 미리 보기와 함께 LVGL Pro Editor에서 UI 구축하기" src="https://github.com/user-attachments/assets/8cef0f05-0ff1-4766-8dfd-1d15e47f181a" />
</p>

### 시작하기

- **브라우저에서 사용해 보세요:** 아무것도 설치하지 않고 [viewer.lvgl.io](https://viewer.lvgl.io/)에서 바로 사용할 수 있습니다.
- **AI로 만들기:** 에이전트에게 [LVGL Pro CLI](https://lvgl.io/docs/pro/cli)를 사용하도록 요청하세요.
  `npx -y -p node@24 -p @lvgl/lvglpro lvglpro <command>`로 실행하거나, [npm](https://www.npmjs.com/package/@lvgl/lvglpro)에서
  설치할 수 있습니다. 계정 없이도 프로젝트를 만들고 XML 파일을 최대 10개까지 검증할 수 있으므로,
  에이전트가 바로 사용할 수 있습니다.
- **시각적으로 작업하기:** [LVGL Pro Editor](https://lvgl.io/pro#download)를 사용하세요. 자세한 내용은 [라이선스](#license)를 참조하세요.
- **기존 C UI 옮기기:** [C-to-XML 변환기](https://lvgl.io/docs/pro/migration/from-c-code)를 사용하세요.
- **[lvgl/lvgl_pro](https://github.com/lvgl/lvgl_pro) 둘러보기:** 내장 위젯 스키마, 예제, 튜토리얼이 있습니다.

<a id="examples"></a>

## 예제

100개가 넘는 [C 및 XML 예제](https://lvgl.io/docs/open/dev/examples)를 둘러보거나,
[LVGL Pro Online Viewer](https://viewer.lvgl.io/)에서 인터랙티브하게 사용해 보세요.

아래 두 예제는 모두 가운데 정렬된 버튼을 만듭니다. 버튼을 클릭하면 `button_clicked_cb`가 호출됩니다.

<p align="center">
  <img width="311" height="232" alt="클릭하면 출력하는 가운데 정렬된 버튼" src="https://github.com/user-attachments/assets/5948b485-e3f7-4a63-bb21-984381417c4a" />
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

LVML 예제는 왼쪽에 있는 것과 같은 C 콜백을 참조합니다. 이 콜백을 애플리케이션에 구현하고
XML 프로젝트에 연결하세요. [LVGL Pro Editor](#building-uis)는 UI를 미리 보여 주고 C 코드를 내보냅니다.
[CLI](https://lvgl.io/docs/pro/cli)로 XML을 검증할 수 있습니다.

<a id="integration"></a>

## 통합

LVGL은 내장 드라이버와 함께 제공되며, 많은 패키지 관리자와 RTOS 통합을 통해 이용할 수 있습니다.
[직접 포팅](#porting-manually)할 수도 있습니다.

### 사전 통합됨

- **칩 벤더**: [ESP32 컴포넌트](https://components.espressif.com/components/lvgl/lvgl), [NXP MCUXpresso 컴포넌트](https://www.nxp.com/design/software/embedded-software/lvgl-open-source-graphics-library:LITTLEVGL-OPEN-SOURCE-GRAPHICS-LIBRARY), [Renesas FSP](https://lvgl.io/docs/open/dev/hardware/chip_vendors/renesas), [STM32](https://lvgl.io/docs/open/dev/hardware/chip_vendors/stm32)

- **RTOS**: [Zephyr](https://lvgl.io/docs/open/dev/platforms/rtos/zephyr), [NuttX](https://lvgl.io/docs/open/dev/platforms/rtos/nuttx), [RT-Thread](https://lvgl.io/docs/open/dev/platforms/rtos/rt-thread)

- **프레임워크**: [Arduino](https://lvgl.io/docs/open/dev/platforms/frameworks/arduino), [PlatformIO](https://registry.platformio.org/libraries/lvgl/lvgl), [CMSIS-Pack](https://lvgl.io/docs/open/dev/integration/overview)

- **보드 제조사**: [Seeed Studio](https://www.seeedstudio.com), [Elecrow](https://www.elecrow.com/display/esp-hmi-display.html), [Riverdi](https://lvgl.io/docs/open/dev/hardware/boards/riverdi), [VIEWE](https://lvgl.io/docs/open/dev/hardware/boards/viewe), 그리고 [그 외 다수](https://lvgl.io/boards)

### 내장 드라이버
LVGL은 바로 사용할 수 있는 드라이버와 함께 제공되므로, 일반적인 플랫폼에서는 디스플레이와 입력 처리를 직접 작성할 필요가 없습니다:

- **시뮬레이터 / 데스크톱**: PC에서 UI를 개발하고 미리 볼 수 있는 [SDL](https://lvgl.io/docs/open/dev/platforms/pc/sdl), X11, [Wayland](https://lvgl.io/docs/open/dev/platforms/embedded_linux/drivers/wayland) 창.
- **디스플레이 컨트롤러**: 범용 MIPI-DBI/SPI LCD([ILI9341](https://lvgl.io/docs/open/dev/hardware/external_display_controllers/ili9341), ST7789 및 유사 제품)와 ST의 [LTDC](https://lvgl.io/docs/open/dev/hardware/chip_vendors/stm32/st_ltdc), NXP의 [eLCDIF](https://lvgl.io/docs/open/dev/hardware/chip_vendors/nxp/nxp_elcdif) 같은 벤더 컨트롤러.
- **임베디드 리눅스**: 프레임버퍼(fbdev), DRM/KMS, Wayland, 그리고 터치 및 포인터 입력을 위한 `libinput`/`evdev`. 자세한 내용은 [여기](https://lvgl.io/docs/open/dev/platforms/embedded_linux)에서 확인하세요.
- **GPU / 가속기**: VG-Lite, NXP PXP, Think Silicon NemaGFX, Arm-2D, 그리고 [OpenGL ES](https://lvgl.io/docs/open/dev/hardware/gpu/opengles).

전체 목록과 설정 가이드는 [통합 문서](https://lvgl.io/docs/open/dev/integration)에서 확인하세요.

### LVGL Pro에서

LVGL Pro에서는 클릭 한 번으로 UI 전용, VS Code, Zephyr, Linux 프로젝트를 만들 수 있습니다.

<img width="600" alt="LVGL Pro의 프로젝트 템플릿" src="https://github.com/user-attachments/assets/5aadb850-6b40-49d1-ba96-2296041c7e27" />

<a id="porting-manually"></a>

### 수동으로 포팅하기

LVGL 소스를 빌드에 추가하세요. `lvgl/lv_conf_template.h`를 `lvgl` 디렉터리 옆에 `lv_conf.h`로 복사하고,
첫 번째 `#if 0`을 `#if 1`로 바꾼 뒤, 하드웨어에 맞게 설정을 조정하세요.
Kconfig로 [LVGL을 구성](https://lvgl.io/docs/open/dev/integration/configuration)할 수도 있습니다.

이 예제는 320 × 240 RGB565 디스플레이를 가정합니다. 보드에 맞는 하드웨어 초기화, 타이밍, 터치 함수와
좌표를 제공하고, `my_flush_cb`에 픽셀 전송을 구현하세요.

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

<a id="contributing"></a>

## 기여

여러분의 프로젝트를 공유하고, 예제를 작성하고, 문서를 개선하고, 버그를 수정하거나,
LVGL 조직 아래에 프로젝트를 호스팅하는 방법으로 기여할 수 있습니다.

기여 기회에 대한 자세한 설명은 문서의 [기여](https://lvgl.io/docs/open/dev/contributing)
섹션을 방문하세요.

수백 명의 사람들이 LVGL에 기여했습니다. 함께해 주세요! 🙂

<a id="license"></a>

## 라이선스

LVGL 라이브러리는 **MIT 라이선스**로 배포되므로, 로열티 없이 오픈소스 및 상업 제품 모두에서
자유롭게 사용할 수 있습니다. [`LICENCE.txt`](../LICENCE.txt)를 참조하세요.

LVGL과 함께 번들로 제공되는 모든 서드파티 라이브러리도 MIT 호환 라이선스로 배포되므로,
LVGL과 그 의존성을 안심하고 사용할 수 있습니다.

[LVGL Pro Editor 및 CLI](https://lvgl.io/pro)는 별도의 라이선스를 적용합니다.

- **Community** 라이선스는 비상업적 용도와 평가에 무료입니다. 이 라이선스에서는 CLI 명령에 일일 한도가 적용됩니다. 파일을 최대 10개까지 검증할 때는 CLI에서 로그인할 필요가 없습니다.
- **상업적 사용**에는 유료 LVGL Pro 라이선스가 필요합니다. [플랜 및 가격](https://lvgl.io/pro/pricing)을 참조하세요.
