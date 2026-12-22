/* e - tiny command-line expression evaluator
 *
 * Version 0.027182818: like the original's 0.02718, the version number
 * follows the digits of e (2.718281828...); each new version adds digits.
 *
 * History
 *
 * 0.02718, 2001-07-11 - Apostolos Dimitromanolakis, the original
 *   - Recursive-descent parser with one character of lookahead, 4 KB of C
 *     and a 7 KB binary; GPL-2, with README, EXAMPLES, GRAMMAR, makefile.
 *   - Operators + - * / % ^ (right-associative) and ! (factorial by an
 *     integer loop, so 0.5! was 1). [ ] work like ( ) to avoid quoting,
 *     and need not match: (1+2] was 3.
 *   - Constants pi and e. Functions abs fabs floor ceil sqrt exp, sin cos
 *     tan and their inverses and hyperbolic versions, ln, and log in
 *     base 2 (log256 = 8).
 *   - 5e7 notation, where the exponent could be any term: 1e[2+1] = 1000.
 *   - Function names were letters only, so the argument could follow
 *     directly: log256, sqrt16, log1+log2+log3.
 *   - No unary minus (the code for it was commented out). The README's
 *     "zero-digit numbers" (e + is 0, e 5+ is 5) relied on term()
 *     returning without a value, which is undefined behaviour; built
 *     today, e 5+ prints 10.
 *
 * 2018-04-29 - the current maintainer, "macosx-patched"
 *   - Builds on macOS with clang -std=c99: added <stdlib.h> and
 *     <string.h>, replaced the deprecated finite() with isfinite().
 *   - New functions round and trunc.
 *   - term() returns 0 for an empty operand, which made the zero-digit
 *     numbers well defined.
 *
 * 2026-09-22 - Google Gemini, "GEMINIIMPROVED"
 *   - Fallback definitions of M_PI and M_E; globals renamed (g_argc ...)
 *     to avoid shadowing warnings; uninitialised variable in syntax()
 *     fixed; usage message when called without arguments.
 *   - New constant tau, new functions cbrt, log10, log2; log changed from
 *     base 2 to base 10.
 *   - Function names may contain digits (for log10, log2), up to 31
 *     characters. Side effect: since spaces are skipped, "sqrt 16",
 *     "log 100" and log256 became errors.
 *   - Unary + and - added, but applied before ^ and !, so -2^2 was 4.
 *   - Brackets must match; an empty operand is a syntax error, which
 *     ended the zero-digit numbers.
 *   - Factorial through tgamma, so 0.5! is sqrt(pi)/2.
 *   - Output: 0 handled, snprintf, precision clamped to 0..20 digits.
 *     Side effect: 1e-25 printed 0 (the original printed it correctly).
 *
 * 0.02718281, 2026-11-16 - Claude (Anthropic, model Claude Opus 5.5)
 *   - Rewritten parser: the whole expression is joined into one string;
 *     -2^2 is -4 again; calls without brackets ("sqrt 16") work, and so
 *     does the original's sqrt16 style; implicit multiplication (2pi);
 *     ** for ^; comparisons; statements with ; and variables; ans.
 *   - Numbers through strtod (correctly rounded), hex, binary and octal
 *     input, _ separators, size suffixes k M G ... Ki Mi Gi ...
 *   - New functions sgn, logb, pow, hypot, atan2, deg, rad, gamma, ncr,
 *     npr, gcd, lcm, round with decimals, min, max, sum, mean, avg,
 *     median, stddev, and, or, xor, shl, shr; constants phi, inf, nan.
 *   - Options -x -b -o -s -p -g -d -t -h, --version; exit status 0/1/2;
 *     errors on stderr with a correctly placed caret.
 *   - Output: 15 significant digits, whole numbers up to 2^64 in full,
 *     scientific notation for very large and very small results.
 *   - Unit tests (test_e.c), man page (e.1), Makefile.
 *
 * 0.027182818, 2026-12-22 - Claude (Anthropic, model Claude Opus 5.5)
 *   - Fixed: gcd and lcm looped forever on nan or inf; ncr and npr gave
 *     1 for huge arguments; very deep nesting crashed (now limited to
 *     2000 levels); round with extreme decimals gave nan or inf; -p
 *     accepted overflowing numbers.
 *   - Whole numbers above 2^53 are printed in full only when exact, so
 *     2^64 shows all digits but 3^40 and 2^64-1 do not pretend to.
 *   - Input of the pi, root, multiplication, division and minus signs;
 *     error arrows count characters, not bytes.
 *   - Degree mode: inverse trigonometric results within rounding noise
 *     of a whole degree are exact (asin 0.5 is 30).
 *   - -s without trailing zeros (1.234e+03).
 *
 * License: GPL-2, as the original.
 *
 * Build:  cc -O2 -Wall -o e e.c -lm
 * Tests:  cc -O2 -Wall -o test_e test_e.c -lm && ./test_e
 *         (test_e.c includes this file with E_TEST defined)
 *
 * Grammar, lowest to highest precedence:
 *   program    := statement { ';' statement }
 *   statement  := name '=' comparison | comparison
 *   comparison := sum [ ('<' | '<=' | '>' | '>=' | '==' | '!=') sum ]
 *   sum        := product { ('+' | '-') product }
 *   product    := unary { ('*' | '/' | '%') unary | implicit-multiplication }
 *   unary      := ('-' | '+') unary | power
 *   power      := postfix [ ('^' | '**') unary ]        (right-associative)
 *   postfix    := primary { '!' }
 *   primary    := number [suffix] | '(' comparison ')' | '[' comparison ']'
 *               | constant | variable | function arguments
 *               | pi sign | root sign unary
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <setjmp.h>
#include <fenv.h>

/* the inexact flag decides whether a large whole number is printed in full */
#if defined(__clang__)
#pragma STDC FENV_ACCESS ON
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif

