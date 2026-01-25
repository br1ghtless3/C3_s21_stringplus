#include <math.h>
#include <stdlib.h>

#include "s21_sscanf_internal.h"

typedef struct {
  const char *in0;
  int consumed0;
  int wleft;
  int sign;
  int have_digit;
} s21_fstate_t;

static int s21_effective_width_float(int width);
static void s21_restore_ctx_f(s21_scan_ctx_t *ctx, const s21_fstate_t *st);
static int s21_can_read_f(const s21_scan_ctx_t *ctx, int wleft);
static unsigned char s21_peek_f(const s21_scan_ctx_t *ctx);
static void s21_consume_f(s21_scan_ctx_t *ctx, int *wleft);
static int s21_match_ci_kw(const char *in, int wleft, const char *kw,
                           int *klen);
static int s21_try_parse_special(s21_scan_ctx_t *ctx, s21_fstate_t *st,
                                 long double *out);

static void s21_parse_sign_f(s21_scan_ctx_t *ctx, s21_fstate_t *st);
static unsigned long long s21_parse_digits_u64(s21_scan_ctx_t *ctx, int *wleft,
                                               int *nd);
static long double s21_pow10_ld(int exp);
static int s21_try_parse_exponent(s21_scan_ctx_t *ctx, int *wleft, int *exp10);
static s21_scan_status_t s21_read_float_regular(s21_scan_ctx_t *ctx,
                                                s21_fstate_t *st,
                                                long double *out);

s21_scan_status_t s21_read_float_core(s21_scan_ctx_t *ctx, int width,
                                      long double *out) {
  s21_scan_status_t res = S21_SCAN_MATCH_FAIL;

  if (ctx == NULL || ctx->in == NULL || out == NULL) {
    res = S21_SCAN_MATCH_FAIL;
  } else {
    s21_fstate_t st;

    st.in0 = ctx->in;
    st.consumed0 = ctx->consumed;
    st.wleft = s21_effective_width_float(width);
    st.sign = 1;
    st.have_digit = 0;

    if (!s21_can_read_f(ctx, st.wleft)) {
      ctx->input_fail = 1;
      res = S21_SCAN_INPUT_FAIL;
    } else {
      s21_parse_sign_f(ctx, &st);

      if (s21_try_parse_special(ctx, &st, out)) {
        *out = (long double)st.sign * (*out);
        res = S21_SCAN_OK;
      } else {
        res = s21_read_float_regular(ctx, &st, out);
      }
    }
  }

  return res;
}

static s21_scan_status_t s21_read_float_regular(s21_scan_ctx_t *ctx,
                                                s21_fstate_t *st,
                                                long double *out) {
  s21_scan_status_t res = S21_SCAN_MATCH_FAIL;
  int nd_int = 0;
  int nd_frac = 0;
  unsigned long long int_part = 0ULL;
  unsigned long long frac_part = 0ULL;
  int exp10 = 0;
  int exp_part = 0;
  long double v = 0.0L;

  int_part = s21_parse_digits_u64(ctx, &st->wleft, &nd_int);
  st->have_digit = (nd_int > 0);

  if (s21_can_read_f(ctx, st->wleft) && s21_peek_f(ctx) == (unsigned char)'.') {
    s21_consume_f(ctx, &st->wleft);
    frac_part = s21_parse_digits_u64(ctx, &st->wleft, &nd_frac);
    if (nd_frac > 0) st->have_digit = 1;
  }

  if (st->have_digit) {
    exp10 = 0;
    if (s21_try_parse_exponent(ctx, &st->wleft, &exp_part)) exp10 = exp_part;

    v = (long double)int_part;
    if (nd_frac > 0) {
      v = v * s21_pow10_ld(nd_frac) + (long double)frac_part;
      exp10 -= nd_frac;
    }
    v *= s21_pow10_ld(exp10);

    {
      long double v2 = 0.0L;
      const char *p = st->in0;
      const char *q = ctx->in;
      int n = (int)(q - p);
      int ok = 0;

      if (n > 0) {
        char small[1024];
        char *buf = small;
        int use_heap = (n >= (int)sizeof(small));
        int i = 0;

        if (use_heap) {
          buf = (char *)malloc((size_t)n + 1u);
        }

        if (!use_heap || buf != NULL) {
          while (i < n) {
            buf[i] = p[i];
            i++;
          }
          buf[n] = '\0';

          {
            char *endp = NULL;
            v2 = strtold(buf, &endp);
            ok = (endp != buf);
          }

          if (use_heap) {
            free(buf);
          }
        }
      }

      if (ok) {
        *out = v2;
      } else {
        *out = (long double)st->sign * v;
      }
    }

    res = S21_SCAN_OK;
  } else {
    s21_restore_ctx_f(ctx, st);
    res = (*st->in0 == '\0') ? S21_SCAN_INPUT_FAIL : S21_SCAN_MATCH_FAIL;
    if (res == S21_SCAN_INPUT_FAIL) ctx->input_fail = 1;
  }

  return res;
}

