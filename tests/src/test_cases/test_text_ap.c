#if LV_BUILD_TEST

#include <stdlib.h>
#include <string.h>
#include "../lvgl.h"
#include "unity/unity.h"
#include "../src/misc/lv_text_ap.h"

static char * output = NULL;

void setUp(void)
{
    /* Function run before every test */
}

void tearDown(void)
{
    /* Function run after every test */
    lv_obj_clean(lv_screen_active());
    free(output);
    output = NULL;
}
void test_ap_strlen_empty_string_returns_zero(void)
{
    /* An empty string should not crash and return 0 */
    TEST_ASSERT_EQUAL_SIZE_T(0, lv_text_ap_strlen(""));
}

void test_ap_strlen_ascii_only(void)
{
    /* Pure ASCII has no Arabic/Persian chars – result equals original byte count */
    const char * txt = "Hello World";
    size_t result = lv_text_ap_strlen(txt);
    TEST_ASSERT_EQUAL_SIZE_T(strlen(txt), result);
}

void test_ap_strlen_single_arabic_char(void)
{
    /* U+0622 ARABIC LETTER ALEF WITH MADDA ABOVE */
    const char * txt = "\xD8\xA2"; /* UTF-8 for U+0622 */
    size_t result = lv_text_ap_strlen(txt);
    TEST_ASSERT_EQUAL_SIZE_T(3, result);
}

void test_ap_strlen_arabic_sentence(void)
{
    /* Simple Arabic sentence: "مرحبا" (Marhaba / Hello) */
    const char * txt = "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7";
    size_t result = lv_text_ap_strlen(txt);
    TEST_ASSERT_EQUAL_SIZE_T(15, result);
}

void test_ap_strlen_mixed_arabic_latin(void)
{
    /* Mixed text: "abc مرحبا xyz" */
    const char * txt = "abc \xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7 xyz";
    size_t result = lv_text_ap_strlen(txt);
    TEST_ASSERT_EQUAL_SIZE_T(23, result);
}

void test_ap_strlen_treats_invalid_utf8_as_raw_bytes(void)
{
    const char * txt = "\xFF\xFE"; /* Invalid UTF-8 */
    size_t result = lv_text_ap_strlen(txt);
    TEST_ASSERT_EQUAL(2, result);
}
void test_ap_proc_null_output(void)
{
    const char * input = "Hello";
    lv_text_ap_proc(input, NULL);
    /* Should get here without crashing*/
    TEST_PASS();
}

void test_ap_proc_empty_string(void)
{
    const char * input = "";
    char s_output[16] = {0};
    lv_text_ap_proc(input, s_output);
    TEST_ASSERT_EQUAL_STRING("", s_output);
}

void test_ap_proc_ascii_passthrough(void)
{
    const char * input = "Hello";
    char s_output[32] = {0};
    lv_text_ap_proc(input, s_output);
    TEST_ASSERT_EQUAL_STRING(input, s_output);
}

void test_ap_proc_persian_digits_pass_through(void)
{
    /* Persian digits U+06F0..U+06F9 must not be reshaped */
    const char * input =
        "\xDB\xB0\xDB\xB1\xDB\xB2\xDB\xB3\xDB\xB4\xDB\xB5\xDB\xB6\xDB\xB7\xDB\xB8\xDB\xB9";
    size_t out_bytes = lv_text_ap_strlen(input);

    output = (char *)calloc(out_bytes + 1, 1);
    TEST_ASSERT_NOT_NULL(output);

    lv_text_ap_proc(input, output);
    TEST_ASSERT_EQUAL_STRING(input, output);
}

void test_ap_proc_persian_date_keeps_digit_two(void)
{
    /* U+06F2 must not be replaced by U+06F0, e.g. the date 1405/06/24 */
    const char * input =
        "\xDB\xB1\xDB\xB4\xDB\xB0\xDB\xB5/\xDB\xB0\xDB\xB6/\xDB\xB2\xDB\xB4";
    size_t out_bytes = lv_text_ap_strlen(input);

    output = (char *)calloc(out_bytes + 1, 1);
    TEST_ASSERT_NOT_NULL(output);

    lv_text_ap_proc(input, output);
    TEST_ASSERT_EQUAL_STRING(input, output);
}

void test_ap_proc_output_not_null_for_arabic(void)
{
    /* "مرحبا" */
    const char * input = "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7";
    size_t out_bytes = lv_text_ap_strlen(input);

    output = (char *)calloc(out_bytes + 1, 1);
    TEST_ASSERT_NOT_NULL(output);

    lv_text_ap_proc(input, output);

    TEST_ASSERT_EQUAL_STRING("\xEF\xBB\xA3\xEF\xBA\xAE\xEF\xBA\xA3\xEF\xBA\x92\xEF\xBA\x8E", output);
}

