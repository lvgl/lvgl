/**
 * @file lv_draw_sw_blend_to_argb8888_premultiplied.c
 *
 */

/*********************
 *      INCLUDES
 *********************/
#include "lv_draw_sw_blend_to_argb8888_premultiplied.h"
#if LV_USE_DRAW_SW

#if LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED

#include "lv_draw_sw_blend_private.h"

/*********************
 *      DEFINES
 *********************/

/*Unset accelerator hooks fall back to the C implementation*/
#ifndef LV_DRAW_SW_ARGB8888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED
    #define   LV_DRAW_SW_ARGB8888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED(...)             LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_ARGB8888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_OPA
    #define   LV_DRAW_SW_ARGB8888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_OPA(...)             LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_ARGB8888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_MASK
    #define   LV_DRAW_SW_ARGB8888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_MASK(...)             LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_ARGB8888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_MIX_MASK_OPA
    #define   LV_DRAW_SW_ARGB8888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_MIX_MASK_OPA(...)             LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_RGB888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED
    #define   LV_DRAW_SW_RGB888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED(...)             LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_RGB888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_OPA
    #define   LV_DRAW_SW_RGB888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_OPA(...)             LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_RGB888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_MASK
    #define   LV_DRAW_SW_RGB888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_MASK(...)             LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_RGB888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_MIX_MASK_OPA
    #define   LV_DRAW_SW_RGB888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_MIX_MASK_OPA(...)             LV_RESULT_INVALID
#endif


#ifndef LV_DRAW_SW_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED
    #define   LV_DRAW_SW_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED(...)             LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_OPA
    #define   LV_DRAW_SW_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_OPA(...)             LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_MASK
    #define   LV_DRAW_SW_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_MASK(...)             LV_RESULT_INVALID
#endif

#ifndef LV_DRAW_SW_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_MIX_MASK_OPA
    #define   LV_DRAW_SW_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_MIX_MASK_OPA(...)             LV_RESULT_INVALID
#endif

/**********************
 *      TYPEDEFS
 **********************/

typedef struct {
    lv_color32_t fg_saved;
    lv_color32_t bg_saved;
    lv_color32_t res_saved;
    lv_opa_t res_alpha_saved;
    lv_opa_t ratio_saved;
} lv_color_mix_alpha_cache_t;

/**********************
 *  STATIC PROTOTYPES
 **********************/

static inline lv_color32_t /* LV_ATTRIBUTE_FAST_MEM */ premultiply(lv_color32_t c);

static inline lv_color32_t /* LV_ATTRIBUTE_FAST_MEM */ store_px(lv_color32_t c);

static inline lv_color32_t lv_color_32_32_mix_premul(lv_color32_t fg, lv_color32_t bg,
                                                     lv_color_mix_alpha_cache_t * cache);

static inline lv_color32_t /* LV_ATTRIBUTE_FAST_MEM */ premul_over_semi_transparent_bg(lv_color32_t fg,
                                                                                       lv_color32_t bg);

static inline void /* LV_ATTRIBUTE_FAST_MEM */ lv_color_8_32_mix_premul(uint8_t lumi, lv_color32_t * dest, uint8_t mix);

static inline lv_color32_t /* LV_ATTRIBUTE_FAST_MEM */ lv_color_32_32_mix_premul_scaled(lv_color32_t src,
                                                                                        lv_color32_t bg, uint8_t scale,
                                                                                        uint8_t ae,
                                                                                        lv_color_mix_alpha_cache_t * cache);

static void lv_color_mix_with_alpha_cache_init(lv_color_mix_alpha_cache_t * cache);

static inline void /* LV_ATTRIBUTE_FAST_MEM */ blend_non_normal_pixel_premultiplied(
    lv_color32_t * dest, lv_color32_t src, lv_blend_mode_t mode, lv_color_mix_alpha_cache_t * cache);

/*********************
 *  TEMPLATE INSTANCE
 *********************/

#define LV_BLEND_COLOR_FN       lv_draw_sw_blend_color_to_argb8888_premultiplied
#define LV_BLEND_IMAGE_FN       lv_draw_sw_blend_image_to_argb8888_premultiplied

/*The template names the hooks after the straight target. Map the ones this target has to
 *their `..._TO_ARGB8888_PREMULTIPLIED` names, so a custom assembly include can still define
 *them, and use the C implementation for the rest*/