s21_scan_status_t s21_scan_float(s21_scan_ctx_t *ctx,
                                 const s21_fmt_token_t *t) {
  s21_scan_status_t res = S21_SCAN_MATCH_FAIL;

  if (ctx == NULL || t == NULL) {
    res = S21_SCAN_MATCH_FAIL;
  } else {
    long double v = 0.0L;

    s21_skip_spaces_in(ctx);
    res = s21_read_float_core(ctx, t->width, &v);
    if (res == S21_SCAN_OK) {
      if (!t->suppress && ctx->ap != NULL) {
        s21_store_float(ctx->ap, t->len, v);
      }
    }
  }

  return res;
}

static int s21_effective_width_float(int width) {
  int w = width;
  if (w <= 0) w = INT_MAX;
  return w;
}

static void s21_restore_ctx_f(s21_scan_ctx_t *ctx, const s21_fstate_t *st) {
  if (ctx != NULL && st != NULL) {
    ctx->in = st->in0;
    ctx->consumed = st->consumed0;
  }
}

static int s21_can_read_f(const s21_scan_ctx_t *ctx, int wleft) {
  int ok = 0;
  if (ctx != NULL && ctx->in != NULL && wleft > 0 && *ctx->in != '\0') ok = 1;
  return ok;
}

static unsigned char s21_peek_f(const s21_scan_ctx_t *ctx) {
  unsigned char c = 0U;
  if (ctx != NULL && ctx->in != NULL) c = (unsigned char)(*ctx->in);
  return c;
}

static void s21_consume_f(s21_scan_ctx_t *ctx, int *wleft) {
  if (ctx != NULL && wleft != NULL && *wleft > 0 && ctx->in != NULL &&
      *ctx->in != '\0') {
    ctx->in++;
    ctx->consumed++;
    (*wleft)--;
  }
}

static void s21_parse_sign_f(s21_scan_ctx_t *ctx, s21_fstate_t *st) {
  if (ctx != NULL && st != NULL && s21_can_read_f(ctx, st->wleft)) {
    unsigned char c = s21_peek_f(ctx);
    if (c == (unsigned char)'+' || c == (unsigned char)'-') {
      if (c == (unsigned char)'-') st->sign = -1;
      s21_consume_f(ctx, &st->wleft);
    }
  }
}

static unsigned long long s21_parse_digits_u64(s21_scan_ctx_t *ctx, int *wleft,
                                               int *nd) {
  unsigned long long acc = 0ULL;
  int count = 0;

  if (ctx != NULL && wleft != NULL && nd != NULL) {
    while (s21_can_read_f(ctx, *wleft) && s21_is_digit(s21_peek_f(ctx))) {
      unsigned char c = s21_peek_f(ctx);
      int digit = (int)(c - (unsigned char)'0');

      if (acc > (ULLONG_MAX - (unsigned long long)digit) / 10ULL) {
        acc = ULLONG_MAX;
      } else {
        acc = acc * 10ULL + (unsigned long long)digit;
      }

      s21_consume_f(ctx, wleft);
      count++;
    }
    *nd = count;
  }

  return acc;
}

