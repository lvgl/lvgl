/**
 * @file lv_draw_sw_blend_to_argb8888.inc
 *
 * `inc` extension is used because this is not a standard header/source file.
 *
 * The blend algorithm for the 32 bit targets with an alpha channel. The straight and the
 * premultiplied targets mix colors differently, so the including file says how a pixel is
 * mixed, not only how it's stored:
 *
 * - `LV_BLEND_COLOR_FN`:        the name of the public color fill function
 * - `LV_BLEND_IMAGE_FN`:        the name of the public image blend function
 * - `LV_BLEND_HOOK(name)`:      maps an accelerator hook, e.g. `L8_BLEND_NORMAL_TO_ARGB8888`,
 *                               to a function-like macro returning an `lv_result_t`.
 *                               Return `LV_RESULT_INVALID` to use the C implementation.
 * - `lv_color_mix_alpha_cache_t` and `lv_color_mix_with_alpha_cache_init()`: the cache the
 *                               mix functions below can use to skip repeated work
 *
 * The colors given to the macros below are straight `lv_color32_t`, `alpha` holding the
 * coverage of the pixel (the image's alpha combined with opa and mask):
 *
 * - `DEST_PREPARE(c)`:          the color in the form `DEST_MIX()` takes
 * - `DEST_STORE(c)`:            the pixel to store when no mixing is needed: `c.alpha` is at
 *                               least `LV_OPA_MAX`, or the destination is transparent
 * - `DEST_MIX(fg, bg, cache)`:  mix a prepared color into a destination pixel, all cases
 * - `DEST_MIX_MID(fg, bg, cache)`: the same, when `fg.alpha` is known to be between
 *                               `LV_OPA_MIN` and `LV_OPA_MAX` and `bg.alpha` above `LV_OPA_MIN`
 * - `DEST_MIX_LUMI(lumi, dest_px, mix)`: mix a gray level into `dest_px`, in place
 * - `DEST_BLEND_NON_NORMAL(dest_px, c, mode, cache)`: blend a color into `dest_px` with an
 *                               other blend mode than `LV_BLEND_MODE_NORMAL`, in place
 * - `DEST_MIX_PREMULTIPLIED_SRC(src, bg, scale, ae, cache)`: mix a premultiplied source pixel
 *                               into a destination pixel. `scale` is the opa and mask the
 *                               channels still need, `ae` the resulting alpha.
 */

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

#if LV_DRAW_SW_SUPPORT_AL88
    static void /* LV_ATTRIBUTE_FAST_MEM */ al88_image_blend(lv_draw_sw_blend_image_dsc_t * dsc);
#endif

#if LV_DRAW_SW_SUPPORT_I1
    static void /* LV_ATTRIBUTE_FAST_MEM */ i1_image_blend(lv_draw_sw_blend_image_dsc_t * dsc);

    static inline uint8_t /* LV_ATTRIBUTE_FAST_MEM */ get_bit(const uint8_t * buf, int32_t bit_idx);
#endif

#if LV_DRAW_SW_SUPPORT_L8
    static void /* LV_ATTRIBUTE_FAST_MEM */ l8_image_blend(lv_draw_sw_blend_image_dsc_t * dsc);
#endif

#if LV_DRAW_SW_SUPPORT_RGB565
    static void /* LV_ATTRIBUTE_FAST_MEM */ rgb565_image_blend(lv_draw_sw_blend_image_dsc_t * dsc);
#endif

#if LV_DRAW_SW_SUPPORT_RGB565_SWAPPED
    static void /* LV_ATTRIBUTE_FAST_MEM */ rgb565_swapped_image_blend(lv_draw_sw_blend_image_dsc_t * dsc);
#endif

#if LV_DRAW_SW_SUPPORT_RGB888 || LV_DRAW_SW_SUPPORT_XRGB8888
static void /* LV_ATTRIBUTE_FAST_MEM */ rgb888_image_blend(lv_draw_sw_blend_image_dsc_t * dsc,
                                                           const uint8_t src_px_size);
#endif

#if LV_DRAW_SW_SUPPORT_ARGB8888
    static void /* LV_ATTRIBUTE_FAST_MEM */ argb8888_image_blend(lv_draw_sw_blend_image_dsc_t * dsc);
#endif

#if LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED
    static void /* LV_ATTRIBUTE_FAST_MEM */ argb8888_premultiplied_image_blend(lv_draw_sw_blend_image_dsc_t * dsc);
#endif

static inline void * /* LV_ATTRIBUTE_FAST_MEM */ drawbuf_next_row(const void * buf, uint32_t stride);

#if LV_DRAW_SW_SUPPORT_RGB565_SWAPPED
    static inline lv_color16_t /* LV_ATTRIBUTE_FAST_MEM */ lv_color16_from_u16(uint16_t raw);
#endif

/**********************
 *  STATIC VARIABLES
 **********************/

/**********************
 *      MACROS
 **********************/

/**
 * Store, mix or skip one pixel of a straight color `c` whose alpha is its coverage.
 * An opaque color or a transparent destination needs no mixing. A macro because -Os doesn't
 * inline helpers, and this runs on every pixel.
 */
#define ARGB8888_BLEND_PX(dest_px, c)                                               \
    do {                                                                            \
        if((c).alpha >= LV_OPA_MAX || (dest_px).alpha <= LV_OPA_MIN) {              \
            (dest_px) = DEST_STORE(c);                                              \
        }                                                                           \
        else if((c).alpha > LV_OPA_MIN) {                                           \
            (dest_px) = DEST_MIX_MID(DEST_PREPARE(c), dest_px, &cache);             \
        }                                                                           \
    } while(0)

/**
 * One masked pixel: leave it alone, store the color, or mix.
 * A macro because -Os doesn't inline helpers, and this runs on every pixel.
 *
 * A transparent mask leaves the destination alone. The mix would store the color if the
 * destination is transparent too, but such a pixel is invisible wherever it ends up, so the
 * extra test is not worth a branch here.
 */