#define E_VERSION   "0.027182818"
#define E_MAXARGS   64      /* arguments per function call */
#define E_MAXVARS   64      /* variables per program */
#define E_MAXSTMTS  256     /* statements per program */
#define E_MAXDEPTH  2000    /* nesting of brackets, signs and calls */
#define E_TWO64     18446744073709551616.0
#define E_TWO53     9007199254740992.0

typedef double type;

/* ------------------------------------------------------------------ */
/* options                                                            */

static struct
{
	int  base;      /* output base: 10, 16, 2 or 8 */
	int  sci;       /* scientific notation */
	int  prec;      /* decimals; -1 = automatic */
	int  group;     /* digit grouping */
	char sep;       /* grouping separator; 0 = default */
	int  degrees;   /* trigonometry in degrees */
	int  test;      /* exit status only */
} opt;

static void reset_options(void)
{
	memset(&opt, 0, sizeof opt);
	opt.base = 10;
	opt.prec = -1;
}

/* ------------------------------------------------------------------ */
/* parser state and errors                                            */

static const char *buf;     /* the whole program text */
static const char *p;       /* next unread character */
static const char *cpos;    /* where the lookahead c was read */
static char c;              /* lookahead, spaces skipped; 0 at end */
static type ans;            /* value of the previous statement */
static const char *fname_pos; /* name of the function being applied */
static int depth;           /* current nesting, see E_MAXDEPTH */

/* UTF-8 input that next() turns into single tokens: the Mac keyboard types
   pi with Option-p, the root sign with Option-v and the division sign with
   Option-/. Multiplication sign, division sign and minus sign become the
   plain operators; pi and the root sign get token values of their own. */
#define TOK_PI   '\001'
#define TOK_ROOT '\002'
static const struct { const char *utf8; char tok; } utf8_tokens[] =
{
	{ "\xcf\x80",     TOK_PI },    /* pi */
	{ "\xe2\x88\x9a", TOK_ROOT },  /* square root sign */
	{ "\xc3\x97",     '*' },       /* multiplication sign */
	{ "\xc2\xb7",     '*' },       /* middle dot */
	{ "\xc3\xb7",     '/' },       /* division sign */
	{ "\xe2\x88\x92", '-' },       /* minus sign */
	{ NULL, 0 }
};

static jmp_buf on_error;
static const char *err_msg;
static int err_col;
static const char *warning; /* set by output formatting */

static struct { char name[32]; type value; } vars[E_MAXVARS];
static int nvars;

static void next(void)
{
	int i;
	while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
	cpos = p;
	for (i = 0; utf8_tokens[i].utf8; i++)
	{
		size_t l = strlen(utf8_tokens[i].utf8);
		if (!strncmp(p, utf8_tokens[i].utf8, l))
		{
			c = utf8_tokens[i].tok;
			p += l;
			return;
		}
	}
	c = *p ? *p++ : 0;
}

static void fail_at(const char *where, const char *msg)
{
	err_msg = msg;
	err_col = (int)(where - buf);
	longjmp(on_error, 1);
}

static void fail(const char *msg) { fail_at(cpos, msg); }

/* ------------------------------------------------------------------ */
/* math helpers                                                       */

static int is_int(type x) { return isfinite(x) && x == floor(x); }

/* radians to degrees for asin, acos, atan and atan2 in degree mode; a result
   within rounding noise of a whole degree is made exact (asin 0.5 is 30) */
static type from_rad(type x)
{
	type d, r;
	if (!opt.degrees) return x;
	d = x * 180 / M_PI;
	r = round(d);
	return fabs(d - r) <= 1e-12 * fmax(1, fabs(d)) ? r : d;
}

/* sine in degrees, exact at multiples of 30 where the result is rational */
static type sind(type x)
{
	type r = fmod(x, 360);
	if (r < 0) r += 360;
	if (r == 0 || r == 180)  return 0;
	if (r == 90)             return 1;
	if (r == 270)            return -1;
	if (r == 30 || r == 150) return 0.5;
	if (r == 210 || r == 330) return -0.5;
	return sin(r * M_PI / 180);
}

static type tand(type x)
{
	type r = fmod(x, 180);
	if (r < 0) r += 180;
	if (r == 0)   return 0;
	if (r == 45)  return 1;
	if (r == 90)  return INFINITY;
	if (r == 135) return -1;
	return tan(r * M_PI / 180);
}

static type factorial(type x)
{
	if (is_int(x) && x < 0) return NAN;    /* pole: same on every libm */
	if (is_int(x) && x >= 0 && x <= 22)   /* exact in double up to 22! */
	{
		type r = 1;
		int i;
		for (i = 2; i <= (int)x; i++) r *= i;
		return r;
	}
	return tgamma(x + 1);
}

static type gcd2(type a, type b)
{
	if (!isfinite(a) || !isfinite(b)) return NAN;   /* the loop would never end */
	a = fabs(a); b = fabs(b);
	while (b != 0) { type t = fmod(a, b); a = b; b = t; }
	return a;
}

