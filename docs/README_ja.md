<p align="center">
  <a href="#features" title="What LVGL can do">機能</a> •
  <a href="#building-uis" title="The recommended way to build UIs">UIの構築</a> •
  <a href="#examples" title="C and XML examples">サンプル</a> •
  <a href="#integration" title="How to add LVGL to your project">統合</a> •
  <a href="#license" title="Licensing terms">ライセンス</a> •
  <a href="https://lvgl.io/docs/open/dev" title="Documentation">ドキュメント</a> •
  <a href="https://forum.lvgl.io" title="Community forum">フォーラム</a> •
  <a href="https://blog.lvgl.io" title="News and articles">ブログ</a>
  <img src="https://upload.wikimedia.org/wikipedia/commons/c/ca/1x1.png" alt="spacer" width="150px" height="1px">
  <a href="../README.md">EN</a> •
  <a href="./README_zh.md">中文</a> •
  <b>日本語</b> •
  <a href="./README_ko.md">한국어</a> •
  <a href="./README_pt_BR.md">PT</a> •
  <a href="./README_he.md">עברית</a>
</p>

<p align="center">
  <a href="https://lvgl.io"><img src="https://lvgl.io/github-assets/logo-colored.png" height="50" alt="LVGL" /></a>
</p>

<h1 align="center">軽量で汎用性の高いグラフィックスライブラリ</h1>

<br/>
<br/>

<div align="center">
  <img src="https://github.com/user-attachments/assets/965e8b8b-d240-45ed-9744-bdd81785967d" height="220" alt="ベクターグラフィックスを使ったE-bikeデモ">
  &nbsp;
  <img src="https://github.com/user-attachments/assets/d83820ed-5448-494e-94c8-3ca1b4ddceb0" height="220" alt="アニメーション3Dモデルを使ったECGデモ">
</div>

<br/>
<br/>
<br/>

<a id="overview"></a>

## 概要

**LVGL** は、無料でオープンソースのグラフィックスライブラリです。プラットフォームやベンダーを問わず、MCUやMPU上でユーザーインターフェースを構築できます。