static long double s21_pow10_ld(int exp) {
  long double r = 1.0L;
  if (exp != 0) {
    r = powl(10.0L, (long double)exp);
  }
  return r;
}

static int s21_try_parse_exponent(s21_scan_ctx_t *ctx, int *wleft, int *exp10) {
  int ok = 0;

  if (ctx != NULL && wleft != NULL && exp10 != NULL) {
    const char *in0 = ctx->in;
    int consumed0 = ctx->consumed;
    int w0 = *wleft;

    if (s21_can_read_f(ctx, *wleft)) {
      unsigned char c = s21_peek_f(ctx);
      if (c == (unsigned char)'e' || c == (unsigned char)'E') {
        int esign = 1;
        int nd = 0;
        int ev = 0;

        s21_consume_f(ctx, wleft);

        if (s21_can_read_f(ctx, *wleft)) {
          unsigned char s = s21_peek_f(ctx);
          if (s == (unsigned char)'+' || s == (unsigned char)'-') {
            if (s == (unsigned char)'-') esign = -1;
            s21_consume_f(ctx, wleft);
          }
        }

        while (s21_can_read_f(ctx, *wleft) && s21_is_digit(s21_peek_f(ctx))) {
          int digit = (int)(s21_peek_f(ctx) - (unsigned char)'0');
          if (ev <= (INT_MAX - digit) / 10) ev = ev * 10 + digit;
          s21_consume_f(ctx, wleft);
          nd++;
        }

        if (nd > 0) {
          *exp10 = esign * ev;
          ok = 1;
        } else {
          ctx->in = in0;
          ctx->consumed = consumed0;
          *wleft = w0;
        }
      }
    }
  }

  return ok;
}

static int s21_match_ci_kw(const char *in, int wleft, const char *kw,
                           int *klen) {
  int ok = 0;
  int i = 0;

  if (in != NULL && kw != NULL && klen != NULL) {
    while (kw[i] != '\0' && i < wleft) {
      unsigned char a = (unsigned char)kw[i];
      unsigned char b = (unsigned char)in[i];
      if (b == '\0') break;

      a = s21_tolower_ascii(a);
      b = s21_tolower_ascii(b);

      if (a != b) break;
      i++;
    }

    if (kw[i] == '\0') {
      ok = 1;
      *klen = i;
    } else {
      *klen = 0;
    }
  }

  return ok;
}

static int s21_try_parse_special(s21_scan_ctx_t *ctx, s21_fstate_t *st,
                                 long double *out) {
  int ok = 0;

  if (ctx != NULL && st != NULL && out != NULL) {
    int klen = 0;

    if (s21_match_ci_kw(ctx->in, st->wleft, "nan", &klen)) {
      int n = klen;
      *out = NAN;
      while (n > 0) {
        s21_consume_f(ctx, &st->wleft);
        n--;
      }

      if (s21_can_read_f(ctx, st->wleft) &&
          s21_peek_f(ctx) == (unsigned char)'(') {
        s21_consume_f(ctx, &st->wleft);
        while (s21_can_read_f(ctx, st->wleft) &&
               s21_peek_f(ctx) != (unsigned char)')') {
          s21_consume_f(ctx, &st->wleft);
        }
        if (s21_can_read_f(ctx, st->wleft) &&
            s21_peek_f(ctx) == (unsigned char)')') {
          s21_consume_f(ctx, &st->wleft);
        }
      }

      ok = 1;
    } else if (s21_match_ci_kw(ctx->in, st->wleft, "infinity", &klen)) {
      int n = klen;
      *out = INFINITY;
      while (n > 0) {
        s21_consume_f(ctx, &st->wleft);
        n--;
      }
      ok = 1;
    } else if (s21_match_ci_kw(ctx->in, st->wleft, "inf", &klen)) {
      int n = klen;
      *out = INFINITY;
      while (n > 0) {
        s21_consume_f(ctx, &st->wleft);
        n--;
      }
      ok = 1;
    }
  }

  return ok;
}