static unsigned long long to_bits(type x)
{
	if (!is_int(x) || x < 0 || x >= E_TWO64)
		fail_at(fname_pos, "bit functions need integers from 0 to 2^64-1");
	return (unsigned long long)x;
}

static int shift_count(type n)
{
	if (!is_int(n) || n < 0 || n > 63)
		fail_at(fname_pos, "shift count must be 0..63");
	return (int)n;
}

/* x^y. For an integer exponent, try exact repeated squaring first: when no
   step rounds, the result is exact and the inexact flag stays as it was,
   whatever pow() might report. Otherwise pow() gives the best value and the
   inexact flag is raised. */
static type power_of(type x, type y)
{
	fexcept_t saved;
	type r = 1, b = x;
	unsigned long m;
	int inexact;

	if (!isfinite(x) || !is_int(y) || fabs(y) > 1e9) return pow(x, y);
	m = (unsigned long)fabs(y);
	fegetexceptflag(&saved, FE_INEXACT);
	feclearexcept(FE_INEXACT);
	/* only multiplications inside: an integer counter, because compilers
	   may expand floor() into instructions that raise the inexact flag */
	for (; m; m >>= 1)
	{
		if (m & 1) r *= b;
		if (m > 1) b *= b;
	}
	if (y < 0) r = 1 / r;
	inexact = fetestexcept(FE_INEXACT) != 0;
	fesetexceptflag(&saved, FE_INEXACT);
	if (!inexact) return r;
	feraiseexcept(FE_INEXACT);
	return pow(x, y);
}

static int cmp_type(const void *a, const void *b)
{
	type x = *(const type *)a, y = *(const type *)b;
	return (x > y) - (x < y);
}

/* ------------------------------------------------------------------ */
/* built-in functions                                                 */

#define FN1(id, expr) \
	static type id(const type *a, int n) { type x = a[0]; (void)n; return (expr); }

FN1(f_abs,   fabs(x))
FN1(f_sgn,   (type)((x > 0) - (x < 0)))
FN1(f_floor, floor(x))
FN1(f_ceil,  ceil(x))
FN1(f_trunc, trunc(x))
FN1(f_sqrt,  sqrt(x))
FN1(f_cbrt,  cbrt(x))
FN1(f_exp,   exp(x))
FN1(f_ln,    log(x))
FN1(f_log10, log10(x))
FN1(f_log2,  log2(x))
FN1(f_sin,   opt.degrees ? sind(x) : sin(x))
FN1(f_cos,   opt.degrees ? sind(x + 90) : cos(x))
FN1(f_tan,   opt.degrees ? tand(x) : tan(x))
FN1(f_asin,  from_rad(asin(x)))
FN1(f_acos,  from_rad(acos(x)))
FN1(f_atan,  from_rad(atan(x)))
FN1(f_sinh,  sinh(x))
FN1(f_cosh,  cosh(x))
FN1(f_tanh,  tanh(x))
FN1(f_asinh, asinh(x))
FN1(f_acosh, acosh(x))
FN1(f_atanh, atanh(x))
FN1(f_deg,   x * 180 / M_PI)
FN1(f_rad,   x * M_PI / 180)
FN1(f_gamma, tgamma(x))

static type f_round(const type *a, int n)
{
	type m;
	if (n == 1) return round(a[0]);
	if (!is_int(a[1])) fail_at(fname_pos, "number of decimals must be an integer");
	if (a[1] >= 0)
	{
		/* beyond the 15-17 digits a double holds, nothing changes */
		m = pow(10, a[1]);
		if (!isfinite(m) || fabs(a[0] * m) >= E_TWO53) return a[0];
		return round(a[0] * m) / m;
	}
	m = pow(10, -a[1]);
	if (!isfinite(m)) return 0 * a[0];   /* rounds to zero, keeps the sign */
	return round(a[0] / m) * m;
}

static type f_atan2(const type *a, int n) { (void)n; return from_rad(atan2(a[0], a[1])); }
static type f_hypot(const type *a, int n) { (void)n; return hypot(a[0], a[1]); }
static type f_pow(const type *a, int n)   { (void)n; return power_of(a[0], a[1]); }
static type f_logb(const type *a, int n)  { (void)n; return log(a[1]) / log(a[0]); }
static type f_gcd(const type *a, int n)   { (void)n; return gcd2(a[0], a[1]); }

static type f_lcm(const type *a, int n)
{
	type g = gcd2(a[0], a[1]);
	(void)n;
	return g == 0 ? 0 : fabs(a[0] / g * a[1]);
}

static type f_ncr(const type *a, int n)
{
	type N = a[0], k = a[1], r = 1, i;
	(void)n;
	if (is_int(N) && is_int(k) && N >= 0)
	{
		/* counted in double: k may be far beyond the range of int; the
		   loop ends after at most about 1100 steps, when r overflows */
		if (k < 0 || k > N) return 0;
		if (k > N - k) k = N - k;
		for (i = 1; i <= k && !isinf(r); i++) r = r * (N - k + i) / i;
		return r;
	}
	return tgamma(N + 1) / (tgamma(k + 1) * tgamma(N - k + 1));
}