void test_ap_proc_output_length_matches_calc(void)
{
    /* The byte count reported by calc must match what proc actually writes */
    const char * input = "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7";
    size_t expected_len = lv_text_ap_strlen(input);

    output = (char *)calloc(expected_len + 1, 1);
    TEST_ASSERT_NOT_NULL(output);

    lv_text_ap_proc(input, output);

    TEST_ASSERT_EQUAL_SIZE_T(expected_len, strlen(output));
}

void test_ap_proc_idempotent_ascii(void)
{
    /* Running proc twice on ASCII must yield the same result */
    const char * input = "Test 123";
    char out1[64] = {0};
    char out2[64] = {0};

    lv_text_ap_proc(input, out1);
    lv_text_ap_proc(input, out2);

    TEST_ASSERT_EQUAL_STRING(out1, out2);
}

void test_ap_proc_does_not_overflow_with_long_arabic(void)
{
    /* Stress: 10 repetitions of "مرحبا" */
    const char * word = "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7";
    char input[256] = {0};
    for(int i = 0; i < 10; i++) strcat(input, word);

    size_t len = lv_text_ap_strlen(input);

    /* len + \0 + sentinel value*/
    output = (char *)calloc(len + 2, 1);
    TEST_ASSERT_NOT_NULL(output);

    output[len + 1] = 0x7E;

    lv_text_ap_proc(input, output); /* Must not crash / overwrite sentinel */
    TEST_ASSERT_NOT_EQUAL('\0', output[0]);
    TEST_ASSERT_EQUAL('\0', output[len]);
    TEST_ASSERT_EQUAL(0x7E, output[len + 1]);
}