#define ARGB8888_MASK_FILL_PX(dest_px, mask_val)                                \
    do {                                                                        \
        uint32_t a_ = (mask_val);                                               \
        if(a_ > LV_OPA_MIN) {                                                   \
            color_argb.alpha = (uint8_t)a_;                                     \
            if(a_ >= LV_OPA_MAX || (dest_px).alpha <= LV_OPA_MIN) {             \
                (dest_px) = DEST_STORE(color_argb);                             \
            }                                                                   \
            else {                                                              \
                (dest_px) = DEST_MIX_MID(DEST_PREPARE(color_argb), dest_px, &cache); \
            }                                                                   \
        }                                                                       \
    } while(0)

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void LV_ATTRIBUTE_FAST_MEM LV_BLEND_COLOR_FN(lv_draw_sw_blend_fill_dsc_t * dsc)
{
    int32_t w = dsc->dest_w;
    int32_t h = dsc->dest_h;
    lv_opa_t opa = dsc->opa;
    const lv_opa_t * mask = dsc->mask_buf;
    int32_t mask_stride = dsc->mask_stride;
    int32_t dest_stride = dsc->dest_stride;

    lv_color_mix_alpha_cache_t cache;
    lv_color_mix_with_alpha_cache_init(&cache);

    int32_t x;
    int32_t y;

    LV_UNUSED(w);
    LV_UNUSED(h);
    LV_UNUSED(x);
    LV_UNUSED(y);
    LV_UNUSED(opa);
    LV_UNUSED(mask);
    LV_UNUSED(mask_stride);
    LV_UNUSED(dest_stride);

    /*Simple fill*/
    if(mask == NULL && opa >= LV_OPA_MAX) {
        if(LV_RESULT_INVALID == LV_BLEND_HOOK(COLOR_BLEND_TO_ARGB8888)(dsc)) {
            uint32_t color32 = lv_color_to_u32(dsc->color);
            uint32_t * dest_buf = dsc->dest_buf;
            /* Treat the buffer as one long row when stride matches width*/
            if(dest_stride == w * 4) {
                w *= h;
                h = 1;
            }
            for(y = 0; y < h; y++) {
                for(x = 0; x < w - 15; x += 16) {
                    dest_buf[x + 0] = color32;
                    dest_buf[x + 1] = color32;
                    dest_buf[x + 2] = color32;
                    dest_buf[x + 3] = color32;

                    dest_buf[x + 4] = color32;
                    dest_buf[x + 5] = color32;
                    dest_buf[x + 6] = color32;
                    dest_buf[x + 7] = color32;

                    dest_buf[x + 8] = color32;
                    dest_buf[x + 9] = color32;
                    dest_buf[x + 10] = color32;
                    dest_buf[x + 11] = color32;

                    dest_buf[x + 12] = color32;
                    dest_buf[x + 13] = color32;
                    dest_buf[x + 14] = color32;
                    dest_buf[x + 15] = color32;
                }
                for(; x < w; x ++) {
                    dest_buf[x] = color32;
                }

                dest_buf = drawbuf_next_row(dest_buf, dest_stride);
            }
        }
    }
    /*Opacity only*/
    else if(mask == NULL && opa < LV_OPA_MAX) {
        if(LV_RESULT_INVALID == LV_BLEND_HOOK(COLOR_BLEND_TO_ARGB8888_WITH_OPA)(dsc)) {
            /*The color is the same for the whole area, so prepare it once*/
            lv_color32_t color_prep = DEST_PREPARE(lv_color_to_32(dsc->color, opa));
            lv_color32_t * dest_buf = dsc->dest_buf;

            for(y = 0; y < h; y++) {
                for(x = 0; x < w; x++) {
                    dest_buf[x] = DEST_MIX(color_prep, dest_buf[x], &cache);
                }

                dest_buf = drawbuf_next_row(dest_buf, dest_stride);
            }
        }
    }
    /*Masked with full opacity*/
    else if(mask && opa >= LV_OPA_MAX) {
        if(LV_RESULT_INVALID == LV_BLEND_HOOK(COLOR_BLEND_TO_ARGB8888_WITH_MASK)(dsc)) {
            lv_color32_t color_argb = lv_color_to_32(dsc->color, 0xff);
            lv_color32_t * dest_buf = dsc->dest_buf;
            /*Glyphs are a few pixels wide, where the alignment and tail handling of the
             *word based loop would cost more than it saves. Rounded corners and borders are
             *as wide as the widget and hold long runs of 0 and 255, where it pays off.*/
            if(w < 32) {
                for(y = 0; y < h; y++) {
                    for(x = 0; x < w; x++) {
                        ARGB8888_MASK_FILL_PX(dest_buf[x], mask[x]);
                    }
                    dest_buf = drawbuf_next_row(dest_buf, dest_stride);
                    mask += mask_stride;
                }
            }
            else {
                lv_color32_t color_opaque = color_argb;
                color_opaque.alpha = 0xff;
                for(y = 0; y < h; y++) {
                    /*Align the mask so that the word reads below are aligned too*/
                    for(x = 0; x < w && ((lv_uintptr_t)(mask + x) & 0x3); x++) {
                        ARGB8888_MASK_FILL_PX(dest_buf[x], mask[x]);
                    }
                    for(; x <= w - 4; x += 4) {
                        uint32_t mask32;
                        mask32 = ((const lv_draw_sw_word_t *)(mask + x))->u32;
                        if(mask32 == 0) continue;   /*Four transparent pixels*/
                        if(mask32 == 0xFFFFFFFF) {  /*Four opaque pixels*/
                            dest_buf[x + 0] = color_opaque;
                            dest_buf[x + 1] = color_opaque;
                            dest_buf[x + 2] = color_opaque;
                            dest_buf[x + 3] = color_opaque;
                            continue;
                        }
                        /*Read the bytes again rather than split `mask32`, so the byte
                         *order doesn't matter*/
                        ARGB8888_MASK_FILL_PX(dest_buf[x + 0], mask[x + 0]);
                        ARGB8888_MASK_FILL_PX(dest_buf[x + 1], mask[x + 1]);
                        ARGB8888_MASK_FILL_PX(dest_buf[x + 2], mask[x + 2]);
                        ARGB8888_MASK_FILL_PX(dest_buf[x + 3], mask[x + 3]);
                    }
                    for(; x < w; x++) {
                        ARGB8888_MASK_FILL_PX(dest_buf[x], mask[x]);
                    }
                    dest_buf = drawbuf_next_row(dest_buf, dest_stride);
                    mask += mask_stride;
                }
            }
        }
    }
    /*Masked with opacity*/
    else {
        if(LV_RESULT_INVALID == LV_BLEND_HOOK(COLOR_BLEND_TO_ARGB8888_MIX_MASK_OPA)(dsc)) {
            lv_color32_t color_argb = lv_color_to_32(dsc->color, opa);
            lv_color32_t * dest_buf = dsc->dest_buf;
            for(y = 0; y < h; y++) {
                for(x = 0; x < w; x++) {
                    ARGB8888_MASK_FILL_PX(dest_buf[x], LV_OPA_MIX2(mask[x], opa));
                }
                dest_buf = drawbuf_next_row(dest_buf, dest_stride);
                mask += mask_stride;
            }
        }
    }
}

#undef ARGB8888_MASK_FILL_PX