#define LV_BLEND_NO_HOOK(...)   LV_RESULT_INVALID
#define LV_BLEND_HOOK(name)     LV_BLEND_HOOK_##name

#define LV_BLEND_HOOK_COLOR_BLEND_TO_ARGB8888                              LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_COLOR_BLEND_TO_ARGB8888_WITH_OPA                     LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_COLOR_BLEND_TO_ARGB8888_WITH_MASK                    LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_COLOR_BLEND_TO_ARGB8888_MIX_MASK_OPA                 LV_BLEND_NO_HOOK

#define LV_BLEND_HOOK_I1_BLEND_NORMAL_TO_ARGB8888                          LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_I1_BLEND_NORMAL_TO_ARGB8888_WITH_OPA                 LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_I1_BLEND_NORMAL_TO_ARGB8888_WITH_MASK                LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_I1_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA             LV_BLEND_NO_HOOK

#define LV_BLEND_HOOK_AL88_BLEND_NORMAL_TO_ARGB8888                        LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_AL88_BLEND_NORMAL_TO_ARGB8888_WITH_OPA               LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_AL88_BLEND_NORMAL_TO_ARGB8888_WITH_MASK              LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_AL88_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA           LV_BLEND_NO_HOOK

#define LV_BLEND_HOOK_L8_BLEND_NORMAL_TO_ARGB8888                          LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_L8_BLEND_NORMAL_TO_ARGB8888_WITH_OPA                 LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_L8_BLEND_NORMAL_TO_ARGB8888_WITH_MASK                LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_L8_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA             LV_BLEND_NO_HOOK

#define LV_BLEND_HOOK_RGB565_BLEND_NORMAL_TO_ARGB8888                      LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_RGB565_BLEND_NORMAL_TO_ARGB8888_WITH_OPA             LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_RGB565_BLEND_NORMAL_TO_ARGB8888_WITH_MASK            LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_RGB565_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA         LV_BLEND_NO_HOOK

#define LV_BLEND_HOOK_RGB565_SWAPPED_BLEND_NORMAL_TO_ARGB8888              LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_RGB565_SWAPPED_BLEND_NORMAL_TO_ARGB8888_WITH_OPA     LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_RGB565_SWAPPED_BLEND_NORMAL_TO_ARGB8888_WITH_MASK    LV_BLEND_NO_HOOK
#define LV_BLEND_HOOK_RGB565_SWAPPED_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA LV_BLEND_NO_HOOK

#define LV_BLEND_HOOK_RGB888_BLEND_NORMAL_TO_ARGB8888                      LV_DRAW_SW_RGB888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED
#define LV_BLEND_HOOK_RGB888_BLEND_NORMAL_TO_ARGB8888_WITH_OPA             LV_DRAW_SW_RGB888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_OPA
#define LV_BLEND_HOOK_RGB888_BLEND_NORMAL_TO_ARGB8888_WITH_MASK            LV_DRAW_SW_RGB888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_MASK
#define LV_BLEND_HOOK_RGB888_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA         LV_DRAW_SW_RGB888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_MIX_MASK_OPA

#define LV_BLEND_HOOK_ARGB8888_BLEND_NORMAL_TO_ARGB8888                    LV_DRAW_SW_ARGB8888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED
#define LV_BLEND_HOOK_ARGB8888_BLEND_NORMAL_TO_ARGB8888_WITH_OPA           LV_DRAW_SW_ARGB8888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_OPA
#define LV_BLEND_HOOK_ARGB8888_BLEND_NORMAL_TO_ARGB8888_WITH_MASK          LV_DRAW_SW_ARGB8888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_MASK
#define LV_BLEND_HOOK_ARGB8888_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA       LV_DRAW_SW_ARGB8888_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_MIX_MASK_OPA

#define LV_BLEND_HOOK_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888      LV_DRAW_SW_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED
#define LV_BLEND_HOOK_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_WITH_OPA LV_DRAW_SW_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_OPA
#define LV_BLEND_HOOK_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_WITH_MASK LV_DRAW_SW_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_WITH_MASK
#define LV_BLEND_HOOK_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_MIX_MASK_OPA LV_DRAW_SW_ARGB8888_PREMULTIPLIED_BLEND_NORMAL_TO_ARGB8888_PREMULTIPLIED_MIX_MASK_OPA