**UIの構築:** 新しいLVGLのUIを構築するには、[LVML（LVGL XML）](#building-uis) をおすすめします。
ライブプレビューにはLVGL Pro Editorを、プロジェクトの作成と検証には [CLI](https://lvgl.io/docs/pro/cli) を使います。
UIはプレーンなLVGLのCコードとしてエクスポートすることも、実行時にXMLから読み込むこともできます。UIをC言語で直接書くこともできます。

**要件:** コアライブラリには外部依存関係がありません。小規模なMCUから3D対応のマルチコアLinuxベースMPUまで、さまざまなデバイスで動作します。
一般的なUIであれば、RAMが約100 kB、フラッシュが200〜300 kB、それに加えて描画バッファが必要です。
部分レンダリングでは、まず画面の1/10を保持できるバッファから始めてください。

**幅広い採用:** NXP、Espressif、Renesasなどのチップベンダー、ZephyrやNuttXなどのRTOSプロジェクト、
Riverdi、Seeed Studio、VIEWE、Elecrowなどのボードメーカーが、LVGLを統合しています。

**始めるには**、[サンプル](#examples) を見たり、[PCシミュレーター](https://lvgl.io/docs/open/dev/platforms/pc) を試したり、
[LVGL Pro Online Viewer](https://viewer.lvgl.io/) を使ってみたり、AIエージェントに [UIの作成と検証](#building-uis) を頼んだりしてみてください。

<a id="features"></a>

## 機能

**無料、ポータブル、スケーラブル**
  - 外部依存関係のない、C++互換のポータブルなCライブラリ。
  - RTOSの有無にかかわらず動作します。Make、CMake、シンプルなファイルグロビングでビルドできます。
  - モノクロ、電子ペーパー、OLED、TFTの [ディスプレイ](https://lvgl.io/docs/open/dev/main-modules/display)、さらにはモニターにも対応。
  - MITライセンスの下で配布されているため、商用プロジェクトでも簡単に利用できます。
  - 最小構成では、RAM 32 kBとフラッシュ128 kB、それに加えてディスプレイバッファ用のメモリで動作します。
  - OS、外部メモリ、GPUは必須ではありません。

**ウィジェット、スタイル、レイアウト、その他**
  - 30種類以上の組み込み [ウィジェット](https://lvgl.io/docs/open/dev/widgets): Button、Label、Slider、Chart、Keyboard、Scale、Arc、Tableなど多数。
  - 100以上のスタイルプロパティを備えた柔軟な [スタイルシステム](https://lvgl.io/docs/open/dev/common-widget-features/styles) で、ウィジェットの各部分と各状態をカスタマイズできます。
  - [Flexbox](https://lvgl.io/docs/open/dev/common-widget-features/layouts/flex) と [Grid](https://lvgl.io/docs/open/dev/common-widget-features/layouts/grid) のレイアウトで、ウィジェットのサイズと位置を自動で調整します。
  - UIとアプリケーションを簡単に接続する [データバインディング](https://lvgl.io/docs/open/dev/main-modules/data_binding)。
  - 対応する [入力デバイス](https://lvgl.io/docs/open/dev/main-modules/indev) には、マウス、タッチスクリーン、タッチパッド、キーパッド、キーボード、外部ボタン、エンコーダーがあります。
  - [マルチディスプレイ](https://lvgl.io/docs/open/dev/main-modules/display/overview#how-many-displays-can-lvgl-use)。

**レンダリング**
  - 基本図形、グラデーション、アンチエイリアス、不透明度、スムーススクロール、ボックスシャドウやドロップシャドウ、画像変換などに対応した組み込み2Dレンダリングエンジン。
  - OpenGLで [glTFモデル](https://sketchfab.com/) を表示する [強力な3Dレンダリングエンジン](https://lvgl.io/docs/open/dev/libs/gltf)。
  - ベクターグラフィックス、SVG、Lottie対応。
  - テキストはUTF-8エンコーディングでレンダリングされ、CJK、タイ語、ヒンディー語、アラビア語、ペルシャ語の書記体系に対応します。
  - VG-Lite、D/AVE 2D、NeoChrom、OpenGLなどによるハードウェアアクセラレーション。

<a id="building-uis"></a>

## LVMLを使ってXMLでUIを構築する

プロジェクトが大きくなると、プレーンなCでは画面の一貫性を保つことや変更をレビューすることが難しくなりがちです。
LVML（LVGL XML）は、[LVGL Pro](https://lvgl.io/pro) を使って新しいLVGLのUIを構築するための推奨の方法です。
LVMLでは再利用可能なコンポーネントを定義でき、UIを自動で検証できます。LVGL ProのEditorとCLIは、
LVMLのUIを構築するときに次の機能を提供します。

- **ライブプレビュー付きのEditor:** 再利用可能なコンポーネントや画面をXMLで構築し、入力しながら変更を確認できます。
- **データバインディング、翻訳、アニメーション、テスト:** UIと一緒にXMLで定義します。
- **AIと自動化:** [CLI](https://lvgl.io/docs/pro/cli) を使って、UIの検証、スクリーンショットの取得、テストの実行ができます。
- **Figmaインポート:** デザインから画面、スタイル、画像を取り込めます。
- **Cエクスポートまたはランタイム読み込み:** プレーンなLVGLのCコードをエクスポートするか、LVGL RuntimeでLVMLファイルを実行時に読み込みます。
  ランタイム読み込みを使うと、ファームウェアを書き換えずにUIを更新できます。追加で必要なのは、約60〜70 kBのフラッシュと数kBのRAMです。

<p align="center">
  <img height="500" alt="ライブプレビュー付きのLVGL Pro EditorでUIを構築する様子" src="https://github.com/user-attachments/assets/8cef0f05-0ff1-4766-8dfd-1d15e47f181a" />
</p>

### 始め方

- **ブラウザで試す:** 何もインストールせずに [viewer.lvgl.io](https://viewer.lvgl.io/) で試せます。
- **AIで構築する:** エージェントに [LVGL Pro CLI](https://lvgl.io/docs/pro/cli) を使うよう頼んでください。
  CLIは `npx -y -p node@24 -p @lvgl/lvglpro lvglpro <command>` で実行するか、
  [npm](https://www.npmjs.com/package/@lvgl/lvglpro) からインストールします。アカウントがなくてもプロジェクトを作成でき、
  XMLファイルを10個まで検証できるため、エージェントはすぐに使い始められます。
- **ビジュアルに作業する:** [LVGL Pro Editor](https://lvgl.io/pro#download) を使います。詳細は [ライセンス](#license) を参照してください。
- **既存のC言語のUIを移行する:** [C-to-XMLコンバーター](https://lvgl.io/docs/pro/migration/from-c-code) を使います。
- **[lvgl/lvgl_pro](https://github.com/lvgl/lvgl_pro) を見る:** 組み込みウィジェットのスキーマ、サンプル、チュートリアルがあります。

<a id="examples"></a>

## サンプル

100を超える [CおよびXMLのサンプル](https://lvgl.io/docs/open/dev/examples) を確認したり、
[LVGL Pro Online Viewer](https://viewer.lvgl.io/) でインタラクティブに試したりできます。

以下の2つのサンプルは、どちらも中央にボタンを作成します。ボタンをクリックすると `button_clicked_cb` が呼ばれます。

<p align="center">
  <img width="311" height="232" alt="クリックすると出力する中央揃えのボタン" src="https://github.com/user-attachments/assets/5948b485-e3f7-4a63-bb21-984381417c4a" />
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

LVMLのサンプルは、左側に示したものと同じCのコールバックを参照しています。このコールバックをアプリケーションに実装し、
XMLプロジェクトに接続してください。[LVGL Pro Editor](#building-uis) はUIをプレビューし、Cコードをエクスポートします。
[CLI](https://lvgl.io/docs/pro/cli) でXMLを検証できます。

<a id="integration"></a>

## 統合

LVGLには組み込みドライバーが付属しており、多くのパッケージマネージャーやRTOSの統合を通じて利用できます。
[手動で移植](#porting-manually) することもできます。

### 事前統合済み

- **チップベンダー**: [ESP32コンポーネント](https://components.espressif.com/components/lvgl/lvgl)、[NXP MCUXpressoコンポーネント](https://www.nxp.com/design/software/embedded-software/lvgl-open-source-graphics-library:LITTLEVGL-OPEN-SOURCE-GRAPHICS-LIBRARY)、[Renesas FSP](https://lvgl.io/docs/open/dev/hardware/chip_vendors/renesas)、[STM32](https://lvgl.io/docs/open/dev/hardware/chip_vendors/stm32)

- **RTOS**: [Zephyr](https://lvgl.io/docs/open/dev/platforms/rtos/zephyr)、[NuttX](https://lvgl.io/docs/open/dev/platforms/rtos/nuttx)、[RT-Thread](https://lvgl.io/docs/open/dev/platforms/rtos/rt-thread)

- **フレームワーク**: [Arduino](https://lvgl.io/docs/open/dev/platforms/frameworks/arduino)、[PlatformIO](https://registry.platformio.org/libraries/lvgl/lvgl)、[CMSIS-Pack](https://lvgl.io/docs/open/dev/integration/overview)

- **ボードメーカー**: [Seeed Studio](https://www.seeedstudio.com)、[Elecrow](https://www.elecrow.com/display/esp-hmi-display.html)、[Riverdi](https://lvgl.io/docs/open/dev/hardware/boards/riverdi)、[VIEWE](https://lvgl.io/docs/open/dev/hardware/boards/viewe)、[その他多数](https://lvgl.io/boards)

### 組み込みドライバー
LVGLにはすぐに使えるドライバーが付属しているため、一般的なプラットフォームではディスプレイや入力処理を自分で書く必要はありません。

- **Simulator / デスクトップ**: [SDL](https://lvgl.io/docs/open/dev/platforms/pc/sdl)、X11、[Wayland](https://lvgl.io/docs/open/dev/platforms/embedded_linux/drivers/wayland) のウィンドウで、PC上でUIを開発・プレビューできます。
- **ディスプレイコントローラー**: 汎用MIPI-DBI/SPI LCD（[ILI9341](https://lvgl.io/docs/open/dev/hardware/external_display_controllers/ili9341)、ST7789など）に加え、STの [LTDC](https://lvgl.io/docs/open/dev/hardware/chip_vendors/stm32/st_ltdc) やNXPの [eLCDIF](https://lvgl.io/docs/open/dev/hardware/chip_vendors/nxp/nxp_elcdif) といったベンダーコントローラー。
- **組み込みLinux**: framebuffer（fbdev）、DRM/KMS、Wayland、そしてタッチとポインタ入力用の `libinput`/`evdev`。詳細は [こちら](https://lvgl.io/docs/open/dev/platforms/embedded_linux) をご覧ください。
- **GPU / アクセラレーター**: VG-Lite、NXP PXP、Think Silicon NemaGFX、Arm-2D、[OpenGL ES](https://lvgl.io/docs/open/dev/hardware/gpu/opengles)。

完全な一覧とセットアップガイドは [統合ドキュメント](https://lvgl.io/docs/open/dev/integration) をご覧ください。

### LVGL Proでの統合

LVGL Proを使うと、UIのみ、VS Code、Zephyr、Linuxのプロジェクトをワンクリックで作成できます。

<img width="600" alt="LVGL Proのプロジェクトテンプレート" src="https://github.com/user-attachments/assets/5aadb850-6b40-49d1-ba96-2296041c7e27" />

<a id="porting-manually"></a>

### 手動での移植

LVGLのソースをビルドに追加します。`lvgl/lv_conf_template.h` を `lvgl` ディレクトリの隣に `lv_conf.h` としてコピーし、
最初の `#if 0` を `#if 1` に変更して、ハードウェアに合わせて設定を調整します。
Kconfigで [LVGLを設定](https://lvgl.io/docs/open/dev/integration/configuration) することもできます。

このサンプルは320 × 240のRGB565ディスプレイを想定しています。お使いのボードに合わせて、ハードウェアの初期化、タイミング、タッチの関数と
座標を用意し、`my_flush_cb` でピクセルの転送を実装してください。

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

## コントリビュート

あなたのプロジェクトを共有する、サンプルを書く、ドキュメントを改善する、バグを修正する、
LVGL組織の下でプロジェクトをホストするなど、さまざまな方法で貢献できます。

コントリビュートの機会についての詳しい説明は、ドキュメントの [コントリビュート](https://lvgl.io/docs/open/dev/contributing)
セクションをご覧ください。

何百人もの人々がLVGLに貢献しています。ぜひ参加してください！ 🙂

<a id="license"></a>

## ライセンス

LVGLライブラリは **MITライセンス** の下で配布されているため、オープンソース製品でも商用製品でもロイヤリティなしで自由に使用できます。[`LICENCE.txt`](../LICENCE.txt) を参照してください。

LVGLにバンドルされているすべてのサードパーティライブラリもMIT互換ライセンスの下でリリースされているため、LVGLとその依存関係を安心して使用できます。

[LVGL Pro EditorとCLI](https://lvgl.io/pro) には別途ライセンスがあります。

- **Community** ライセンスは、非商用利用と評価目的では無料です。このライセンスでは、CLIコマンドに1日あたりの制限があります。CLIでファイルを10個まで検証する場合、ログインは不要です。
- **商用利用** には、有料のLVGL Proライセンスが必要です。[プランと料金](https://lvgl.io/pro/pricing) を参照してください。
