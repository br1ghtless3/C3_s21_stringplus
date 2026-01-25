#ifndef S21_SSCANF_INTERNAL_H
#define S21_SSCANF_INTERNAL_H

#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#define S21_SSCANF_SET_SIZE 256

typedef enum {
  S21_SCAN_OK = 0,
  S21_SCAN_MATCH_FAIL = 1,
  S21_SCAN_INPUT_FAIL = 2
} s21_scan_status_t;

typedef enum {
  S21_LEN_NONE = 0,
  S21_LEN_HH,
  S21_LEN_H,
  S21_LEN_L,
  S21_LEN_LL,
  S21_LEN_CAP_L
} s21_len_t;

typedef enum {
  S21_BASE_AUTO = 0,
  S21_BASE_8 = 8,
  S21_BASE_10 = 10,
  S21_BASE_16 = 16
} s21_base_mode_t;

typedef struct {
  const char *in;
  int consumed;
  int assigned;
  int stopped;
  int input_fail;
  int match_fail;
  va_list *ap;
} s21_scan_ctx_t;

typedef struct {
  int suppress;
  int width;
  s21_len_t len;
  char spec;
  int scanset_used;
  int scanset_invert;
  unsigned char set[S21_SSCANF_SET_SIZE];
} s21_fmt_token_t;

int s21_is_space(unsigned char c);
int s21_is_digit(unsigned char c);
int s21_is_xdigit(unsigned char c);
unsigned char s21_tolower_ascii(unsigned char c);

void s21_skip_spaces_in(s21_scan_ctx_t *ctx);
int s21_peek_in(s21_scan_ctx_t *ctx, unsigned char *out);
int s21_take_in(s21_scan_ctx_t *ctx, unsigned char *out);
int s21_take_while(s21_scan_ctx_t *ctx, int limit, int (*pred)(unsigned char));
void s21_init_token(s21_fmt_token_t *t);
const char *s21_parse_token(const char *fmt, s21_fmt_token_t *t);
void s21_apply_token(s21_scan_ctx_t *ctx, const s21_fmt_token_t *t);

s21_scan_status_t s21_scan_percent(s21_scan_ctx_t *ctx,
                                   const s21_fmt_token_t *t);
s21_scan_status_t s21_scan_n(s21_scan_ctx_t *ctx, const s21_fmt_token_t *t);

s21_scan_status_t s21_scan_string(s21_scan_ctx_t *ctx,
                                  const s21_fmt_token_t *t);
s21_scan_status_t s21_scan_char(s21_scan_ctx_t *ctx, const s21_fmt_token_t *t);
s21_scan_status_t s21_scan_scanset(s21_scan_ctx_t *ctx,
                                   const s21_fmt_token_t *t);

s21_scan_status_t s21_scan_signed(s21_scan_ctx_t *ctx, const s21_fmt_token_t *t,
                                  s21_base_mode_t base_mode);

s21_scan_status_t s21_scan_unsigned(s21_scan_ctx_t *ctx,
                                    const s21_fmt_token_t *t, int base);

s21_scan_status_t s21_scan_pointer(s21_scan_ctx_t *ctx,
                                   const s21_fmt_token_t *t);
s21_scan_status_t s21_scan_float(s21_scan_ctx_t *ctx, const s21_fmt_token_t *t);

s21_scan_status_t s21_read_int_core(s21_scan_ctx_t *ctx, int width,
                                    s21_base_mode_t base_mode, int allow_sign,
                                    unsigned long long *mag, int *sign);

s21_scan_status_t s21_read_float_core(s21_scan_ctx_t *ctx, int width,
                                      long double *out);

void s21_store_signed(va_list *ap, s21_len_t len, long long v);
void s21_store_unsigned(va_list *ap, s21_len_t len, unsigned long long v);
void s21_store_pointer(va_list *ap, void *p);
void s21_store_float(va_list *ap, s21_len_t len, long double v);
void s21_store_n(va_list *ap, s21_len_t len, int consumed);

#endif