/*Premultiplied alpha: the colors are premultiplied before mixing them*/
#define DEST_PREPARE(c)                             premultiply(c)
#define DEST_STORE(c)                               store_px(c)
#define DEST_MIX(fg, bg, cache)                     lv_color_32_32_mix_premul(fg, bg, cache)
#define DEST_MIX_MID(fg, bg, cache)                 lv_color_32_32_mix_premul(fg, bg, cache)
#define DEST_MIX_LUMI(lumi, dest_px, mix)           lv_color_8_32_mix_premul(lumi, &(dest_px), mix)
#define DEST_BLEND_NON_NORMAL(dest_px, c, mode, cache)  \
    blend_non_normal_pixel_premultiplied(&(dest_px), premultiply(c), mode, cache)
#define DEST_MIX_PREMULTIPLIED_SRC(src, bg, scale, ae, cache) \
    lv_color_32_32_mix_premul_scaled(src, bg, scale, ae, cache)

#include "lv_draw_sw_blend_to_argb8888.inc"

/**********************
 *   STATIC FUNCTIONS
 **********************/

/**
 * Scale the channels of a straight color by its alpha, so that it can be mixed into a
 * premultiplied pixel.
 */
static inline lv_color32_t LV_ATTRIBUTE_FAST_MEM premultiply(lv_color32_t c)
{
    c.red   = (c.red   * c.alpha) >> 8;
    c.green = (c.green * c.alpha) >> 8;
    c.blue  = (c.blue  * c.alpha) >> 8;
    return c;
}

/**
 * The pixel to store for a straight color that needs no mixing. An (almost) opaque color gets
 * alpha 255, so that its channels, stored as they are, form a valid premultiplied pixel. Over a
 * transparent destination the color is premultiplied.
 */
static inline lv_color32_t LV_ATTRIBUTE_FAST_MEM store_px(lv_color32_t c)
{
    if(c.alpha >= LV_OPA_MAX) {
        c.alpha = 0xff;
        return c;
    }
    return premultiply(c);
}

/**
 * Mix a gray level with `mix` opacity into a premultiplied pixel.
 */
static inline void LV_ATTRIBUTE_FAST_MEM lv_color_8_32_mix_premul(uint8_t lumi, lv_color32_t * dest, uint8_t mix)
{
    if(mix == 0) return;

    lv_color32_t fg;
    fg.red = lumi;
    fg.green = lumi;
    fg.blue = lumi;
    fg.alpha = mix;
    if(mix >= LV_OPA_MAX || dest->alpha <= LV_OPA_MIN) {
        *dest = store_px(fg);
    }
    else if(mix > LV_OPA_MIN) {
        fg = premultiply(fg);
        /*Mix without the cache, so that the gray image loops of the template need none and
         *the straight target doesn't pay for setting one up*/
        if(dest->alpha >= LV_OPA_MAX) *dest = lv_color_mix32_premultiplied_inlined(fg, *dest);
        else *dest = premul_over_semi_transparent_bg(fg, *dest);
    }
}

/**
 * Mix a premultiplied source pixel into a premultiplied pixel.
 * `scale` is the opa and mask the channels still need, `ae` the matching alpha. Scaling the
 * premultiplied channels is the same as unpremultiplying, scaling the alpha and premultiplying
 * again, without the precision loss.
 */
static inline lv_color32_t LV_ATTRIBUTE_FAST_MEM lv_color_32_32_mix_premul_scaled(lv_color32_t src,
                                                                                  lv_color32_t bg, uint8_t scale,
                                                                                  uint8_t ae,
                                                                                  lv_color_mix_alpha_cache_t * cache)
{
    if(scale != 255 && ae != src.alpha) {
        src.red = LV_OPA_MIX2(src.red, scale);
        src.green = LV_OPA_MIX2(src.green, scale);
        src.blue = LV_OPA_MIX2(src.blue, scale);
    }
    src.alpha = ae;
    return lv_color_32_32_mix_premul(src, bg, cache);
}

/**
 * @brief Mix two ARGB8888 premultiplied colors.
 *
 * This function blends the foreground (`fg`) and background (`bg`) colors.
 * The foreground color is assumed to be premultiplied.
 *
 * @param fg Foreground color (premultiplied alpha)
 * @param bg Background color
 * @param cache Alpha blending cache for optimization
 * @return lv_color32_t Blended color result
 */
