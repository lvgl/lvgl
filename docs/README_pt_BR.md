<p align="center">
  <a href="#features" title="O que o LVGL pode fazer">Recursos</a> •
  <a href="#building-uis" title="A forma recomendada de construir UIs">Construindo UIs</a> •
  <a href="#examples" title="Exemplos em C e XML">Exemplos</a> •
  <a href="#integration" title="Como adicionar o LVGL ao seu projeto">Integração</a> •
  <a href="#license" title="Termos de licenciamento">Licença</a> •
  <a href="https://lvgl.io/docs/open/dev" title="Documentação">Docs</a> •
  <a href="https://forum.lvgl.io" title="Fórum da comunidade">Fórum</a> •
  <a href="https://blog.lvgl.io" title="Notícias e artigos">Blog</a>
  <img src="https://upload.wikimedia.org/wikipedia/commons/c/ca/1x1.png" alt="spacer" width="150px" height="1px">
  <a href="../README.md">EN</a> •
  <a href="./README_zh.md">中文</a> •
  <a href="./README_ja.md">日本語</a> •
  <a href="./README_ko.md">한국어</a> •
  <b>PT</b> •
  <a href="./README_he.md">עברית</a>
</p>

<p align="center">
  <a href="https://lvgl.io"><img src="https://lvgl.io/github-assets/logo-colored.png" height="50" alt="LVGL" /></a>
</p>

<h1 align="center">Light and Versatile Graphics Library</h1>

<br/>
<br/>

<div align="center">
  <img src="https://github.com/user-attachments/assets/965e8b8b-d240-45ed-9744-bdd81785967d" height="220" alt="Demo de E-bike com gráficos vetoriais">
  &nbsp;
  <img src="https://github.com/user-attachments/assets/d83820ed-5448-494e-94c8-3ca1b4ddceb0" height="220" alt="Demo de ECG com modelo 3D animado">
</div>

<br/>
<br/>
<br/>

## Visão geral

O **LVGL** é uma biblioteca gráfica livre e de código aberto para construir interfaces de usuário em MCUs e MPUs de diferentes plataformas e fabricantes.

