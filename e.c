/* e - tiny command-line expression evaluator
 *
 * Based on "e" by Apostolos Dimitromanolakis (GPL-2), later extended.
 * This revision: proper unary-minus precedence, "sqrt 16" / "sin pi" without
 * parentheses, implicit multiplication (2pi), exact number parsing (strtod),
 * hex/binary input, multi-argument functions, interactive mode with "ans",
 * errors on stderr with a correctly placed caret.
 *
 * Build: cc -O2 -Wall -o e e.c -lm
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <setjmp.h>
#include <unistd.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif

typedef double type;

static const char *buf;     /* whole expression */
static const char *p;       /* position of the NEXT unread char */
static char c;              /* current lookahead (non-space) */
static const char *cpos;    /* where c was read from (for the caret) */
static type ans = 0;
static int interactive = 0;
static jmp_buf on_error;

static void next(void)
{
	while (*p == ' ' || *p == '\t') p++;
	cpos = p;
	c = *p ? *p++ : 0;
}

static void fail(const char *msg)
{
	int col = (int)(cpos - buf);
	fprintf(stderr, "%s\n", buf);
	if (col > 16) fprintf(stderr, "%*s%s ---^\n", col - 16, "", msg);
	else          fprintf(stderr, "%*s^--- %s\n", col, "", msg);
	if (interactive) longjmp(on_error, 1);
	exit(1);
}

static type E(void);
static type unary(void);
static type postfix(void);

static type number(void)
{
	const char *start = cpos;
	char *end;
	type r;

	if (start[0] == '0' && (start[1] == 'b' || start[1] == 'B'))
	{
		/* binary: 0b1011 */
		const char *q = start + 2;
		r = 0;
		if (*q != '0' && *q != '1') fail("bad binary number");
		while (*q == '0' || *q == '1') r = r * 2 + (*q++ - '0');
		end = (char *)q;
	}
	else
	{
		/* strtod: exact decimal conversion, also 1e-3, 0x1F, 0x1p4 */
		r = strtod(start, &end);
		if (end == start) fail("bad number");
	}
	p = end;
	next();
	return r;
}

/* Comma-separated argument list after '(' or '[', returns count */
static int arglist(type *a, int max)
{
	char close = (c == '(') ? ')' : ']';
	int n = 0;
	next();
	for (;;)
	{
		if (n == max) fail("too many arguments");
		a[n++] = E();
		if (c == ',') { next(); continue; }
		if (c != close) fail("expected closing bracket");
		next();
		return n;
	}
}

static type gcd_(type a, type b)
{
	a = fabs(a); b = fabs(b);
	while (b != 0) { type t = fmod(a, b); a = b; b = t; }
	return a;
}

static type function(void)
{
	char f[32];
	const char *start = cpos;
	int len = 0, n;
	type a[8], v;

	/* identifier: letter followed by letters/digits with NO space inside,
	   so "log10(x)" works but "log 100" is log(100) */
	f[len++] = c;
	while (isalnum((unsigned char)*p) || *p == '_')
	{
		if (len == 31) fail("name too long");
		f[len++] = *p++;
	}
	f[len] = 0;
	next();

	if (!strcmp(f, "pi"))  return M_PI;
	if (!strcmp(f, "e"))   return M_E;
	if (!strcmp(f, "tau")) return 2 * M_PI;
	if (!strcmp(f, "ans")) return ans;
	if (!strcmp(f, "inf")) return INFINITY;
	if (!strcmp(f, "nan")) return NAN;

	/* argument: either a bracketed list, or a single signed operand
	   ("sin pi", "sqrt 16", "sin -1"); note "sin x^2" = (sin x)^2 */
	if (c == '(' || c == '[') n = arglist(a, 8);
	else { a[0] = unary(); n = 1; }
	v = a[0];

#define F1(name, expr) if (!strcmp(f, name)) { if (n != 1) goto argc; return expr; }
#define F2(name, expr) if (!strcmp(f, name)) { if (n != 2) goto argc; return expr; }

	F1("abs", fabs(v))   F1("fabs", fabs(v))  F1("sgn", (v > 0) - (v < 0))
	F1("floor", floor(v)) F1("ceil", ceil(v)) F1("round", round(v)) F1("trunc", trunc(v))
	F1("sqrt", sqrt(v))  F1("cbrt", cbrt(v))  F1("exp", exp(v))
	F1("sin", sin(v))    F1("cos", cos(v))    F1("tan", tan(v))
	F1("asin", asin(v))  F1("acos", acos(v))  F1("atan", atan(v))
	F1("sinh", sinh(v))  F1("cosh", cosh(v))  F1("tanh", tanh(v))
	F1("asinh", asinh(v)) F1("acosh", acosh(v)) F1("atanh", atanh(v))
	F1("ln", log(v))     F1("log", log10(v))  F1("log10", log10(v)) F1("log2", log2(v))
	F1("gamma", tgamma(v))
	F1("deg", v * 180 / M_PI)   /* radians -> degrees */
	F1("rad", v * M_PI / 180)   /* degrees -> radians */

	F2("atan2", atan2(a[0], a[1]))
	F2("hypot", hypot(a[0], a[1]))
	F2("pow",   pow(a[0], a[1]))
	F2("logb",  log(a[1]) / log(a[0]))     /* logb(2,8) = 3 */
	F2("gcd",   gcd_(a[0], a[1]))
	F2("ncr",   round(tgamma(a[0] + 1) / (tgamma(a[1] + 1) * tgamma(a[0] - a[1] + 1))))

	if (!strcmp(f, "min") || !strcmp(f, "max"))
	{
		int i, mx = f[1] == 'a';
		for (i = 1; i < n; i++) if (mx ? a[i] > v : a[i] < v) v = a[i];
		return v;
	}

	cpos = start;
	fail("unknown function");
argc:
	cpos = start;
	fail("wrong number of arguments");
	return 0;
}