void LV_ATTRIBUTE_FAST_MEM LV_BLEND_IMAGE_FN(lv_draw_sw_blend_image_dsc_t * dsc)
{
    switch(dsc->src_color_format) {
#if LV_DRAW_SW_SUPPORT_RGB565
        case LV_COLOR_FORMAT_RGB565:
            rgb565_image_blend(dsc);
            break;
#endif
#if LV_DRAW_SW_SUPPORT_RGB565_SWAPPED
        case LV_COLOR_FORMAT_RGB565_SWAPPED:
            rgb565_swapped_image_blend(dsc);
            break;
#endif
#if LV_DRAW_SW_SUPPORT_RGB888
        case LV_COLOR_FORMAT_RGB888:
            rgb888_image_blend(dsc, 3);
            break;
#endif
#if LV_DRAW_SW_SUPPORT_XRGB8888
        case LV_COLOR_FORMAT_XRGB8888:
            rgb888_image_blend(dsc, 4);
            break;
#endif
#if LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED
        case LV_COLOR_FORMAT_ARGB8888_PREMULTIPLIED:
            argb8888_premultiplied_image_blend(dsc);
            break;
#endif
#if LV_DRAW_SW_SUPPORT_ARGB8888
        case LV_COLOR_FORMAT_ARGB8888:
            argb8888_image_blend(dsc);
            break;
#endif
#if LV_DRAW_SW_SUPPORT_L8
        case LV_COLOR_FORMAT_L8:
            l8_image_blend(dsc);
            break;
#endif
#if LV_DRAW_SW_SUPPORT_AL88
        case LV_COLOR_FORMAT_AL88:
            al88_image_blend(dsc);
            break;
#endif
#if LV_DRAW_SW_SUPPORT_I1
        case LV_COLOR_FORMAT_I1:
            i1_image_blend(dsc);
            break;
#endif
        default:
            LV_LOG_WARN("Not supported source color format 0x%02X", dsc->src_color_format);
            break;
    }
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

#if LV_DRAW_SW_SUPPORT_I1
static void LV_ATTRIBUTE_FAST_MEM i1_image_blend(lv_draw_sw_blend_image_dsc_t * dsc)
{
    int32_t w = dsc->dest_w;
    int32_t h = dsc->dest_h;
    lv_opa_t opa = dsc->opa;
    lv_color32_t * dest_buf_c32 = dsc->dest_buf;
    int32_t dest_stride = dsc->dest_stride;
    const uint8_t * src_buf_i1 = dsc->src_buf;
    int32_t src_stride = dsc->src_stride;
    const lv_opa_t * mask_buf = dsc->mask_buf;
    int32_t mask_stride = dsc->mask_stride;

    int32_t dest_x;
    int32_t src_x;
    int32_t y;

    if(dsc->blend_mode == LV_BLEND_MODE_NORMAL) {
        if(mask_buf == NULL && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(I1_BLEND_NORMAL_TO_ARGB8888)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                        uint8_t chan_val = get_bit(src_buf_i1, src_x) * 255;
                        dest_buf_c32[dest_x].alpha = chan_val;
                        dest_buf_c32[dest_x].red = chan_val;
                        dest_buf_c32[dest_x].green = chan_val;
                        dest_buf_c32[dest_x].blue = chan_val;
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_i1 = drawbuf_next_row(src_buf_i1, src_stride);
                }
            }
        }
        else if(mask_buf == NULL && opa < LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(I1_BLEND_NORMAL_TO_ARGB8888_WITH_OPA)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                        uint8_t chan_val = get_bit(src_buf_i1, src_x) * 255;
                        DEST_MIX_LUMI(chan_val, dest_buf_c32[dest_x], opa);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_i1 = drawbuf_next_row(src_buf_i1, src_stride);
                }
            }
        }
        else if(mask_buf && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(I1_BLEND_NORMAL_TO_ARGB8888_WITH_MASK)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                        uint8_t chan_val = get_bit(src_buf_i1, src_x) * 255;
                        DEST_MIX_LUMI(chan_val, dest_buf_c32[dest_x], mask_buf[src_x]);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_i1 = drawbuf_next_row(src_buf_i1, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
        else if(mask_buf && opa < LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(I1_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                        uint8_t chan_val = get_bit(src_buf_i1, src_x) * 255;
                        DEST_MIX_LUMI(chan_val, dest_buf_c32[dest_x], LV_OPA_MIX2(mask_buf[src_x], opa));
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_i1 = drawbuf_next_row(src_buf_i1, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
    }
    else {
        lv_color32_t src_argb;
        lv_color_mix_alpha_cache_t cache;
        lv_color_mix_with_alpha_cache_init(&cache);
        for(y = 0; y < h; y++) {
            for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                src_argb.red = get_bit(src_buf_i1, src_x) * 255;
                src_argb.green = src_argb.red;
                src_argb.blue = src_argb.red;
                if(mask_buf == NULL) src_argb.alpha = opa;
                else src_argb.alpha = LV_OPA_MIX2(mask_buf[dest_x], opa);
                DEST_BLEND_NON_NORMAL(dest_buf_c32[dest_x], src_argb, dsc->blend_mode, &cache);
            }
            if(mask_buf) mask_buf += mask_stride;
            dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
            src_buf_i1 = drawbuf_next_row(src_buf_i1, src_stride);
        }
    }
}
#endif

#if LV_DRAW_SW_SUPPORT_AL88
static void LV_ATTRIBUTE_FAST_MEM al88_image_blend(lv_draw_sw_blend_image_dsc_t * dsc)
{
    int32_t w = dsc->dest_w;
    int32_t h = dsc->dest_h;
    lv_opa_t opa = dsc->opa;
    lv_color32_t * dest_buf_c32 = dsc->dest_buf;
    int32_t dest_stride = dsc->dest_stride;
    const lv_color16a_t * src_buf_al88 = dsc->src_buf;
    int32_t src_stride = dsc->src_stride;
    const lv_opa_t * mask_buf = dsc->mask_buf;
    int32_t mask_stride = dsc->mask_stride;

    int32_t dest_x;
    int32_t src_x;
    int32_t y;

    if(dsc->blend_mode == LV_BLEND_MODE_NORMAL) {
        if(mask_buf == NULL && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(AL88_BLEND_NORMAL_TO_ARGB8888)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                        DEST_MIX_LUMI(src_buf_al88[src_x].lumi, dest_buf_c32[dest_x], src_buf_al88[src_x].alpha);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_al88 = drawbuf_next_row(src_buf_al88, src_stride);
                }
            }
        }
        else if(mask_buf == NULL && opa < LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(AL88_BLEND_NORMAL_TO_ARGB8888_WITH_OPA)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                        DEST_MIX_LUMI(src_buf_al88[src_x].lumi, dest_buf_c32[dest_x], LV_OPA_MIX2(src_buf_al88[src_x].alpha, opa));
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_al88 = drawbuf_next_row(src_buf_al88, src_stride);
                }
            }
        }
        else if(mask_buf && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(AL88_BLEND_NORMAL_TO_ARGB8888_WITH_MASK)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                        DEST_MIX_LUMI(src_buf_al88[src_x].lumi, dest_buf_c32[dest_x], LV_OPA_MIX2(src_buf_al88[src_x].alpha,
                                                                                                  mask_buf[src_x]));
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_al88 = drawbuf_next_row(src_buf_al88, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
        else if(mask_buf && opa < LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(AL88_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                        DEST_MIX_LUMI(src_buf_al88[src_x].lumi, dest_buf_c32[dest_x], LV_OPA_MIX3(src_buf_al88[src_x].alpha,
                                                                                                  mask_buf[src_x], opa));
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_al88 = drawbuf_next_row(src_buf_al88, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
    }
    else {
        lv_color32_t src_argb;
        lv_color_mix_alpha_cache_t cache;
        lv_color_mix_with_alpha_cache_init(&cache);
        for(y = 0; y < h; y++) {
            for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                src_argb.red = src_buf_al88[src_x].lumi;
                src_argb.green = src_buf_al88[src_x].lumi;
                src_argb.blue = src_buf_al88[src_x].lumi;
                if(mask_buf == NULL) src_argb.alpha = LV_OPA_MIX2(src_buf_al88[src_x].alpha, opa);
                else src_argb.alpha = LV_OPA_MIX3(src_buf_al88[src_x].alpha, mask_buf[dest_x], opa);
                DEST_BLEND_NON_NORMAL(dest_buf_c32[dest_x], src_argb, dsc->blend_mode, &cache);
            }
            if(mask_buf) mask_buf += mask_stride;
            dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
            src_buf_al88 = drawbuf_next_row(src_buf_al88, src_stride);
        }
    }
}

#endif

#if LV_DRAW_SW_SUPPORT_L8

static void LV_ATTRIBUTE_FAST_MEM l8_image_blend(lv_draw_sw_blend_image_dsc_t * dsc)
{
    int32_t w = dsc->dest_w;
    int32_t h = dsc->dest_h;
    lv_opa_t opa = dsc->opa;
    lv_color32_t * dest_buf_c32 = dsc->dest_buf;
    int32_t dest_stride = dsc->dest_stride;
    const uint8_t * src_buf_l8 = dsc->src_buf;
    int32_t src_stride = dsc->src_stride;
    const lv_opa_t * mask_buf = dsc->mask_buf;
    int32_t mask_stride = dsc->mask_stride;

    int32_t dest_x;
    int32_t src_x;
    int32_t y;

    if(dsc->blend_mode == LV_BLEND_MODE_NORMAL) {
        if(mask_buf == NULL && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(L8_BLEND_NORMAL_TO_ARGB8888)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                        dest_buf_c32[dest_x].alpha = 0xff;
                        dest_buf_c32[dest_x].red = src_buf_l8[src_x];
                        dest_buf_c32[dest_x].green = src_buf_l8[src_x];
                        dest_buf_c32[dest_x].blue = src_buf_l8[src_x];
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_l8 = drawbuf_next_row(src_buf_l8, src_stride);
                }
            }
        }
        else if(mask_buf == NULL && opa < LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(L8_BLEND_NORMAL_TO_ARGB8888_WITH_OPA)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                        DEST_MIX_LUMI(src_buf_l8[src_x], dest_buf_c32[dest_x], opa);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_l8 = drawbuf_next_row(src_buf_l8, src_stride);
                }
            }
        }
        else if(mask_buf && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(L8_BLEND_NORMAL_TO_ARGB8888_WITH_MASK)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                        DEST_MIX_LUMI(src_buf_l8[src_x], dest_buf_c32[dest_x], mask_buf[src_x]);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_l8 = drawbuf_next_row(src_buf_l8, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
        else if(mask_buf && opa < LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(L8_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                        DEST_MIX_LUMI(src_buf_l8[src_x], dest_buf_c32[dest_x], LV_OPA_MIX2(mask_buf[src_x], opa));
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_l8 = drawbuf_next_row(src_buf_l8, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
    }
    else {
        lv_color32_t src_argb;
        lv_color_mix_alpha_cache_t cache;
        lv_color_mix_with_alpha_cache_init(&cache);
        for(y = 0; y < h; y++) {
            for(dest_x = 0, src_x = 0; src_x < w; dest_x++, src_x++) {
                src_argb.red = src_buf_l8[src_x];
                src_argb.green = src_buf_l8[src_x];
                src_argb.blue = src_buf_l8[src_x];
                if(mask_buf == NULL) src_argb.alpha = opa;
                else src_argb.alpha = LV_OPA_MIX2(mask_buf[dest_x], opa);
                DEST_BLEND_NON_NORMAL(dest_buf_c32[dest_x], src_argb, dsc->blend_mode, &cache);
            }
            if(mask_buf) mask_buf += mask_stride;
            dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
            src_buf_l8 = drawbuf_next_row(src_buf_l8, src_stride);
        }
    }
}

#endif

#if LV_DRAW_SW_SUPPORT_RGB565

/**
 * One masked pixel of an RGB565 source. The color conversion is only worth doing once the
 * pixel is known to be visible.
 */
#define RGB565_TO_ARGB8888_MASK_PX(dest_px, src_px, mask_val)                       \
    do {                                                                            \
        uint32_t a_ = (mask_val);                                                   \
        if(a_ > LV_OPA_MIN) {                                                       \
            color_argb.alpha = (uint8_t)a_;                                         \
            color_argb.red = ((src_px).red * 2106) >> 8;   /*To make it rounded*/   \
            color_argb.green = ((src_px).green * 1037) >> 8;                        \
            color_argb.blue = ((src_px).blue * 2106) >> 8;                          \
            if(a_ >= LV_OPA_MAX || (dest_px).alpha <= LV_OPA_MIN) {                 \
                (dest_px) = DEST_STORE(color_argb);                                 \
            }                                                                       \
            else {                                                                  \
                (dest_px) = DEST_MIX_MID(DEST_PREPARE(color_argb), dest_px, &cache); \
            }                                                                       \
        }                                                                           \
    } while(0)

/**
 * The masked rows of an RGB565 source. Kept out of rgb565_image_blend() on purpose: inlined
 * there it pushes that function over the compiler's inline budget, and the unmasked loops
 * beside it lose their own inlining, which costs far more than this path saves.
 */
static void LV_ATTRIBUTE_FAST_MEM rgb565_masked_rows(lv_color32_t * dest_buf_c32, int32_t dest_stride,
                                                     const lv_color16_t * src_buf_c16, int32_t src_stride,
                                                     const lv_opa_t * mask_buf, int32_t mask_stride,
                                                     int32_t w, int32_t h,
                                                     lv_color_mix_alpha_cache_t * cache_p)
{
    lv_color32_t color_argb;
    lv_color_mix_alpha_cache_t cache = *cache_p;
    int32_t x;
    int32_t y;

    color_argb.alpha = 0xff;
    for(y = 0; y < h; y++) {
        /*The mask is the image's alpha plane, mostly 0 or 255. Wide rows test four mask bytes
         *with one word read; the four are spelled out because a `for(i = 0; i < 4; i++)` here
         *costs more than it saves.*/
        x = 0;
        if(w >= 32) {
            for(; x < w && ((lv_uintptr_t)(mask_buf + x) & 0x3); x++) {
                RGB565_TO_ARGB8888_MASK_PX(dest_buf_c32[x], src_buf_c16[x], mask_buf[x]);
            }
            for(; x <= w - 4; x += 4) {
                uint32_t m32;
                m32 = ((const lv_draw_sw_word_t *)(mask_buf + x))->u32;
                if(m32 == 0) continue;
                RGB565_TO_ARGB8888_MASK_PX(dest_buf_c32[x + 0], src_buf_c16[x + 0], mask_buf[x + 0]);
                RGB565_TO_ARGB8888_MASK_PX(dest_buf_c32[x + 1], src_buf_c16[x + 1], mask_buf[x + 1]);
                RGB565_TO_ARGB8888_MASK_PX(dest_buf_c32[x + 2], src_buf_c16[x + 2], mask_buf[x + 2]);
                RGB565_TO_ARGB8888_MASK_PX(dest_buf_c32[x + 3], src_buf_c16[x + 3], mask_buf[x + 3]);
            }
        }
        for(; x < w; x++) {
            RGB565_TO_ARGB8888_MASK_PX(dest_buf_c32[x], src_buf_c16[x], mask_buf[x]);
        }
        dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
        src_buf_c16 = drawbuf_next_row(src_buf_c16, src_stride);
        mask_buf += mask_stride;
    }
    *cache_p = cache;
}

#undef RGB565_TO_ARGB8888_MASK_PX

static void LV_ATTRIBUTE_FAST_MEM rgb565_image_blend(lv_draw_sw_blend_image_dsc_t * dsc)
{
    int32_t w = dsc->dest_w;
    int32_t h = dsc->dest_h;
    lv_opa_t opa = dsc->opa;
    lv_color32_t * dest_buf_c32 = dsc->dest_buf;
    int32_t dest_stride = dsc->dest_stride;
    const lv_color16_t * src_buf_c16 = (const lv_color16_t *) dsc->src_buf;
    int32_t src_stride = dsc->src_stride;
    const lv_opa_t * mask_buf = dsc->mask_buf;
    int32_t mask_stride = dsc->mask_stride;

    lv_color32_t color_argb;
    lv_color_mix_alpha_cache_t cache;
    lv_color_mix_with_alpha_cache_init(&cache);


    int32_t x;
    int32_t y;

    LV_UNUSED(color_argb);

    if(dsc->blend_mode == LV_BLEND_MODE_NORMAL) {
        if(mask_buf == NULL) {
            lv_result_t accelerated;
            if(opa >= LV_OPA_MAX) {
                accelerated = LV_BLEND_HOOK(RGB565_BLEND_NORMAL_TO_ARGB8888)(dsc);
            }
            else {
                accelerated = LV_BLEND_HOOK(RGB565_BLEND_NORMAL_TO_ARGB8888_WITH_OPA)(dsc);
            }
            if(LV_RESULT_INVALID == accelerated) {
                color_argb.alpha = opa;
                if(opa >= LV_OPA_MAX) {
                    /* Fast path, opaque foreground simply needs to be stored*/
                    for(y = 0; y < h; y++) {
                        for(x = 0; x < w; x++) {
                            color_argb.red = (src_buf_c16[x].red * 2106) >> 8;  /*To make it rounded*/
                            color_argb.green = (src_buf_c16[x].green * 1037) >> 8;
                            color_argb.blue = (src_buf_c16[x].blue * 2106) >> 8;
                            dest_buf_c32[x] = DEST_STORE(color_argb);
                        }
                        dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                        src_buf_c16 = drawbuf_next_row(src_buf_c16, src_stride);
                    }
                }
                else {
                    for(y = 0; y < h; y++) {
                        for(x = 0; x < w; x++) {
                            color_argb.red = (src_buf_c16[x].red * 2106) >> 8;  /*To make it rounded*/
                            color_argb.green = (src_buf_c16[x].green * 1037) >> 8;
                            color_argb.blue = (src_buf_c16[x].blue * 2106) >> 8;
                            dest_buf_c32[x] = DEST_MIX(DEST_PREPARE(color_argb), dest_buf_c32[x], &cache);
                        }
                        dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                        src_buf_c16 = drawbuf_next_row(src_buf_c16, src_stride);
                    }
                }
            }
        }
        else if(mask_buf && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(RGB565_BLEND_NORMAL_TO_ARGB8888_WITH_MASK)(dsc)) {
                rgb565_masked_rows(dest_buf_c32, dest_stride, src_buf_c16, src_stride,
                                   mask_buf, mask_stride, w, h, &cache);
            }
        }
        else {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(RGB565_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(x = 0; x < w; x++) {
                        color_argb.alpha = LV_OPA_MIX2(mask_buf[x], opa);
                        color_argb.red = (src_buf_c16[x].red * 2106) >> 8;  /*To make it rounded*/
                        color_argb.green = (src_buf_c16[x].green * 1037) >> 8;
                        color_argb.blue = (src_buf_c16[x].blue * 2106) >> 8;
                        dest_buf_c32[x] = DEST_MIX(DEST_PREPARE(color_argb), dest_buf_c32[x], &cache);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_c16 = drawbuf_next_row(src_buf_c16, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
    }
    else {
        lv_color32_t src_argb;
        for(y = 0; y < h; y++) {
            for(x = 0; x < w; x++) {
                src_argb.red = (src_buf_c16[x].red * 2106) >> 8;
                src_argb.green = (src_buf_c16[x].green * 1037) >> 8;
                src_argb.blue = (src_buf_c16[x].blue * 2106) >> 8;
                if(mask_buf == NULL) src_argb.alpha = opa;
                else src_argb.alpha = LV_OPA_MIX2(mask_buf[x], opa);
                DEST_BLEND_NON_NORMAL(dest_buf_c32[x], src_argb, dsc->blend_mode, &cache);
            }
            if(mask_buf) mask_buf += mask_stride;
            dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
            src_buf_c16 = drawbuf_next_row(src_buf_c16, src_stride);
        }
    }
}

#endif

#if LV_DRAW_SW_SUPPORT_RGB565_SWAPPED

static void LV_ATTRIBUTE_FAST_MEM rgb565_swapped_image_blend(lv_draw_sw_blend_image_dsc_t * dsc)
{
    int32_t w = dsc->dest_w;
    int32_t h = dsc->dest_h;
    lv_opa_t opa = dsc->opa;
    lv_color32_t * dest_buf_c32 = dsc->dest_buf;
    int32_t dest_stride = dsc->dest_stride;
    const uint16_t * src_buf_u16 = dsc->src_buf;
    int32_t src_stride = dsc->src_stride;
    const lv_opa_t * mask_buf = dsc->mask_buf;
    int32_t mask_stride = dsc->mask_stride;

    lv_color32_t color_argb;
    lv_color_mix_alpha_cache_t cache;
    lv_color_mix_with_alpha_cache_init(&cache);

    int32_t x;
    int32_t y;

    LV_UNUSED(color_argb);

    uint16_t raw;
    lv_color16_t px;

    if(dsc->blend_mode == LV_BLEND_MODE_NORMAL) {
        if(mask_buf == NULL) {
            lv_result_t accelerated;
            if(opa >= LV_OPA_MAX) {
                accelerated = LV_BLEND_HOOK(RGB565_SWAPPED_BLEND_NORMAL_TO_ARGB8888)(dsc);
            }
            else {
                accelerated = LV_BLEND_HOOK(RGB565_SWAPPED_BLEND_NORMAL_TO_ARGB8888_WITH_OPA)(dsc);
            }
            if(LV_RESULT_INVALID == accelerated) {
                color_argb.alpha = opa;
                if(opa >= LV_OPA_MAX) {
                    /* Fast path, opaque foreground simply needs to be stored*/
                    for(y = 0; y < h; y++) {
                        for(x = 0; x < w; x++) {
                            raw = lv_color_swap_16(src_buf_u16[x]);                        /* swap byte order */
                            px = lv_color16_from_u16(raw);
                            color_argb.red = (px.red * 2106) >> 8;  /*To make it rounded*/
                            color_argb.green = (px.green * 1037) >> 8;
                            color_argb.blue = (px.blue * 2106) >> 8;
                            dest_buf_c32[x] = DEST_STORE(color_argb);
                        }
                        dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                        src_buf_u16 = drawbuf_next_row(src_buf_u16, src_stride);
                    }
                }
                else {
                    for(y = 0; y < h; y++) {
                        for(x = 0; x < w; x++) {
                            raw = lv_color_swap_16(src_buf_u16[x]);                        /* swap byte order */
                            px = lv_color16_from_u16(raw);
                            color_argb.red = (px.red * 2106) >> 8;  /*To make it rounded*/
                            color_argb.green = (px.green * 1037) >> 8;
                            color_argb.blue = (px.blue * 2106) >> 8;
                            dest_buf_c32[x] = DEST_MIX(DEST_PREPARE(color_argb), dest_buf_c32[x], &cache);
                        }
                        dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                        src_buf_u16 = drawbuf_next_row(src_buf_u16, src_stride);
                    }
                }
            }
        }
        else if(mask_buf && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(RGB565_SWAPPED_BLEND_NORMAL_TO_ARGB8888_WITH_MASK)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(x = 0; x < w; x++) {
                        color_argb.alpha = mask_buf[x];
                        raw = lv_color_swap_16(src_buf_u16[x]);                        /* swap byte order */
                        px = lv_color16_from_u16(raw);
                        color_argb.red = (px.red * 2106) >> 8;  /*To make it rounded*/
                        color_argb.green = (px.green * 1037) >> 8;
                        color_argb.blue = (px.blue * 2106) >> 8;
                        /*Store opaque pixels as they are, so that they don't lose a step to the
                         *premultiply rounding*/
                        if(color_argb.alpha >= LV_OPA_MAX) {
                            dest_buf_c32[x] = DEST_STORE(color_argb);
                        }
                        else {
                            dest_buf_c32[x] = DEST_MIX(DEST_PREPARE(color_argb), dest_buf_c32[x], &cache);
                        }
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_u16 = drawbuf_next_row(src_buf_u16, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
        else {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(RGB565_SWAPPED_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(x = 0; x < w; x++) {
                        color_argb.alpha = LV_OPA_MIX2(mask_buf[x], opa);
                        raw = lv_color_swap_16(src_buf_u16[x]);                        /* swap byte order */
                        px = lv_color16_from_u16(raw);
                        color_argb.red = (px.red * 2106) >> 8;  /*To make it rounded*/
                        color_argb.green = (px.green * 1037) >> 8;
                        color_argb.blue = (px.blue * 2106) >> 8;
                        dest_buf_c32[x] = DEST_MIX(DEST_PREPARE(color_argb), dest_buf_c32[x], &cache);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_u16 = drawbuf_next_row(src_buf_u16, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
    }
    else {
        lv_color32_t src_argb;
        for(y = 0; y < h; y++) {
            for(x = 0; x < w; x++) {
                raw = lv_color_swap_16(src_buf_u16[x]);                        /* swap byte order */
                px = lv_color16_from_u16(raw);
                src_argb.red = (px.red * 2106) >> 8;
                src_argb.green = (px.green * 1037) >> 8;
                src_argb.blue = (px.blue * 2106) >> 8;
                if(mask_buf == NULL) src_argb.alpha = opa;
                else src_argb.alpha = LV_OPA_MIX2(mask_buf[x], opa);
                DEST_BLEND_NON_NORMAL(dest_buf_c32[x], src_argb, dsc->blend_mode, &cache);
            }
            if(mask_buf) mask_buf += mask_stride;
            dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
            src_buf_u16 = drawbuf_next_row(src_buf_u16, src_stride);
        }
    }
}

#endif

#if LV_DRAW_SW_SUPPORT_RGB888 || LV_DRAW_SW_SUPPORT_XRGB8888

static void LV_ATTRIBUTE_FAST_MEM rgb888_image_blend(lv_draw_sw_blend_image_dsc_t * dsc, const uint8_t src_px_size)
{
    int32_t w = dsc->dest_w;
    int32_t h = dsc->dest_h;
    lv_opa_t opa = dsc->opa;
    lv_color32_t * dest_buf_c32 = dsc->dest_buf;
    int32_t dest_stride = dsc->dest_stride;
    const uint8_t * src_buf = dsc->src_buf;
    int32_t src_stride = dsc->src_stride;
    const lv_opa_t * mask_buf = dsc->mask_buf;
    int32_t mask_stride = dsc->mask_stride;

    lv_color32_t color_argb;
    lv_color_mix_alpha_cache_t cache;
    lv_color_mix_with_alpha_cache_init(&cache);

    int32_t dest_x;
    int32_t src_x;
    int32_t y;

    LV_UNUSED(color_argb);

    if(dsc->blend_mode == LV_BLEND_MODE_NORMAL) {
        /*Special case*/
        if(mask_buf == NULL && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(RGB888_BLEND_NORMAL_TO_ARGB8888)(dsc, src_px_size)) {
                if(src_px_size == 4) {
                    uint32_t line_in_bytes = w * 4;
                    for(y = 0; y < h; y++) {
                        lv_memcpy(dest_buf_c32, src_buf, line_in_bytes);
                        dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                        src_buf = drawbuf_next_row(src_buf, src_stride);
                    }
                }
                else if(src_px_size == 3) {
                    for(y = 0; y < h; y++) {
                        for(dest_x = 0, src_x = 0; dest_x < w; dest_x++, src_x += 3) {
                            dest_buf_c32[dest_x].red = src_buf[src_x + 2];
                            dest_buf_c32[dest_x].green = src_buf[src_x + 1];
                            dest_buf_c32[dest_x].blue = src_buf[src_x + 0];
                            dest_buf_c32[dest_x].alpha = 0xff;
                        }
                        dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                        src_buf = drawbuf_next_row(src_buf, src_stride);
                    }
                }
            }
        }
        if(mask_buf == NULL && opa < LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(RGB888_BLEND_NORMAL_TO_ARGB8888_WITH_OPA)(dsc, src_px_size)) {
                color_argb.alpha = opa;
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; dest_x < w; dest_x++, src_x += src_px_size) {
                        color_argb.red = src_buf[src_x + 2];
                        color_argb.green = src_buf[src_x + 1];
                        color_argb.blue = src_buf[src_x + 0];
                        dest_buf_c32[dest_x] = DEST_MIX(DEST_PREPARE(color_argb), dest_buf_c32[dest_x], &cache);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf = drawbuf_next_row(src_buf, src_stride);
                }
            }
        }
        if(mask_buf && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(RGB888_BLEND_NORMAL_TO_ARGB8888_WITH_MASK)(dsc, src_px_size)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; dest_x < w; dest_x++, src_x += src_px_size) {
                        color_argb.alpha = mask_buf[dest_x];
                        color_argb.red = src_buf[src_x + 2];
                        color_argb.green = src_buf[src_x + 1];
                        color_argb.blue = src_buf[src_x + 0];
                        dest_buf_c32[dest_x] = DEST_MIX(DEST_PREPARE(color_argb), dest_buf_c32[dest_x], &cache);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf = drawbuf_next_row(src_buf, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
        if(mask_buf && opa < LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(RGB888_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA)(dsc, src_px_size)) {
                for(y = 0; y < h; y++) {
                    for(dest_x = 0, src_x = 0; dest_x < w; dest_x++, src_x += src_px_size) {
                        color_argb.alpha = (opa * mask_buf[dest_x]) >> 8;
                        color_argb.red = src_buf[src_x + 2];
                        color_argb.green = src_buf[src_x + 1];
                        color_argb.blue = src_buf[src_x + 0];
                        dest_buf_c32[dest_x] = DEST_MIX(DEST_PREPARE(color_argb), dest_buf_c32[dest_x], &cache);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf = drawbuf_next_row(src_buf, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
    }
    else {
        lv_color32_t src_argb;
        for(y = 0; y < h; y++) {
            for(dest_x = 0, src_x = 0; dest_x < w; dest_x++, src_x += src_px_size) {
                src_argb.red = src_buf[src_x + 2];
                src_argb.green = src_buf[src_x + 1];
                src_argb.blue = src_buf[src_x + 0];
                if(mask_buf == NULL) src_argb.alpha = opa;
                else src_argb.alpha = LV_OPA_MIX2(mask_buf[dest_x], opa);

                DEST_BLEND_NON_NORMAL(dest_buf_c32[dest_x], src_argb, dsc->blend_mode, &cache);
            }
            if(mask_buf) mask_buf += mask_stride;
            dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
            src_buf = drawbuf_next_row(src_buf, src_stride);
        }
    }
}

#endif

#if LV_DRAW_SW_SUPPORT_ARGB8888

static void LV_ATTRIBUTE_FAST_MEM argb8888_image_blend(lv_draw_sw_blend_image_dsc_t * dsc)
{
    int32_t w = dsc->dest_w;
    int32_t h = dsc->dest_h;
    lv_opa_t opa = dsc->opa;
    lv_color32_t * dest_buf_c32 = dsc->dest_buf;
    int32_t dest_stride = dsc->dest_stride;
    const lv_color32_t * src_buf_c32 = dsc->src_buf;
    int32_t src_stride = dsc->src_stride;
    const lv_opa_t * mask_buf = dsc->mask_buf;
    int32_t mask_stride = dsc->mask_stride;

    lv_color32_t color_argb;
    lv_color_mix_alpha_cache_t cache;
    lv_color_mix_with_alpha_cache_init(&cache);

    int32_t x;
    int32_t y;

    if(dsc->blend_mode == LV_BLEND_MODE_NORMAL) {
        if(mask_buf == NULL && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(ARGB8888_BLEND_NORMAL_TO_ARGB8888)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(x = 0; x < w; x++) {
                        color_argb = src_buf_c32[x];
                        ARGB8888_BLEND_PX(dest_buf_c32[x], color_argb);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_c32 = drawbuf_next_row(src_buf_c32, src_stride);
                }
            }
        }
        else if(mask_buf == NULL && opa < LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(ARGB8888_BLEND_NORMAL_TO_ARGB8888_WITH_OPA)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(x = 0; x < w; x++) {
                        color_argb = src_buf_c32[x];
                        color_argb.alpha = LV_OPA_MIX2(color_argb.alpha, opa);
                        ARGB8888_BLEND_PX(dest_buf_c32[x], color_argb);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_c32 = drawbuf_next_row(src_buf_c32, src_stride);
                }
            }
        }
        else if(mask_buf && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(ARGB8888_BLEND_NORMAL_TO_ARGB8888_WITH_MASK)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(x = 0; x < w; x++) {
                        color_argb = src_buf_c32[x];
                        color_argb.alpha = LV_OPA_MIX2(color_argb.alpha, mask_buf[x]);
                        ARGB8888_BLEND_PX(dest_buf_c32[x], color_argb);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_c32 = drawbuf_next_row(src_buf_c32, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
        else if(mask_buf && opa < LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(ARGB8888_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(x = 0; x < w; x++) {
                        color_argb = src_buf_c32[x];
                        color_argb.alpha = LV_OPA_MIX3(color_argb.alpha, opa, mask_buf[x]);
                        ARGB8888_BLEND_PX(dest_buf_c32[x], color_argb);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_c32 = drawbuf_next_row(src_buf_c32, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
    }
    else {
        for(y = 0; y < h; y++) {
            for(x = 0; x < w; x++) {
                color_argb = src_buf_c32[x];
                if(mask_buf == NULL) color_argb.alpha = LV_OPA_MIX2(color_argb.alpha, opa);
                else color_argb.alpha = LV_OPA_MIX3(color_argb.alpha, mask_buf[x], opa);
                DEST_BLEND_NON_NORMAL(dest_buf_c32[x], color_argb, dsc->blend_mode, &cache);
            }
            if(mask_buf) mask_buf += mask_stride;
            dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
            src_buf_c32 = drawbuf_next_row(src_buf_c32, src_stride);
        }
    }
}

#endif

#if LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED

static void LV_ATTRIBUTE_FAST_MEM argb8888_premultiplied_image_blend(lv_draw_sw_blend_image_dsc_t * dsc)
{
    int32_t w = dsc->dest_w;
    int32_t h = dsc->dest_h;
    lv_opa_t opa = dsc->opa;
    lv_color32_t * dest_buf_c32 = dsc->dest_buf;
    int32_t dest_stride = dsc->dest_stride;
    const lv_color32_t * src_buf_c32 = dsc->src_buf;
    int32_t src_stride = dsc->src_stride;
    const lv_opa_t * mask_buf = dsc->mask_buf;
    int32_t mask_stride = dsc->mask_stride;

    lv_color32_t color_argb;
    lv_color_mix_alpha_cache_t cache;
    lv_color_mix_with_alpha_cache_init(&cache);

    int32_t x;
    int32_t y;

    if(dsc->blend_mode == LV_BLEND_MODE_NORMAL) {
        if(mask_buf == NULL && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(x = 0; x < w; x++) {
                        if(src_buf_c32[x].alpha != 0) {
                            dest_buf_c32[x] = DEST_MIX_PREMULTIPLIED_SRC(src_buf_c32[x], dest_buf_c32[x], 255,
                                                                         src_buf_c32[x].alpha, &cache);
                        }
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_c32 = drawbuf_next_row(src_buf_c32, src_stride);
                }
            }
        }
        else if(mask_buf == NULL && opa < LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_WITH_OPA)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(x = 0; x < w; x++) {
                        dest_buf_c32[x] = DEST_MIX_PREMULTIPLIED_SRC(src_buf_c32[x], dest_buf_c32[x], opa,
                                                                     LV_OPA_MIX2(src_buf_c32[x].alpha, opa), &cache);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_c32 = drawbuf_next_row(src_buf_c32, src_stride);
                }
            }
        }
        else if(mask_buf && opa >= LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_WITH_MASK)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(x = 0; x < w; x++) {
                        dest_buf_c32[x] = DEST_MIX_PREMULTIPLIED_SRC(src_buf_c32[x], dest_buf_c32[x], mask_buf[x],
                                                                     LV_OPA_MIX2(src_buf_c32[x].alpha, mask_buf[x]), &cache);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_c32 = drawbuf_next_row(src_buf_c32, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
        else if(mask_buf && opa < LV_OPA_MAX) {
            if(LV_RESULT_INVALID == LV_BLEND_HOOK(ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA)(dsc)) {
                for(y = 0; y < h; y++) {
                    for(x = 0; x < w; x++) {
                        dest_buf_c32[x] = DEST_MIX_PREMULTIPLIED_SRC(src_buf_c32[x], dest_buf_c32[x],
                                                                     LV_OPA_MIX2(opa, mask_buf[x]),
                                                                     LV_OPA_MIX3(src_buf_c32[x].alpha, mask_buf[x], opa),
                                                                     &cache);
                    }
                    dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
                    src_buf_c32 = drawbuf_next_row(src_buf_c32, src_stride);
                    mask_buf += mask_stride;
                }
            }
        }
    }
    else {
        for(y = 0; y < h; y++) {
            for(x = 0; x < w; x++) {
                /* Unpremultiply the source color by using the reciprocal of the alpha */
                color_argb = src_buf_c32[x];
                if(color_argb.alpha != 0) {
                    uint16_t reciprocal_alpha = (255 * 256) / color_argb.alpha;
                    color_argb.red = (color_argb.red * reciprocal_alpha) >> 8;
                    color_argb.green = (color_argb.green * reciprocal_alpha) >> 8;
                    color_argb.blue = (color_argb.blue * reciprocal_alpha) >> 8;
                }
                if(mask_buf == NULL) {
                    color_argb.alpha = LV_OPA_MIX2(color_argb.alpha, opa);
                }
                else {
                    color_argb.alpha = LV_OPA_MIX3(color_argb.alpha, mask_buf[x], opa);
                }

                DEST_BLEND_NON_NORMAL(dest_buf_c32[x], color_argb, dsc->blend_mode, &cache);
            }
            if(mask_buf) mask_buf += mask_stride;
            dest_buf_c32 = drawbuf_next_row(dest_buf_c32, dest_stride);
            src_buf_c32 = drawbuf_next_row(src_buf_c32, src_stride);
        }
    }
}

#endif

#undef ARGB8888_BLEND_PX

#if LV_DRAW_SW_SUPPORT_I1

static inline uint8_t LV_ATTRIBUTE_FAST_MEM get_bit(const uint8_t * buf, int32_t bit_idx)
{
    return (buf[bit_idx / 8] >> (7 - (bit_idx % 8))) & 1;
}

#endif

static inline void * LV_ATTRIBUTE_FAST_MEM drawbuf_next_row(const void * buf, uint32_t stride)
{
    return (void *)((uint8_t *)buf + stride);
}

#if LV_DRAW_SW_SUPPORT_RGB565_SWAPPED
static inline lv_color16_t LV_ATTRIBUTE_FAST_MEM lv_color16_from_u16(uint16_t raw)
{
    lv_color16_t c;
    c.red = (raw >> 11) & 0x1F;
    c.green = (raw >> 5) & 0x3F;
    c.blue = raw & 0x1F;
    return c;
}
#endif