static type f_npr(const type *a, int n)
{
	type N = a[0], k = a[1], r = 1, i;
	(void)n;
	if (is_int(N) && is_int(k) && N >= 0)
	{
		if (k < 0 || k > N) return 0;
		for (i = 0; i < k && !isinf(r); i++) r *= N - i;
		return r;
	}
	return tgamma(N + 1) / tgamma(N - k + 1);
}

static type f_min(const type *a, int n)
{
	type r = a[0];
	int i;
	for (i = 1; i < n; i++) if (a[i] < r) r = a[i];
	return r;
}

static type f_max(const type *a, int n)
{
	type r = a[0];
	int i;
	for (i = 1; i < n; i++) if (a[i] > r) r = a[i];
	return r;
}

static type f_sum(const type *a, int n)
{
	type r = 0;
	int i;
	for (i = 0; i < n; i++) r += a[i];
	return r;
}

static type f_mean(const type *a, int n) { return f_sum(a, n) / n; }

static type f_median(const type *a, int n)
{
	type s[E_MAXARGS];
	memcpy(s, a, (size_t)n * sizeof *a);
	qsort(s, (size_t)n, sizeof *s, cmp_type);
	return n % 2 ? s[n / 2] : (s[n / 2 - 1] + s[n / 2]) / 2;
}

static type f_stddev(const type *a, int n)    /* sample standard deviation */
{
	type m = f_mean(a, n), q = 0;
	int i;
	for (i = 0; i < n; i++) q += (a[i] - m) * (a[i] - m);
	return sqrt(q / (n - 1));
}

static type f_and(const type *a, int n)
{
	unsigned long long r = to_bits(a[0]);
	int i;
	for (i = 1; i < n; i++) r &= to_bits(a[i]);
	return (type)r;
}

static type f_or(const type *a, int n)
{
	unsigned long long r = to_bits(a[0]);
	int i;
	for (i = 1; i < n; i++) r |= to_bits(a[i]);
	return (type)r;
}

static type f_xor(const type *a, int n)
{
	unsigned long long r = to_bits(a[0]);
	int i;
	for (i = 1; i < n; i++) r ^= to_bits(a[i]);
	return (type)r;
}

static type f_shl(const type *a, int n)
{
	unsigned long long x = to_bits(a[0]);
	(void)n;
	return (type)(x << shift_count(a[1]));
}

static type f_shr(const type *a, int n)
{
	unsigned long long x = to_bits(a[0]);
	(void)n;
	return (type)(x >> shift_count(a[1]));
}

typedef type (*efunc)(const type *, int);

static const struct func
{
	const char *name;
	int min, max;           /* argument count; max -1 = up to E_MAXARGS */
	efunc fn;
	const char *args, *help;
} funcs[] =
{
	{ "abs",    1, 1,  f_abs,    "x",      "absolute value" },
	{ "fabs",   1, 1,  f_abs,    "x",      "same as abs" },
	{ "sgn",    1, 1,  f_sgn,    "x",      "sign: -1, 0 or 1" },
	{ "floor",  1, 1,  f_floor,  "x",      "round down" },
	{ "ceil",   1, 1,  f_ceil,   "x",      "round up" },
	{ "round",  1, 2,  f_round,  "x[,n]",  "round half away from zero, to n decimals" },
	{ "trunc",  1, 1,  f_trunc,  "x",      "round toward zero" },
	{ "sqrt",   1, 1,  f_sqrt,   "x",      "square root" },
	{ "cbrt",   1, 1,  f_cbrt,   "x",      "cube root" },
	{ "exp",    1, 1,  f_exp,    "x",      "e^x" },
	{ "ln",     1, 1,  f_ln,     "x",      "natural logarithm" },
	{ "log",    1, 1,  f_log10,  "x",      "base-10 logarithm" },
	{ "log10",  1, 1,  f_log10,  "x",      "base-10 logarithm" },
	{ "log2",   1, 1,  f_log2,   "x",      "base-2 logarithm" },
	{ "logb",   2, 2,  f_logb,   "b,x",    "logarithm of x to base b" },
	{ "pow",    2, 2,  f_pow,    "x,y",    "x^y" },
	{ "hypot",  2, 2,  f_hypot,  "x,y",    "sqrt(x^2+y^2) without overflow" },
	{ "sin",    1, 1,  f_sin,    "x",      "sine" },
	{ "cos",    1, 1,  f_cos,    "x",      "cosine" },
	{ "tan",    1, 1,  f_tan,    "x",      "tangent" },
	{ "asin",   1, 1,  f_asin,   "x",      "arc sine" },
	{ "acos",   1, 1,  f_acos,   "x",      "arc cosine" },
	{ "atan",   1, 1,  f_atan,   "x",      "arc tangent" },
	{ "atan2",  2, 2,  f_atan2,  "y,x",    "angle of the point (x,y)" },
	{ "sinh",   1, 1,  f_sinh,   "x",      "hyperbolic sine" },
	{ "cosh",   1, 1,  f_cosh,   "x",      "hyperbolic cosine" },
	{ "tanh",   1, 1,  f_tanh,   "x",      "hyperbolic tangent" },
	{ "asinh",  1, 1,  f_asinh,  "x",      "inverse hyperbolic sine" },
	{ "acosh",  1, 1,  f_acosh,  "x",      "inverse hyperbolic cosine" },
	{ "atanh",  1, 1,  f_atanh,  "x",      "inverse hyperbolic tangent" },
	{ "deg",    1, 1,  f_deg,    "x",      "radians to degrees" },
	{ "rad",    1, 1,  f_rad,    "x",      "degrees to radians" },
	{ "gamma",  1, 1,  f_gamma,  "x",      "gamma function" },
	{ "ncr",    2, 2,  f_ncr,    "n,k",    "combinations" },
	{ "npr",    2, 2,  f_npr,    "n,k",    "permutations" },
	{ "gcd",    2, 2,  f_gcd,    "a,b",    "greatest common divisor" },
	{ "lcm",    2, 2,  f_lcm,    "a,b",    "least common multiple" },
	{ "min",    1, -1, f_min,    "x,...",  "smallest argument" },
	{ "max",    1, -1, f_max,    "x,...",  "largest argument" },
	{ "sum",    1, -1, f_sum,    "x,...",  "sum" },
	{ "mean",   1, -1, f_mean,   "x,...",  "arithmetic mean" },
	{ "avg",    1, -1, f_mean,   "x,...",  "same as mean" },
	{ "median", 1, -1, f_median, "x,...",  "median" },
	{ "stddev", 2, -1, f_stddev, "x,...",  "sample standard deviation (n-1)" },
	{ "and",    2, -1, f_and,    "x,...",  "bitwise and" },
	{ "or",     2, -1, f_or,     "x,...",  "bitwise or" },
	{ "xor",    2, -1, f_xor,    "x,...",  "bitwise exclusive or" },
	{ "shl",    2, 2,  f_shl,    "x,n",    "shift left by n bits (mod 2^64)" },
	{ "shr",    2, 2,  f_shr,    "x,n",    "shift right by n bits" },
	{ NULL, 0, 0, NULL, NULL, NULL }
};