static inline lv_color32_t lv_color_32_32_mix_premul(lv_color32_t fg, lv_color32_t bg,
                                                     lv_color_mix_alpha_cache_t * cache)
{
    /*Pick the foreground if it's fully opaque or the background is fully transparent*/
    if(fg.alpha >= LV_OPA_MAX || bg.alpha <= LV_OPA_MIN) {
        return fg;
    }
    /* Transparent foreground: use the background */
    else if(fg.alpha <= LV_OPA_MIN) {
        return bg;
    }
    /* Opaque background: use simple mix */
    else if(bg.alpha >= LV_OPA_MAX) {
        return lv_color_mix32_premultiplied_inlined(fg, bg);
    }
    else {
        /* Check if color blending is already cached */
        if(!lv_color32_eq(bg, cache->bg_saved) || !lv_color32_eq(fg, cache->fg_saved)) {
            cache->fg_saved = fg;
            cache->bg_saved = bg;

            /* Blend using premultiplied alpha */
            cache->res_saved = premul_over_semi_transparent_bg(fg, bg);
        }

        return cache->res_saved;
    }
}

/**
 * Composite a premultiplied foreground over a semi-transparent premultiplied background.
 */
static inline lv_color32_t LV_ATTRIBUTE_FAST_MEM premul_over_semi_transparent_bg(lv_color32_t fg, lv_color32_t bg)
{
    lv_color32_t res;
    uint32_t inv_fg_alpha = 255 - fg.alpha;
    res.red   = fg.red   + ((bg.red   * inv_fg_alpha) >> 8);
    res.green = fg.green + ((bg.green * inv_fg_alpha) >> 8);
    res.blue  = fg.blue  + ((bg.blue  * inv_fg_alpha) >> 8);
    res.alpha = 255 - LV_OPA_MIX2(255 - fg.alpha, 255 - bg.alpha);
    return res;
}

static void lv_color_mix_with_alpha_cache_init(lv_color_mix_alpha_cache_t * cache)
{
    lv_memzero(&cache->fg_saved, sizeof(lv_color32_t));
    lv_memzero(&cache->bg_saved, sizeof(lv_color32_t));
    lv_memzero(&cache->res_saved, sizeof(lv_color32_t));
    cache->res_alpha_saved = 255;
    cache->ratio_saved = 255;
}

static inline void LV_ATTRIBUTE_FAST_MEM blend_non_normal_pixel_premultiplied(
    lv_color32_t * dest, lv_color32_t src, lv_blend_mode_t mode, lv_color_mix_alpha_cache_t * cache)
{
    lv_color32_t res;
    uint8_t src_alpha = src.alpha;  /* Premultiplied alpha of source */
    uint8_t dest_alpha = dest->alpha;

    switch(mode) {
        case LV_BLEND_MODE_ADDITIVE:
            /* Ensure RGB remains premultiplied */
            res.red   = LV_MIN(dest->red + src.red, dest_alpha);
            res.green = LV_MIN(dest->green + src.green, dest_alpha);
            res.blue  = LV_MIN(dest->blue + src.blue, dest_alpha);
            break;

        case LV_BLEND_MODE_SUBTRACTIVE:
            /* Ensure RGB remains non-negative and premultiplied */
            res.red   = LV_MAX(dest->red - src.red, 0);
            res.green = LV_MAX(dest->green - src.green, 0);
            res.blue  = LV_MAX(dest->blue - src.blue, 0);
            break;

        case LV_BLEND_MODE_MULTIPLY:
            /* Adjusted for premultiplied alpha: scale the result properly */
            res.red   = ((dest->red * src.red) / LV_MAX(src_alpha, 1));
            res.green = ((dest->green * src.green) / LV_MAX(src_alpha, 1));
            res.blue  = ((dest->blue * src.blue) / LV_MAX(src_alpha, 1));
            break;

        case LV_BLEND_MODE_DIFFERENCE:
            res.red   = LV_ABS(dest->red - src.red);
            res.green = LV_ABS(dest->green - src.green);
            res.blue  = LV_ABS(dest->blue - src.blue);
            break;

        default:
            LV_LOG_WARN("Not supported blend mode: %d", mode);
            return;
    }

    res.alpha = src_alpha;  /* Keep the alpha from premultiplied source */
    *dest = lv_color_32_32_mix_premul(res, *dest, cache);
}

#endif /* LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED */

#endif /* LV_USE_DRAW_SW */