void test_ap_proc_alef_madda_joins_to_previous(void)
{
    /* "بآ": beh initial U+FE91 + alef with madda final U+FE82 */
    char out[16] = {0};
    lv_text_ap_proc("\xD8\xA8\xD8\xA2", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x91\xEF\xBA\x82", out);

    /* "آ" alone stays isolated U+FE81 */
    lv_text_ap_proc("\xD8\xA2", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x81", out);
}

void test_ap_proc_teh_marbuta_between_letters_is_final(void)
{
    /* "بةب": beh initial U+FE91, teh marbuta final U+FE94, beh isolated U+FE8F */
    char out[16] = {0};
    lv_text_ap_proc("\xD8\xA8\xD8\xA9\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x91\xEF\xBA\x94\xEF\xBA\x8F", out);
}

void test_ap_proc_alef_maksura_joins_to_next(void)
{
    /* "ىة": alef maksura initial U+FBE8, teh marbuta final U+FE94 */
    char out[16] = {0};
    lv_text_ap_proc("\xD9\x89\xD8\xA9", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xAF\xA8\xEF\xBA\x94", out);

    /* "بىب": beh initial U+FE91, alef maksura medial U+FBE9, beh final U+FE90 */
    char twice[16] = {0};
    lv_text_ap_proc("\xD8\xA8\xD9\x89\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x91\xEF\xAF\xA9\xEF\xBA\x90", out);

    /* Its initial and medial forms are read back as the letter */
    lv_text_ap_proc(out, twice);
    TEST_ASSERT_EQUAL_STRING(out, twice);
    lv_text_ap_proc("\xEF\xAF\xA8\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xAF\xA8\xEF\xBA\x90", out);
}

void test_ap_proc_lam_alef_through_mark(void)
{
    /* "لَا": the ligature U+FEFB, then the fatha U+064E; the alef is not repeated */
    char out[16] = {0};
    lv_text_ap_proc("\xD9\x84\xD9\x8E\xD8\xA7", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBB\xBB\xD9\x8E", out);
    TEST_ASSERT_EQUAL_SIZE_T(5, lv_text_ap_strlen("\xD9\x84\xD9\x8E\xD8\xA7"));
}

void test_ap_proc_joins_through_stacked_marks(void)
{
    /* "بَّب": beh initial U+FE91, shadda U+0651, fatha U+064E, beh final U+FE90 */
    char out[16] = {0};
    lv_text_ap_proc("\xD8\xA8\xD9\x91\xD9\x8E\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x91\xD9\x91\xD9\x8E\xEF\xBA\x90", out);

    /* The same through a superscript alef U+0670 */
    lv_text_ap_proc("\xD8\xA8\xD9\xB0\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x91\xD9\xB0\xEF\xBA\x90", out);
}

void test_ap_proc_zwj_and_zwnj(void)
{
    /* Beh before a zero width joiner U+200D takes its initial form U+FE91 */
    char out[16] = {0};
    lv_text_ap_proc("\xD8\xA8\xE2\x80\x8D", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x91\xE2\x80\x8D", out);

    /* A zero width non-joiner U+200C keeps two behs isolated U+FE8F */
    lv_text_ap_proc("\xD8\xA8\xE2\x80\x8C\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x8F\xE2\x80\x8C\xEF\xBA\x8F", out);
}

void test_ap_proc_urdu_letters(void)
{
    /* "ہب": heh goal initial U+FBA8, beh final U+FE90 */
    char out[16] = {0};
    lv_text_ap_proc("\xDB\x81\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xAE\xA8\xEF\xBA\x90", out);

    /* "نں": noon ghunna has a final form U+FB9F... */
    lv_text_ap_proc("\xD9\x86\xDA\xBA", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBB\xA7\xEF\xAE\x9F", out);

    /* ...but no initial one: in "ںب" it stays U+06BA, and the beh still joins to it */
    lv_text_ap_proc("\xDA\xBA\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xDA\xBA\xEF\xBA\x90", out);
}

void test_ap_proc_shaped_text_can_be_shaped_again(void)
{
    /* "سلام" */
    const char * input = "\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85";
    char once[32] = {0};
    char twice[32] = {0};
    lv_text_ap_proc(input, once);
    lv_text_ap_proc(once, twice);
    TEST_ASSERT_EQUAL_STRING(once, twice);

    /* A meem typed after the shaped "سلا", as a text area does: seen keeps its
     * initial form U+FEB3 before the ligature U+FEFC, then meem isolated U+FEE1 */
    lv_text_ap_proc("\xEF\xBA\xB3\xEF\xBB\xBC\xD9\x85", once);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\xB3\xEF\xBB\xBC\xEF\xBB\xA1", once);
}

void test_ap_proc_keeps_invalid_utf8(void)
{
    char out[16] = {0};
    lv_text_ap_proc("\xD8\xA8\xFF\xFE\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x8F\xFF\xFE\xEF\xBA\x8F", out);
}

void test_ap_label_refreshes_its_own_text(void)
{
    /* Write "بب" into the label's buffer, which "abcdef" made large enough */
    lv_obj_t * label = lv_label_create(lv_screen_active());
    lv_label_set_text(label, "abcdef");
    lv_strcpy(lv_label_get_text(label), "\xD8\xA8\xD8\xA8");
    lv_label_set_text(label, NULL);

    /* Beh initial U+FE91, beh final U+FE90 */
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x91\xEF\xBA\x90", lv_label_get_text(label));
}

void test_ap_proc_extended_arabic_joining(void)
{
    char out[32] = {0};

    /* U+0750 (Arabic Supplement, dual-joining) joins on either or both sides */
    lv_text_ap_proc("\xD8\xA8\xDD\x90", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x91\xDD\x90", out);
    TEST_ASSERT_EQUAL_SIZE_T(5, lv_text_ap_strlen("\xD8\xA8\xDD\x90"));

    lv_text_ap_proc("\xDD\x90\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xDD\x90\xEF\xBA\x90", out);

    lv_text_ap_proc("\xD8\xA8\xDD\x90\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x91\xDD\x90\xEF\xBA\x90", out);

    /* U+08A0 (Arabic Extended-A, dual-joining) joins both sides */
    lv_text_ap_proc("\xD8\xA8\xE0\xA2\xA0\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x91\xE0\xA2\xA0\xEF\xBA\x90", out);

    /* Lam U+0644 + U+0750 + beh U+0628: lam initial U+FEDF, no lam-alef ligature */
    lv_text_ap_proc("\xD9\x84\xDD\x90\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBB\x9F\xDD\x90\xEF\xBA\x90", out);

    /* U+08F0 (open fathatan, Mn) is transparent for joining */
    lv_text_ap_proc("\xD8\xA8\xE0\xA3\xB0\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x91\xE0\xA3\xB0\xEF\xBA\x90", out);

    /* U+0870 (Arabic Extended-B, right-joining) joins previous only */
    lv_text_ap_proc("\xD8\xA8\xE0\xA1\xB0\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x91\xE0\xA1\xB0\xEF\xBA\x8F", out);

    /* U+0883 (Arabic Extended-B, join-causing) joins both sides */
    lv_text_ap_proc("\xD8\xA8\xE0\xA2\x83\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x91\xE0\xA2\x83\xEF\xBA\x90", out);

    /* U+08E2 (Cf but explicitly U in ArabicShaping.txt) breaks joining */
    lv_text_ap_proc("\xD8\xA8\xE0\xA3\xA2\xD8\xA8", out);
    TEST_ASSERT_EQUAL_STRING("\xEF\xBA\x8F\xE0\xA3\xA2\xEF\xBA\x8F", out);
}

#endif /*LV_BUILD_TEST*/