static const struct { const char *name; type value; } consts[] =
{
	{ "pi",  M_PI },
	{ "e",   M_E },
	{ "tau", 2 * M_PI },
	{ "phi", 1.61803398874989484820 },
	{ "inf", INFINITY },
	{ "nan", NAN },
	{ NULL, 0 }
};

static const struct func *find_func(const char *name)
{
	const struct func *f;
	for (f = funcs; f->name; f++) if (!strcmp(f->name, name)) return f;
	return NULL;
}

static int find_const(const char *name)
{
	int i;
	for (i = 0; consts[i].name; i++) if (!strcmp(consts[i].name, name)) return i;
	return -1;
}

static int find_var(const char *name)
{
	int i;
	for (i = 0; i < nvars; i++) if (!strcmp(vars[i].name, name)) return i;
	return -1;
}

/* ------------------------------------------------------------------ */
/* parser                                                             */

static type comparison(void);
static type unary(void);

/* Size suffix directly after a number: k K M G T P E (powers of 1000),
   with 'i' powers of 1024 (Ki Mi ...), optionally followed by 'B'.
   It must not be followed by a letter or digit. */
static int size_suffix(const char *s, type *mul, int *len)
{
	static const char units[] = "kMGTPE";
	const char *u;
	int i = 1, bin;

	if (*s == 'K') u = units;
	else if (!*s || !(u = strchr(units, *s))) return 0;
	bin = s[1] == 'i';
	if (bin) i++;
	if (s[i] == 'B') i++;
	if (isalnum((unsigned char)s[i]) || s[i] == '_') return 0;
	*mul = power_of(bin ? 1024 : 1000, (int)(u - units) + 1);
	*len = i;
	return 1;
}

static type number(void)
{
	const char *start = cpos, *q = start;
	char tmp[512], *end;
	int map[513], k = 0, used, len;
	type r, mul;

	/* copy the literal without '_' digit separators, remembering where
	   each copied character came from */
	for (;;)
	{
		char ch = *q;
		if (ch == '_') { q++; continue; }
		if (!(isalnum((unsigned char)ch) || ch == '.' ||
		      ((ch == '+' || ch == '-') && k > 0 && strchr("eEpP", tmp[k - 1]))))
			break;
		if (k == 511) fail("number too long");
		map[k] = (int)(q - start);
		tmp[k++] = ch;
		q++;
	}
	tmp[k] = 0;
	map[k] = (int)(q - start);

	if (tmp[0] == '0' && strchr("bBoO", tmp[1]) && tmp[1])
	{
		int base = (tmp[1] == 'b' || tmp[1] == 'B') ? 2 : 8;
		used = 2;
		r = 0;
		if (!(tmp[2] >= '0' && tmp[2] < '0' + base)) fail("bad number");
		while (tmp[used] >= '0' && tmp[used] < '0' + base) r = r * base + (tmp[used++] - '0');
	}
	else
	{
		/* strtod: correctly rounded decimal, exponents, hex 0x1F, 0x1p4 */
		r = strtod(tmp, &end);
		if (end == tmp) fail("bad number");
		used = (int)(end - tmp);
	}

	p = start + map[used];
	if (size_suffix(p, &mul, &len)) { r *= mul; p += len; }
	next();
	return r;
}

static int arglist(type *a)
{
	char close = (c == '(') ? ')' : ']';
	int n = 0;
	next();
	for (;;)
	{
		if (n == E_MAXARGS) fail("too many arguments");
		a[n++] = comparison();
		if (c == ',') { next(); continue; }
		if (c != close) fail("expected closing bracket");
		next();
		return n;
	}
}