static type primary(void)
{
	if (c == '(' || c == '[')
	{
		char close = (c == '(') ? ')' : ']';
		type r;
		next();
		r = E();
		if (c != close) fail("expected closing bracket");
		next();
		return r;
	}
	if (isdigit((unsigned char)c) || c == '.') return number();
	if (isalpha((unsigned char)c)) return function();
	fail(c ? "syntax error" : "unexpected end");
	return 0;
}

/* postfix: primary followed by any number of '!' */
static type postfix(void)
{
	type r = primary();
	while (c == '!') { next(); r = tgamma(r + 1); }
	return r;
}

/* power: right-associative, binds tighter than unary minus on its left
   (-2^2 = -4) but allows a sign on its right (2^-1 = 0.5) */
static type power(void)
{
	type r = postfix();
	if (c == '^') { next(); r = pow(r, unary()); }
	return r;
}

static type unary(void)
{
	if (c == '-') { next(); return -unary(); }
	if (c == '+') { next(); return unary(); }
	return power();
}

static int starts_operand(void)
{
	return c == '(' || c == '[' || c == '.' || isalnum((unsigned char)c);
}

static type F(void)
{
	type r = unary();
	for (;;)
	{
		if      (c == '*') { next(); r *= unary(); }
		else if (c == '/') { next(); r /= unary(); }
		else if (c == '%') { next(); r = fmod(r, unary()); }
		else if (starts_operand()) r *= power();  /* implicit: 2pi, 3(4+1) */
		else break;
	}
	return r;
}

static type E(void)
{
	type r = F();
	for (;;)
	{
		if      (c == '+') { next(); r += F(); }
		else if (c == '-') { next(); r -= F(); }
		else break;
	}
	return r;
}

static type evaluate(const char *s)
{
	type r;
	buf = p = s;
	next();
	r = E();
	if (c != 0) fail("syntax error");
	return r;
}

static void print(type x)
{
	if (isnan(x))      { puts("nan"); return; }
	if (isinf(x))      { puts(x > 0 ? "inf" : "-inf"); return; }
	if (x == 0)        { puts("0"); return; }   /* also hides -0 */
	if (x == floor(x) && fabs(x) < 1e18) printf("%.0f\n", x);
	else printf("%.15g\n", x);  /* 15 digits hides 0.1+0.2 noise */
}

int main(int argc, char **argv)
{
	size_t len = 0;
	char *s, line[4096];
	int i;

	if (argc >= 2)
	{
		/* join all arguments with spaces: e 2 + 3 */
		for (i = 1; i < argc; i++) len += strlen(argv[i]) + 1;
		s = malloc(len + 1);
		if (!s) return 1;
		s[0] = 0;
		for (i = 1; i < argc; i++) { if (i > 1) strcat(s, " "); strcat(s, argv[i]); }
		print(evaluate(s));
		free(s);
		return 0;
	}

	/* no arguments: read expressions line by line (REPL or pipe) */
	interactive = 1;
	if (isatty(0)) fputs("> ", stdout);
	while (fgets(line, sizeof line, stdin))
	{
		line[strcspn(line, "\r\n")] = 0;
		if (line[0] && !setjmp(on_error))
		{
			ans = evaluate(line);
			print(ans);
		}
		if (isatty(0)) fputs("> ", stdout);
	}
	return 0;
}