**Construindo UIs:** A [LVML (LVGL XML)](#building-uis) é a forma recomendada de construir novas UIs do LVGL.
Use o LVGL Pro Editor para pré-visualizações ao vivo ou a [CLI](https://lvgl.io/docs/pro/cli) para criar e validar projetos.
Você pode exportar sua UI como código C puro do LVGL ou carregá-la a partir de XML em tempo de execução. Você também pode escrever UIs diretamente em C.

**Requisitos:** A biblioteca principal não possui dependências externas. Ela roda em dispositivos que vão de pequenos MCUs
a MPUs multicore baseados em Linux com suporte a 3D. Uma UI típica precisa de cerca de 100 kB de RAM e 200–300 kB de flash,
além de um buffer de desenho. Para renderização parcial, comece com um buffer que comporte um décimo da tela.

**Ampla adoção:** Fabricantes de chips como NXP, Espressif e Renesas, projetos de RTOS como Zephyr e NuttX,
e fabricantes de placas como Riverdi, Seeed Studio, VIEWE e Elecrow já integraram o LVGL.

**Para começar**, navegue pelos [exemplos](#examples), experimente um [simulador para PC](https://lvgl.io/docs/open/dev/platforms/pc),
explore o [LVGL Pro Online Viewer](https://viewer.lvgl.io/) ou peça ao seu agente de IA para [criar e validar uma UI](#building-uis).

<a id="features"></a>

## Recursos

**Livre, portátil e escalável**
  - Uma biblioteca C portátil, compatível com C++, sem dependências externas.
  - Funciona com ou sem RTOS. Compile com Make, CMake ou um simples globbing de arquivos.
  - Suporta [displays](https://lvgl.io/docs/open/dev/main-modules/display) monocromáticos, e-paper, OLED e TFT, além de monitores.
  - Distribuída sob a licença MIT, então você pode usá-la facilmente em projetos comerciais também.
  - Uma configuração mínima cabe em 32 kB de RAM e 128 kB de flash, além da memória para os buffers de display.
  - Sistema operacional, memória externa e GPU são opcionais.

**Widgets, estilos, layouts e muito mais**
  - Mais de 30 [widgets](https://lvgl.io/docs/open/dev/widgets) integrados: Button, Label, Slider, Chart, Keyboard, Scale, Arc, Table e muitos outros.
  - [Sistema de estilos](https://lvgl.io/docs/open/dev/common-widget-features/styles) flexível com mais de 100 propriedades de estilo para personalizar as partes e os estados dos widgets.
  - Layouts [Flexbox](https://lvgl.io/docs/open/dev/common-widget-features/layouts/flex) e [Grid](https://lvgl.io/docs/open/dev/common-widget-features/layouts/grid) que dimensionam e posicionam os widgets automaticamente.
  - [Data bindings](https://lvgl.io/docs/open/dev/main-modules/data_binding) para conectar facilmente a UI à aplicação.
  - Os [dispositivos de entrada](https://lvgl.io/docs/open/dev/main-modules/indev) suportados incluem mouses, telas sensíveis ao toque, touchpads, keypads, teclados, botões externos e encoders.
  - [Múltiplos displays](https://lvgl.io/docs/open/dev/main-modules/display/overview#how-many-displays-can-lvgl-use).

**Renderização**
  - Motor de renderização 2D integrado com suporte a formas básicas, gradientes, anti-aliasing, opacidade, rolagem suave, sombras de caixa e projetadas, transformação de imagens, etc.
  - [Motor de renderização 3D poderoso](https://lvgl.io/docs/open/dev/libs/gltf) para exibir [modelos glTF](https://sketchfab.com/) com OpenGL.
  - Suporte a gráficos vetoriais, SVG e Lottie.
  - O texto é renderizado com codificação UTF-8, com suporte aos sistemas de escrita CJK, tailandês, hindi, árabe e persa.
  - Aceleração por hardware com VG-Lite, D/AVE 2D, NeoChrom e OpenGL, entre outros.

<a id="building-uis"></a>

## Construa UIs em XML com LVML

À medida que os projetos crescem, manter as telas consistentes e revisar mudanças pode ficar mais difícil em C puro.
A LVML (LVGL XML) é a forma recomendada de construir novas UIs do LVGL usando o [LVGL Pro](https://lvgl.io/pro).
A LVML permite definir componentes reutilizáveis e validar sua UI automaticamente. O Editor e a CLI do LVGL Pro
oferecem estes recursos ao construir UIs em LVML:

- **Editor com pré-visualização ao vivo:** Construa componentes e telas reutilizáveis em XML e veja as mudanças enquanto digita.
- **Data bindings, traduções, animações e testes:** Defina-os junto com sua UI em XML.
- **IA e automação:** Use a [CLI](https://lvgl.io/docs/pro/cli) para validar UIs, capturar screenshots e executar testes.
- **Importação do Figma:** Importe telas, estilos e imagens dos seus designs.
- **Exportação em C ou carregamento em tempo de execução:** Exporte código C puro do LVGL ou carregue arquivos LVML em tempo de execução com o LVGL Runtime.
  O carregamento em tempo de execução permite atualizar a UI sem regravar o firmware e adiciona cerca de 60–70 kB de uso de flash e alguns kB de RAM.

<p align="center">
  <img height="500" alt="Construindo uma UI no LVGL Pro Editor com pré-visualização ao vivo" src="https://github.com/user-attachments/assets/8cef0f05-0ff1-4766-8dfd-1d15e47f181a" />
</p>

### Primeiros passos

- **Experimente no navegador** em [viewer.lvgl.io](https://viewer.lvgl.io/) sem instalar nada.
- **Construa com IA** pedindo ao seu agente para usar a [LVGL Pro CLI](https://lvgl.io/docs/pro/cli).
  Ela roda com `npx -y -p node@24 -p @lvgl/lvglpro lvglpro <command>`, ou você pode instalá-la pelo
  [npm](https://www.npmjs.com/package/@lvgl/lvglpro). Sem uma conta, ela cria projetos e
  valida até 10 arquivos XML, então os agentes podem usá-la imediatamente.
- **Trabalhe visualmente** com o [LVGL Pro Editor](https://lvgl.io/pro#download). Veja o [licenciamento](#license) para mais detalhes.
- **Migre uma UI existente em C** com o [conversor de C para XML](https://lvgl.io/docs/pro/migration/from-c-code).
- **Explore [lvgl/lvgl_pro](https://github.com/lvgl/lvgl_pro)** para ver os schemas dos widgets integrados, exemplos e tutoriais.

<a id="examples"></a>

## Exemplos

Navegue por mais de 100 [exemplos em C e XML](https://lvgl.io/docs/open/dev/examples) ou experimente-os de forma interativa no
[LVGL Pro Online Viewer](https://viewer.lvgl.io/).

Os dois exemplos abaixo criam um botão centralizado. Clicar nele chama `button_clicked_cb`.

<p align="center">
  <img width="311" height="232" alt="Um botão centralizado que imprime quando clicado" src="https://github.com/user-attachments/assets/5948b485-e3f7-4a63-bb21-984381417c4a" />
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

O exemplo em LVML referencia o mesmo callback em C mostrado à esquerda. Implemente-o na sua aplicação e
conecte-o ao projeto XML. O [LVGL Pro Editor](#building-uis) pré-visualiza a UI e exporta código C.
A [CLI](https://lvgl.io/docs/pro/cli) pode validar o XML.

<a id="integration"></a>

## Integração

O LVGL vem com drivers integrados e está disponível em muitos gerenciadores de pacotes e integrações de RTOS.
Você também pode [portá-lo manualmente](#porting-manually).

### Pré-integrado

- **Fabricantes de chips**: [componente ESP32](https://components.espressif.com/components/lvgl/lvgl), [componente NXP MCUXpresso](https://www.nxp.com/design/software/embedded-software/lvgl-open-source-graphics-library:LITTLEVGL-OPEN-SOURCE-GRAPHICS-LIBRARY), [Renesas FSP](https://lvgl.io/docs/open/dev/hardware/chip_vendors/renesas), [STM32](https://lvgl.io/docs/open/dev/hardware/chip_vendors/stm32)

- **RTOSes**: [Zephyr](https://lvgl.io/docs/open/dev/platforms/rtos/zephyr), [NuttX](https://lvgl.io/docs/open/dev/platforms/rtos/nuttx), [RT-Thread](https://lvgl.io/docs/open/dev/platforms/rtos/rt-thread)

- **Frameworks**: [Arduino](https://lvgl.io/docs/open/dev/platforms/frameworks/arduino), [PlatformIO](https://registry.platformio.org/libraries/lvgl/lvgl), [CMSIS-Pack](https://lvgl.io/docs/open/dev/integration/overview)

- **Fabricantes de placas**: [Seeed Studio](https://www.seeedstudio.com), [Elecrow](https://www.elecrow.com/display/esp-hmi-display.html), [Riverdi](https://lvgl.io/docs/open/dev/hardware/boards/riverdi), [VIEWE](https://lvgl.io/docs/open/dev/hardware/boards/viewe), e [muitos outros](https://lvgl.io/boards)

### Drivers integrados
O LVGL vem com drivers prontos para uso, então em plataformas comuns você não precisa escrever o tratamento de display e entrada por conta própria:

- **Simulador / desktop**: janelas [SDL](https://lvgl.io/docs/open/dev/platforms/pc/sdl), X11 e [Wayland](https://lvgl.io/docs/open/dev/platforms/embedded_linux/drivers/wayland) para desenvolver e pré-visualizar sua UI em um PC.
- **Controladores de display**: LCDs MIPI-DBI/SPI genéricos ([ILI9341](https://lvgl.io/docs/open/dev/hardware/external_display_controllers/ili9341), ST7789 e similares), além de controladores de fabricantes como o [LTDC](https://lvgl.io/docs/open/dev/hardware/chip_vendors/stm32/st_ltdc) da ST e o [eLCDIF](https://lvgl.io/docs/open/dev/hardware/chip_vendors/nxp/nxp_elcdif) da NXP.
- **Linux embarcado**: framebuffer (fbdev), DRM/KMS, Wayland e `libinput`/`evdev` para entrada de toque e ponteiro. Saiba mais [aqui](https://lvgl.io/docs/open/dev/platforms/embedded_linux).
- **GPU / aceleradores**: VG-Lite, NXP PXP, Think Silicon NemaGFX, Arm-2D e [OpenGL ES](https://lvgl.io/docs/open/dev/hardware/gpu/opengles).

Veja a lista completa e os guias de configuração na [documentação de Integração](https://lvgl.io/docs/open/dev/integration).

### No LVGL Pro

Use o LVGL Pro para criar um projeto somente de UI, VS Code, Zephyr ou Linux com um único clique.

<img width="600" alt="Templates de projeto no LVGL Pro" src="https://github.com/user-attachments/assets/5aadb850-6b40-49d1-ba96-2296041c7e27" />

<a id="porting-manually"></a>

### Portando manualmente

Adicione os arquivos-fonte do LVGL ao seu build. Copie `lvgl/lv_conf_template.h` para `lv_conf.h` ao lado do diretório `lvgl`,
mude o primeiro `#if 0` para `#if 1` e ajuste as configurações para o seu hardware.
Você também pode [configurar o LVGL](https://lvgl.io/docs/open/dev/integration/configuration) com Kconfig.

Este exemplo assume um display RGB565 de 320 × 240. Forneça as funções de inicialização do hardware, de temporização e de toque,
e as coordenadas da sua placa, e implemente a transferência de pixels em `my_flush_cb`.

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

## Contribuindo

Você pode contribuir compartilhando seu projeto, escrevendo exemplos, melhorando a documentação, corrigindo bugs
ou hospedando um projeto sob a organização LVGL.

Para uma descrição detalhada das oportunidades de contribuição, visite a seção [Contribuindo](https://lvgl.io/docs/open/dev/contributing)
da documentação.

Centenas de pessoas já contribuíram com o LVGL. Junte-se a nós! 🙂

<a id="license"></a>

## Licença

A biblioteca LVGL é distribuída sob a **licença MIT**, então você pode usá-la livremente tanto em
produtos de código aberto quanto comerciais sem royalties. Veja [`LICENCE.txt`](../LICENCE.txt).

Todas as bibliotecas de terceiros incluídas no LVGL também são lançadas sob licenças compatíveis com a MIT,
então você pode usar o LVGL e suas dependências com confiança.

O [LVGL Pro Editor e a CLI](https://lvgl.io/pro) possuem licenciamento separado.

- A licença **Community** é gratuita para uso não comercial e avaliação. Limites diários se aplicam aos comandos da CLI sob esta licença. Não é necessário fazer login na CLI para validar até 10 arquivos.
- O **uso comercial** requer uma licença paga do LVGL Pro. Veja os [planos e preços](https://lvgl.io/pro/pricing).