static type name(void)
{
	char f[32];
	const char *start = cpos;
	const struct func *fn;
	type a[E_MAXARGS];
	int len = 0, n, i;

	f[len++] = c;
	while (isalnum((unsigned char)*p) || *p == '_')
	{
		if (len == 31) fail_at(start, "name too long");
		f[len++] = *p++;
	}
	f[len] = 0;
	next();

	if (!strcmp(f, "ans")) return ans;
	if ((i = find_const(f)) >= 0) return consts[i].value;
	if ((i = find_var(f)) >= 0) return vars[i].value;
	if (!(fn = find_func(f)))
	{
		/* as in the original e: a function name directly followed by
		   digits, like sqrt16 or sin2, is the function applied to them */
		for (i = 0; f[i] && !isdigit((unsigned char)f[i]); i++) ;
		if (i == 0 || !f[i] || strspn(f + i, "0123456789") != strlen(f + i))
			fail_at(start, "unknown function or variable");
		f[i] = 0;
		if (!(fn = find_func(f))) fail_at(start, "unknown function or variable");
		p = start + i;
		next();
	}

	/* either a bracketed list, or one signed operand: "sqrt 16", "sin -1" */
	if (c == '(' || c == '[') n = arglist(a);
	else { a[0] = unary(); n = 1; }

	if (n < fn->min || (fn->max >= 0 && n > fn->max))
		fail_at(start, "wrong number of arguments");
	fname_pos = start;
	return fn->fn(a, n);
}

static type primary(void)
{
	if (c == '(' || c == '[')
	{
		char close = (c == '(') ? ')' : ']';
		type r;
		next();
		r = comparison();
		if (c != close) fail("expected closing bracket");
		next();
		return r;
	}
	if (isdigit((unsigned char)c) || c == '.') return number();
	if (isalpha((unsigned char)c)) return name();
	if (c == TOK_PI) { next(); return M_PI; }
	if (c == TOK_ROOT) { next(); return sqrt(unary()); }   /* like sqrt 16 */
	fail(c ? "syntax error" : "unexpected end");
	return 0;
}

static type postfix(void)
{
	type r = primary();
	/* '!' is factorial unless it starts "!=" (but "3!==6" is a factorial) */
	while (c == '!' && (*p != '=' || p[1] == '='))
	{
		next();
		r = factorial(r);
	}
	return r;
}

static type power(void)
{
	type r = postfix();
	if (c == '^' || (c == '*' && *p == '*'))
	{
		if (c == '*') p++;
		next();
		r = power_of(r, unary());
	}
	return r;
}

static type unary(void)
{
	type r;
	/* every recursion (brackets, signs, function arguments) passes here */
	if (++depth > E_MAXDEPTH) fail("expression nested too deeply");
	if (c == '-') { next(); r = -unary(); }
	else if (c == '+') { next(); r = unary(); }
	else r = power();
	depth--;
	return r;
}

static type product(void)
{
	type r = unary();
	for (;;)
	{
		if      (c == '*') { next(); r *= unary(); }
		else if (c == '/') { next(); r /= unary(); }
		else if (c == '%') { next(); r = fmod(r, unary()); }
		/* implicit multiplication before a bracket or a name: 2pi, 3(4+1) */
		else if (c == '(' || c == '[' || c == TOK_PI || c == TOK_ROOT ||
		         isalpha((unsigned char)c)) r *= power();
		else break;
	}
	return r;
}

static type sum(void)
{
	type r = product();
	for (;;)
	{
		if      (c == '+') { next(); r += product(); }
		else if (c == '-') { next(); r -= product(); }
		else break;
	}
	return r;
}

static type comparison(void)
{
	type l = sum();

	if (c == '<' || c == '>')
	{
		char op = c;
		int eq = *p == '=';
		type r;
		if (eq) p++;
		next();
		r = sum();
		if (op == '<') return eq ? l <= r : l < r;
		return eq ? l >= r : l > r;
	}
	if (c == '=')
	{
		if (*p != '=') fail("use == to compare");
		p++;
		next();
		return l == sum();
	}
	if (c == '!' && *p == '=')
	{
		p++;
		next();
		return l != sum();
	}
	return l;
}

static type statement(int *assigned)
{
	*assigned = 0;
	if (isalpha((unsigned char)c))
	{
		const char *start = cpos, *q = cpos, *t;
		while (isalnum((unsigned char)*q) || *q == '_') q++;
		t = q;
		while (*t == ' ' || *t == '\t') t++;
		if (*t == '=' && t[1] != '=')
		{
			char nm[32];
			size_t len = (size_t)(q - start);
			type v;
			int i;

			if (len > 31) fail("name too long");
			memcpy(nm, start, len);
			nm[len] = 0;
			if (!strcmp(nm, "ans") || find_const(nm) >= 0 || find_func(nm))
				fail_at(start, "cannot assign to a built-in name");
			p = t + 1;
			next();
			v = comparison();
			if ((i = find_var(nm)) < 0)
			{
				if (nvars == E_MAXVARS) fail_at(start, "too many variables");
				i = nvars++;
				strcpy(vars[i].name, nm);
			}
			vars[i].value = v;
			*assigned = 1;
			return v;
		}
	}
	return comparison();
}

/* ------------------------------------------------------------------ */
/* output                                                             */

static int format_base(char *out, size_t n, type x)
{
	const char *prefix = opt.base == 16 ? "0x" : opt.base == 2 ? "0b" : "0o";
	int g = opt.base == 8 ? 3 : 4, k = 0, count = 0;
	char sep = opt.sep ? opt.sep : '_', tmp[160];
	unsigned long long u, base = (unsigned long long)opt.base;
	type ax = fabs(x);

	if (!is_int(x)) { warning = "result is not an integer, shown in decimal"; return 0; }
	if (fabs(x) >= E_TWO64) { warning = "result too large for that base, shown in decimal"; return 0; }

	u = (unsigned long long)ax;
	do
	{
		if (opt.group && count && count % g == 0) tmp[k++] = sep;
		tmp[k++] = "0123456789abcdef"[u % base];
		u /= base;
		count++;
	}
	while (u);

	snprintf(out, n, "%s%s", x < 0 ? "-" : "", prefix);
	while (k && strlen(out) + 1 < n)
	{
		size_t l = strlen(out);
		out[l] = tmp[--k];
		out[l + 1] = 0;
	}
	return 1;
}

static void group_digits(char *s, size_t n, char sep)
{
	char out[512], *start, *end;
	size_t o = 0;
	int ndig, i;

	if (strpbrk(s, "eni")) return;          /* exponent, nan, inf */
	start = s + (*s == '-');
	for (end = start; isdigit((unsigned char)*end); end++) ;
	ndig = (int)(end - start);
	if (ndig <= 3) return;

	if (*s == '-') out[o++] = '-';
	for (i = 0; i < ndig; i++)
	{
		if (i && (ndig - i) % 3 == 0) out[o++] = sep;
		out[o++] = start[i];
	}
	snprintf(out + o, sizeof out - o, "%s", end);
	snprintf(s, n, "%s", out);
}

/* exact: the result was computed without rounding (inexact flag clear) */
static void format_value(char *out, size_t n, type x, int exact)
{
	if (isnan(x)) { snprintf(out, n, "nan"); return; }
	if (isinf(x)) { snprintf(out, n, x > 0 ? "inf" : "-inf"); return; }
	if (opt.base != 10 && format_base(out, n, x)) return;

	if (opt.sci)
	{
		snprintf(out, n, "%.*e", opt.prec < 0 ? 14 : opt.prec, x);
		if (opt.prec < 0)   /* 1.23400000000000e+03 -> 1.234e+03 */
		{
			char *e = strchr(out, 'e'), *z = e;
			while (z > out && z[-1] == '0') z--;
			if (z > out && z[-1] == '.') z--;
			memmove(z, e, strlen(e) + 1);
		}
	}
	else if (opt.prec >= 0) snprintf(out, n, "%.*f", opt.prec, x);
	/* whole numbers in full: always up to 2^53, up to 2^64 only when exact,
	   so 2^64 shows all its digits but 3^40 and 2^64-1 do not pretend to */
	else if (is_int(x) && (fabs(x) <= E_TWO53 || (exact && fabs(x) <= E_TWO64)))
		snprintf(out, n, "%.0f", x);
	else                   snprintf(out, n, "%.15g", x);  /* hides 0.1+0.2 noise */

	if (out[0] == '-' && strtod(out, NULL) == 0) memmove(out, out + 1, strlen(out));
	if (opt.group && !opt.sci) group_digits(out, n, opt.sep ? opt.sep : ',');
}

/* ------------------------------------------------------------------ */
/* driver                                                             */

/* Evaluate a ';'-separated program. Results of statements that are not
   assignments go to out (if any); a program of only assignments prints
   its last value. Returns 0, or 1 after printing an error to err. */
static int run_program(const char *s, FILE *out, FILE *err, type *last, int *nonfinite)
{
	static type results[E_MAXSTMTS];
	static int exact[E_MAXSTMTS], nresults, nstmts, last_exact;
	char text[512];
	int assigned, i;
	type v;

	buf = p = s;
	depth = 0;
	nvars = 0;
	ans = 0;
	warning = NULL;
	nresults = nstmts = 0;
	*nonfinite = 0;
	*last = 0;

	if (setjmp(on_error))
	{
		if (err)
		{
			/* the column in characters, not bytes, so the arrow lines up
			   after UTF-8 such as pi */
			int col = 0, left;
			for (i = 0; i < err_col; i++)
				if (((unsigned char)buf[i] & 0xc0) != 0x80) col++;
			fprintf(err, "%s\n", buf);
			/* "message ---^" if it fits left of the column, else "^--- message" */
			left = col - (int)strlen(err_msg) - 4;
			if (left >= 0) fprintf(err, "%*s%s ---^\n", left, "", err_msg);
			else           fprintf(err, "%*s^--- %s\n", col, "", err_msg);
		}
		return 1;
	}

	next();
	for (;;)
	{
		while (c == ';') next();
		if (!c) break;
		if (nstmts == E_MAXSTMTS) fail("too many statements");
		feclearexcept(FE_INEXACT);
		v = statement(&assigned);
		if (c != ';' && c != 0)
			fail(c == ')' || c == ']' ? "unbalanced bracket" : "syntax error");
		nstmts++;
		ans = *last = v;
		last_exact = !fetestexcept(FE_INEXACT);
		if (!assigned) { exact[nresults] = last_exact; results[nresults++] = v; }
	}
	if (!nstmts) fail("empty expression");
	if (!nresults) { exact[0] = last_exact; results[nresults++] = *last; }

	for (i = 0; i < nresults; i++)
	{
		if (!isfinite(results[i])) *nonfinite = 1;
		if (out)
		{
			format_value(text, sizeof text, results[i], exact[i]);
			fprintf(out, "%s\n", text);
		}
	}
	if (warning && err && out) fprintf(err, "e: %s\n", warning);
	return 0;
}

static void usage(FILE *f)
{
	fprintf(f, "usage: e [-xbosdt] [-p N] [-g[C]] expression ...\n"
	           "       e -h    for operators, functions and options\n");
}

static void help(FILE *f)
{
	const struct func *fn;
	int i;

	fprintf(f, "e %s - command-line expression evaluator\n\n", E_VERSION);
	usage(f);
	fprintf(f, "\noptions (each a separate argument; -x -b -o -s -d -t may be combined):\n"
	           "  -x -b -o  print integers in hex, binary, octal\n"
	           "  -s        scientific notation\n"
	           "  -p N      N decimal places (fixed, or in scientific notation)\n"
	           "  -g[C]     group digits with C (default ',' decimal, '_' other bases)\n"
	           "  -d        trigonometric functions use degrees\n"
	           "  -t        print nothing; exit 0 if result non-zero, 1 if zero, 2 on error\n"
	           "  -h        this help\n"
	           "  --        end of options\n"
	           "\noperators, lowest precedence first:\n"
	           "  ;  separates statements      name = value  assigns a variable\n"
	           "  < <= > >= == !=  (1 or 0)    + -    * / %% (fmod), implicit 2pi\n"
	           "  unary - +                    ^ or ** (right-assoc.)    ! factorial\n"
	           "  ( ) or [ ] for grouping and function arguments, ',' between arguments\n"
	           "\nnumbers: 42  .5  1e-3  0xff  0x1p4  0b1011  0o17  1_000_000\n"
	           "suffixes: k M G T P E (x1000^n), Ki Mi Gi Ti Pi Ei (x1024^n), optional B\n"
	           "also accepted: \xcf\x80" " (pi)  \xc3\x97" " \xc2\xb7" " (*)  \xc3\xb7" " (/)  "
	           "\xe2\x88\x92" " (-)  \xe2\x88\x9a" " (sqrt)\n"
	           "\nconstants:");
	for (i = 0; consts[i].name; i++) fprintf(f, " %s", consts[i].name);
	fprintf(f, " ans (previous statement)\n\nfunctions:\n");
	for (fn = funcs; fn->name; fn++)
	{
		char sig[32];
		snprintf(sig, sizeof sig, "%s(%s)", fn->name, fn->args);
		fprintf(f, "  %-16s %s\n", sig, fn->help);
	}
}

static int all_digits(const char *s)
{
	if (!*s) return 0;
	for (; *s; s++) if (!isdigit((unsigned char)*s)) return 0;
	return 1;
}

static int e_run(int argc, char **argv, FILE *out, FILE *err)
{
	size_t len = 0;
	char *s;
	int i, j, status, nonfinite;
	type last;

	reset_options();

	/* options are recognised only if the whole argument is an option,
	   so "-5+3", "-pi" and "-sin 1" are expressions */
	for (i = 1; i < argc; i++)
	{
		const char *a = argv[i];
		if (a[0] != '-' || !a[1]) break;
		if (!strcmp(a, "--")) { i++; break; }
		if (!strcmp(a, "--help")) { help(out); return 0; }
		if (!strcmp(a, "--version")) { fprintf(out, "e %s\n", E_VERSION); return 0; }

		if (a[1] == 'p' && (!a[2] || all_digits(a + 2)))
		{
			const char *num = a[2] ? a + 2 : (i + 1 < argc ? argv[++i] : "");
			if (!all_digits(num) || strlen(num) > 2 || atoi(num) > 40)
			{
				fprintf(err, "e: -p needs a number of decimal places from 0 to 40\n");
				return 1;
			}
			opt.prec = atoi(num);
			continue;
		}
		if (a[1] == 'g' && (!a[2] || (!a[3] && !isalnum((unsigned char)a[2]))))
		{
			opt.group = 1;
			opt.sep = a[2];
			continue;
		}
		if (strspn(a + 1, "xbosdth") != strlen(a + 1)) break;

		for (j = 1; a[j]; j++)
			switch (a[j])
			{
				case 'x': opt.base = 16; break;
				case 'b': opt.base = 2;  break;
				case 'o': opt.base = 8;  break;
				case 's': opt.sci = 1;   break;
				case 'd': opt.degrees = 1; break;
				case 't': opt.test = 1;  break;
				case 'h': help(out); return 0;
				default: break;
			}
	}

	if (i >= argc) { usage(err); return 1; }

	/* join the remaining arguments with spaces: e 2 + 3 */
	for (j = i; j < argc; j++) len += strlen(argv[j]) + 1;
	if (!(s = malloc(len + 1))) return 1;
	s[0] = 0;
	for (j = i; j < argc; j++)
	{
		if (j > i) strcat(s, " ");
		strcat(s, argv[j]);
	}

	status = run_program(s, opt.test ? NULL : out, err, &last, &nonfinite);
	free(s);

	if (opt.test) return status || isnan(last) ? 2 : last != 0 ? 0 : 1;
	if (status) return 1;
	return nonfinite ? 2 : 0;
}

#ifndef E_TEST
int main(int argc, char **argv)
{
	return e_run(argc, argv, stdout, stderr);
}
#endif
