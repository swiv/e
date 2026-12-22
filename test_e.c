/* Unit tests for e.c
 *
 * Written by Claude (Anthropic, Claude Opus 5.5), 2026-11-16, for e.c.
 *
 * Build and run:  cc -O2 -Wall -o test_e test_e.c -lm && ./test_e   (or: make test)
 * Prints each failing check with its line number; exit status 0 if all pass.
 *
 * VAL    expression evaluates to a value (relative tolerance 1e-12)
 * EXACT  expression evaluates to exactly this value (nan matches nan)
 * ERR    expression fails with a message containing text, at a column
 * CLI    full command line: exact stdout, exit status, empty stderr
 * CLIE   as CLI, and stderr must contain the given text
 */

#define E_TEST
#include "e.c"
#include <stdarg.h>

static int n_tests, n_failed;
static const char *section = "";

static void report(int ok, int line, const char *fmt, ...)
{
	va_list ap;
	n_tests++;
	if (ok) return;
	n_failed++;
	fprintf(stderr, "FAIL [%s] test_e.c:%d: ", section, line);
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fputc('\n', stderr);
}

static int close_to(type a, type b)
{
	if (isnan(b)) return isnan(a);
	if (isinf(b)) return a == b;
	return fabs(a - b) <= 1e-12 * fmax(1, fabs(b));
}

static void check_val(int line, const char *expr, type expected, int exact)
{
	type r;
	int nf;
	if (run_program(expr, NULL, NULL, &r, &nf))
	{
		report(0, line, "'%s': unexpected error '%s' at column %d", expr, err_msg, err_col);
		return;
	}
	report(exact ? (r == expected || (isnan(r) && isnan(expected))) : close_to(r, expected),
	       line, "'%s' = %.17g, expected %.17g", expr, r, expected);
}

static void check_err(int line, const char *expr, const char *msg, int col)
{
	type r;
	int nf;
	if (!run_program(expr, NULL, NULL, &r, &nf))
	{
		report(0, line, "'%s': expected error '%s', got value %.17g", expr, msg, r);
		return;
	}
	report(strstr(err_msg, msg) != NULL && (col < 0 || col == err_col), line,
	       "'%s': error '%s' at column %d, expected '%s' at column %d",
	       expr, err_msg, err_col, msg, col);
}

static void slurp(FILE *f, char *s, size_t n)
{
	size_t k;
	rewind(f);
	k = fread(s, 1, n - 1, f);
	s[k] = 0;
	fclose(f);
}

static void check_cli(int line, const char *want_out, const char *want_err,
                      int want_status, ...)
{
	char *argv[32], out_s[8192], err_s[8192], cmd[512] = "e";
	FILE *out = tmpfile(), *err = tmpfile();
	int argc = 1, status;
	va_list ap;

	argv[0] = "e";
	va_start(ap, want_status);
	while (argc < 31 && (argv[argc] = va_arg(ap, char *)) != NULL)
	{
		strcat(cmd, " ");
		strncat(cmd, argv[argc], sizeof cmd - strlen(cmd) - 1);
		argc++;
	}
	va_end(ap);
	argv[argc] = NULL;

	status = e_run(argc, argv, out, err);
	slurp(out, out_s, sizeof out_s);
	slurp(err, err_s, sizeof err_s);
	reset_options();

	report(status == want_status, line, "%s: exit status %d, expected %d", cmd, status, want_status);
	if (want_out)
		report(!strcmp(out_s, want_out), line, "%s: stdout \"%s\", expected \"%s\"", cmd, out_s, want_out);
	if (want_err)
		report(strstr(err_s, want_err) != NULL, line, "%s: stderr \"%s\" lacks \"%s\"", cmd, err_s, want_err);
	else
		report(err_s[0] == 0, line, "%s: unexpected stderr \"%s\"", cmd, err_s);
}

#define VAL(e, x)          check_val(__LINE__, e, x, 0)
#define EXACT(e, x)        check_val(__LINE__, e, x, 1)
#define ERR(e, m, col)     check_err(__LINE__, e, m, col)
#define CLI(o, st, ...)    check_cli(__LINE__, o, NULL, st, __VA_ARGS__, (char *)NULL)
#define CLIE(o, m, st, ...) check_cli(__LINE__, o, m, st, __VA_ARGS__, (char *)NULL)
#define SECTION(s)         (section = (s), reset_options())

/* ------------------------------------------------------------------ */

static void test_numbers(void)
{
	SECTION("numbers");
	EXACT("42", 42);
	EXACT("0", 0);
	EXACT("3.25", 3.25);
	EXACT(".5", 0.5);
	EXACT("5.", 5);
	EXACT("0.1", 0.1);                     /* correctly rounded, like the C literal */
	EXACT("1.23456789012345678", 1.23456789012345678);
	EXACT("1e3", 1000);
	EXACT("1E3", 1000);
	EXACT("1e-3", 0.001);
	EXACT("2.5e+2", 250);
	EXACT("1e400", INFINITY);
	EXACT("1e-400", 0);
	EXACT("0xff", 255);
	EXACT("0XFF", 255);
	EXACT("0x1p4", 16);                    /* hex float */
	EXACT("0x1e+3", 33);                   /* 'e' is a hex digit, +3 is addition */
	EXACT("0b1011", 11);
	EXACT("0B11", 3);
	EXACT("0o17", 15);
	EXACT("0O17", 15);
	EXACT("010", 10);                      /* leading zero is NOT octal */
	EXACT("1_000_000", 1e6);
	EXACT("0xff_ff", 65535);
	EXACT("0b1111_0000", 240);
	EXACT("1_0.2_5", 10.25);
	ERR("0b2", "bad number", 0);
	ERR("0b", "bad number", 0);
	ERR("0o8", "bad number", 0);
	ERR(".", "bad number", 0);
	ERR("0x", "unknown", 1);               /* 0 times variable x */
	ERR("1.2.3", "syntax error", 3);
	ERR("2 3", "syntax error", 2);         /* no implicit multiplication of numbers */
	{
		char big[700];
		memset(big, '9', 309); big[309] = 0;
		VAL(big, INFINITY);                  /* 309 digits: overflows to inf */
		memset(big, '9', 308); big[308] = 0;
		VAL(big, 1e308);
		memset(big, '1', 600); big[600] = 0;
		ERR(big, "number too long", 0);
	}
}

static void test_suffixes(void)
{
	SECTION("size suffixes");
	EXACT("1k", 1e3);
	EXACT("1K", 1e3);
	EXACT("2M", 2e6);
	EXACT("1G", 1e9);
	EXACT("1T", 1e12);
	EXACT("1P", 1e15);
	EXACT("1E", 1e18);
	EXACT("1Ki", 1024);
	EXACT("1ki", 1024);
	EXACT("1Mi", 1048576);
	EXACT("1Gi", 1073741824.0);
	EXACT("1Ti", 1099511627776.0);
	EXACT("1Pi", 1125899906842624.0);
	EXACT("1Ei", 1152921504606846976.0);
	EXACT("2Pi", 2251799813685248.0);      /* pebi, not 2*pi */
	EXACT("1KiB", 1024);
	EXACT("4GB", 4e9);
	EXACT("1.5k", 1500);
	EXACT("0x10k", 16000);
	EXACT("0b11k", 3000);
	EXACT("1_000k", 1e6);
	EXACT("2k+1", 2001);
	EXACT("2(1k)", 2000);
	VAL("700Mi/128k", 5734.4);
	VAL("1e", M_E);                        /* lowercase e is the constant */
	VAL("2e", 2 * M_E);
	ERR("2km", "unknown", 1);              /* suffix must stand alone */
	ERR("2 k", "unknown", 2);              /* and must be attached */
	ERR("1Gb", "unknown", 1);
}

static void test_operators(void)
{
	SECTION("operators");
	EXACT("1+2*3", 7);
	EXACT("(1+2)*3", 9);
	EXACT("[1+2]*3", 9);
	EXACT("1 + 2", 3);
	EXACT("1\t+\t2", 3);
	EXACT("10-4-3", 3);                    /* left-associative */
	EXACT("2*3/4", 1.5);
	EXACT("100/10/5", 2);
	EXACT("2^3^2", 512);                   /* right-associative */
	EXACT("2**3**2", 512);
	EXACT("(2^3)^2", 64);
	EXACT("-2^2", -4);
	EXACT("(-2)^2", 4);
	EXACT("2^-1", 0.5);
	EXACT("2^-2^2", 0.0625);
	EXACT("--2", 2);
	EXACT("-+-2", 2);
	EXACT("+5", 5);
	EXACT("2*-3", -6);
	EXACT("10%3", 1);
	EXACT("-10%3", -1);                    /* fmod: sign of the dividend */
	EXACT("10%-3", 1);
	EXACT("5.5%2", 1.5);
	EXACT("1/0", INFINITY);
	EXACT("-1/0", -INFINITY);
	EXACT("0/0", NAN);
	EXACT("2^1024", INFINITY);
	EXACT("0^0", 1);
	VAL("2^0.5", sqrt(2));
	EXACT("(-8)^(1/3)", NAN);              /* use cbrt for odd roots */
	ERR("1+*2", "syntax error", 2);
	ERR("2#3", "syntax error", 1);
	ERR("1+", "unexpected end", 2);
	ERR("2*(3+", "unexpected end", 5);
	ERR("(1+2", "expected closing bracket", 4);
	ERR("[1+2)", "expected closing bracket", 4);
	ERR("1+2)", "unbalanced bracket", 3);
	ERR("", "empty", 0);

	SECTION("factorial");
	EXACT("0!", 1);
	EXACT("1!", 1);
	EXACT("5!", 120);
	EXACT("3!!", 720);                     /* (3!)!, not a double factorial */
	EXACT("-3!", -6);
	EXACT("(-3)!", NAN);
	EXACT("2^3!", 64);
	EXACT("20!", 2432902008176640000.0);
	EXACT("22!", 1124000727777607680000.0);
	VAL("0.5!", sqrt(M_PI) / 2);
	VAL("170!", 7.257415615307994e306);
	EXACT("171!", INFINITY);

	SECTION("implicit multiplication");
	VAL("2pi", 2 * M_PI);
	EXACT("3(4+1)", 15);
	EXACT("(2)(3)", 6);
	EXACT("2[3]", 6);
	EXACT("2 sqrt 16", 8);
	EXACT("2(3)^2", 18);
	VAL("2pi^2", 2 * M_PI * M_PI);
	EXACT("4 / 2(1+1)", 4);                /* implicit binds like '*': (4/2)*2 */

	SECTION("comparisons");
	EXACT("1<2", 1);
	EXACT("2<1", 0);
	EXACT("2<=2", 1);
	EXACT("3>=4", 0);
	EXACT("3>2", 1);
	EXACT("2>2", 0);
	EXACT("2==2", 1);
	EXACT("2!=2", 0);
	EXACT("3!=6", 1);
	EXACT("3 != 6", 1);
	EXACT("3!==6", 1);
	EXACT("1+1<3", 1);
	EXACT("(1<2)+(2<3)", 2);
	EXACT("0.1+0.2==0.3", 0);              /* binary floating point */
	EXACT("nan==nan", 0);
	EXACT("nan!=nan", 1);
	EXACT("inf>1e308", 1);
	ERR("1=2", "use ==", 1);
	ERR("1<2<3", "syntax error", 3);
}

static void test_constants(void)
{
	SECTION("constants");
	EXACT("pi", M_PI);
	EXACT("e", M_E);
	EXACT("tau", 2 * M_PI);
	VAL("phi", (1 + sqrt(5)) / 2);
	EXACT("inf", INFINITY);
	EXACT("-inf", -INFINITY);
	EXACT("nan", NAN);
	EXACT("ans", 0);
	ERR("Pi", "unknown", 0);               /* names are case-sensitive */
	ERR("PI", "unknown", 0);
}

static void test_functions(void)
{
	SECTION("call syntax");
	EXACT("sqrt(16)", 4);
	EXACT("sqrt[16]", 4);
	EXACT("sqrt 16", 4);
	EXACT("sqrt  16", 4);
	EXACT("sqrt 4^2", 4);                  /* argument includes ^: sqrt(4^2) */
	VAL("sqrt 2 * 2", 2 * sqrt(2));        /* but not *: sqrt(2)*2 */
	VAL("sqrt 3!+3", sqrt(6) + 3);         /* sqrt(3!) + 3 */
	EXACT("abs -3 + 1", 4);
	EXACT("log10 1000", 3);
	EXACT("log10(1000)", 3);
	EXACT("sqrt sqrt 16", 2);
	EXACT("sqrt(sqrt(256))", 4);
	EXACT("sqrt16", 4);                    /* original e: name then digits */
	EXACT("sin0", 0);
	EXACT("sqrt16^2", 16);
	VAL("log1000", 3);
	VAL("log256", log10(256));             /* base 10 here, base 2 in the original */
	VAL("log2 256", 8);
	EXACT("x1=7; x1", 7);                  /* a variable wins over the split */
	ERR("abc12", "unknown", 0);
	ERR("sqrt16x", "unknown", 0);
	ERR("foo(2)", "unknown", 0);
	ERR("1+foo", "unknown", 2);
	ERR("atan2(1)", "wrong number", 0);
	ERR("sin(1,2)", "wrong number", 0);
	ERR("sqrt()", "syntax error", 5);
	ERR("sin", "unexpected end", 3);
	ERR("max(1,)", "syntax error", 6);
	ERR("abcdefghijklmnopqrstuvwxyzabcdefgh", "name too long", 0);

	SECTION("rounding");
	EXACT("abs(-3)", 3);
	EXACT("fabs(-2.5)", 2.5);
	EXACT("sgn(-4)", -1);
	EXACT("sgn(0)", 0);
	EXACT("sgn(7)", 1);
	EXACT("floor(-2.5)", -3);
	EXACT("ceil(-2.5)", -2);
	EXACT("trunc(-2.7)", -2);
	EXACT("round(2.5)", 3);
	EXACT("round(-2.5)", -3);              /* half away from zero */
	EXACT("round(0.5)", 1);
	VAL("round(3.14159,2)", 3.14);
	VAL("round(-3.14159,3)", -3.142);
	EXACT("round(2.5,0)", 3);
	EXACT("round(1234.5,-2)", 1200);
	EXACT("round(1250,-2)", 1300);
	EXACT("round(1.005,2)", 1);            /* 1.005 is 1.00499999... in binary */
	ERR("round(1,1.5)", "decimals", 0);
	ERR("round(1,2,3)", "wrong number", 0);

	SECTION("powers and logarithms");
	EXACT("sqrt(0)", 0);
	VAL("sqrt 2", sqrt(2));
	EXACT("sqrt(-1)", NAN);
	VAL("cbrt(27)", 3);
	VAL("cbrt(-8)", -2);
	EXACT("exp(0)", 1);
	VAL("exp 1", M_E);
	VAL("ln e", 1);
	EXACT("ln 1", 0);
	EXACT("ln 0", -INFINITY);
	EXACT("ln(-1)", NAN);
	VAL("log 1000", 3);
	VAL("log10(0.01)", -2);
	VAL("log2(1024)", 10);
	VAL("log2 0.5", -1);
	VAL("logb(2,8)", 3);
	VAL("logb(10,1e6)", 6);
	VAL("logb(3,81)", 4);
	EXACT("pow(2,10)", 1024);
	EXACT("pow(-8,1/3)", NAN);
	VAL("hypot(3,4)", 5);
	VAL("hypot(1e200,1e200)", sqrt(2) * 1e200);   /* no overflow */

	SECTION("trigonometry, radians");
	EXACT("sin 0", 0);
	VAL("sin(pi/6)", 0.5);
	EXACT("cos 0", 1);
	VAL("cos pi", -1);
	VAL("tan(pi/4)", 1);
	EXACT("abs(sin pi) < 1e-15", 1);       /* ~1.2e-16, not exactly 0 */
	EXACT("tan(pi/2) > 1e15", 1);          /* huge, not inf */
	VAL("sin 30", -0.98803162409286178);
	VAL("asin 1", M_PI / 2);
	VAL("acos(-1)", M_PI);
	VAL("atan 1", M_PI / 4);
	VAL("atan2(1,1)", M_PI / 4);
	VAL("atan2(1,-1)", 3 * M_PI / 4);
	VAL("atan2(-1,-1)", -3 * M_PI / 4);
	VAL("atan2(0,-1)", M_PI);
	EXACT("asin 2", NAN);
	VAL("deg pi", 180);
	VAL("rad 180", M_PI);
	VAL("deg atan 1", 45);

	SECTION("hyperbolic");
	EXACT("sinh 0", 0);
	VAL("sinh 1", 1.1752011936438014);
	VAL("cosh 0", 1);
	VAL("tanh(1e3)", 1);
	VAL("asinh(sinh 2)", 2);
	VAL("acosh(cosh 2)", 2);
	VAL("atanh(0.5)", 0.54930614433405489);
	EXACT("acosh(0.5)", NAN);
	EXACT("atanh(1)", INFINITY);

	SECTION("combinatorics");
	VAL("gamma 5", 24);
	VAL("gamma(0.5)", sqrt(M_PI));
	EXACT("ncr(6,2)", 15);
	EXACT("ncr(50,25)", 126410606437752.0);
	EXACT("ncr(5,0)", 1);
	EXACT("ncr(5,5)", 1);
	EXACT("ncr(0,0)", 1);
	EXACT("ncr(5,6)", 0);
	EXACT("ncr(5,-1)", 0);
	VAL("ncr(4.5,2)", 7.875);
	EXACT("npr(5,2)", 20);
	EXACT("npr(10,10)", 3628800);
	EXACT("npr(5,0)", 1);
	EXACT("npr(5,6)", 0);
	EXACT("gcd(12,18)", 6);
	EXACT("gcd(-12,18)", 6);
	EXACT("gcd(0,5)", 5);
	EXACT("gcd(0,0)", 0);
	EXACT("gcd(17,5)", 1);
	VAL("gcd(2.5,1)", 0.5);                /* also works on non-integers */
	EXACT("lcm(4,6)", 12);
	EXACT("lcm(-4,6)", 12);
	EXACT("lcm(0,5)", 0);
	EXACT("lcm(21,6)", 42);

	SECTION("statistics");
	EXACT("min(3,1,2)", 1);
	EXACT("max(3,1,2)", 3);
	EXACT("min(5)", 5);
	EXACT("max(-1,-5)", -1);
	EXACT("max 7", 7);
	EXACT("sum(1,2,3,4)", 10);
	EXACT("sum(5)", 5);
	EXACT("mean(1,2,3,4)", 2.5);
	EXACT("avg(2,4)", 3);
	EXACT("median(3,1,2)", 2);
	EXACT("median(4,1,3,2)", 2.5);
	EXACT("median(5)", 5);
	EXACT("median(9,-1,9,0)", 4.5);
	VAL("stddev(2,4,4,4,5,5,7,9)", 2.1380899352993950);
	EXACT("stddev(1,1)", 0);
	VAL("stddev(1,2)", sqrt(0.5));
	ERR("stddev(5)", "wrong number", 0);
	VAL("sum(0.1,0.2,0.3)", 0.6);

	SECTION("bit functions");
	EXACT("and(12,10)", 8);
	EXACT("or(12,10)", 14);
	EXACT("xor(12,10)", 6);
	EXACT("and(7,6,4)", 4);
	EXACT("or(1,2,4)", 7);
	EXACT("xor(1,1,1)", 1);
	EXACT("and(0xff00,0x0ff0)", 0x0f00);
	EXACT("shl(1,10)", 1024);
	EXACT("shr(1024,3)", 128);
	EXACT("shr(5,0)", 5);
	EXACT("shr(1,1)", 0);
	EXACT("shl(1,63)", 9223372036854775808.0);
	EXACT("shl(3,63)", 9223372036854775808.0);   /* wraps modulo 2^64 */
	EXACT("or(2^53,1)", 9007199254740992.0);     /* 2^53+1 not representable */
	ERR("and(1.5,1)", "bit functions", 0);
	ERR("and(-1,1)", "bit functions", 0);
	ERR("or(2^64,1)", "bit functions", 0);
	ERR("and(0xffffffffffffffff,1)", "bit functions", 0); /* rounds to 2^64 */
	ERR("1+xor(1,nan)", "bit functions", 2);
	ERR("shl(1,64)", "shift count", 0);
	ERR("shr(1,-1)", "shift count", 0);
	ERR("shl(1,0.5)", "shift count", 0);
	ERR("and(1)", "wrong number", 0);
}

static void test_arg_limits(void)
{
	char s[1024];
	int i;

	SECTION("argument limits");
	strcpy(s, "sum(1");
	for (i = 1; i < E_MAXARGS; i++) strcat(s, ",1");
	strcat(s, ")");
	EXACT(s, E_MAXARGS);
	s[strlen(s) - 1] = 0;
	strcat(s, ",1)");
	ERR(s, "too many arguments", -1);

	s[0] = 0;
	for (i = 0; i <= E_MAXVARS; i++) sprintf(s + strlen(s), "v%d=%d;", i, i);
	ERR(s, "too many variables", -1);

	s[0] = 0;
	for (i = 0; i <= E_MAXSTMTS; i++) strcat(s, "1;");
	ERR(s, "too many statements", -1);
}

static void test_degrees(void)
{
	SECTION("degree mode");
	opt.degrees = 1;
	EXACT("sin 30", 0.5);
	EXACT("sin 90", 1);
	EXACT("sin 180", 0);
	EXACT("sin 270", -1);
	EXACT("sin 360", 0);
	EXACT("sin -30", -0.5);
	EXACT("sin 390", 0.5);
	EXACT("sin 150", 0.5);
	EXACT("sin 210", -0.5);
	VAL("sin 45", sqrt(2) / 2);
	VAL("sin 60", sqrt(3) / 2);
	EXACT("cos 0", 1);
	EXACT("cos 60", 0.5);
	EXACT("cos 90", 0);
	EXACT("cos 120", -0.5);
	EXACT("cos 180", -1);
	EXACT("cos -90", 0);
	EXACT("tan 0", 0);
	EXACT("tan 45", 1);
	EXACT("tan 135", -1);
	EXACT("tan -45", -1);
	EXACT("tan 90", INFINITY);
	EXACT("tan 270", INFINITY);
	VAL("tan 60", sqrt(3));
	VAL("asin 1", 90);
	VAL("asin 0.5", 30);
	VAL("acos 0", 90);
	VAL("atan 1", 45);
	VAL("atan2(1,-1)", 135);
	VAL("deg pi", 180);                    /* deg/rad are unaffected */
	VAL("rad 180", M_PI);
	VAL("sinh 1", 1.1752011936438014);     /* hyperbolic are unaffected */
	reset_options();
	VAL("sin 30", -0.98803162409286178);   /* back to radians */
}

static void test_variables(void)
{
	SECTION("statements and variables");
	EXACT("x=3; x^2", 9);
	EXACT("x=3", 3);
	EXACT("a=2; b=3; a*b", 6);
	EXACT("x=1; x=x+1; x", 2);
	EXACT("x = 3 ; 2x", 6);
	VAL("r=2; pi r^2", 4 * M_PI);
	EXACT("2+3; ans*2", 10);
	EXACT("x1=5; x1", 5);
	EXACT("my_var=2; my_var", 2);
	EXACT("x=2;", 2);
	EXACT(";;1;;", 1);
	EXACT("x=2; x==2", 1);
	ERR("x=y=1", "unknown", 2);            /* no chained assignment */
	EXACT("k=3; 2k", 2000);                /* suffix wins over variable k */
	EXACT("k=3; 2 k", 6);
	EXACT("t=3; t!", 6);
	ERR("pi=3", "built-in", 0);
	ERR("sin=3", "built-in", 0);
	ERR("ans=1", "built-in", 0);
	ERR("e=1", "built-in", 0);
	ERR("y+1", "unknown", 0);
	ERR("x=", "unexpected end", 2);
	ERR(";", "empty", 1);
	ERR("x==2", "unknown", 0);
	ERR("x=1; 2+", "unexpected end", 7);
	EXACT("x=1; x", 1);
	ERR("x", "unknown", 0);                /* variables do not survive a run */
}

static void test_cli(void)
{
	SECTION("command line");
	CLI("7\n", 0, "1+2*3");
	CLI("5\n", 0, "2", "+", "3");
	CLI("5\n", 0, "2+", "3");
	CLI("-2\n", 0, "-5+3");
	CLI("-5\n", 0, "--", "-5");
	CLI("-3.14159265358979\n", 0, "-pi");
	CLI("-0.841470984807897\n", 0, "-sin", "1");
	CLI("e 0.027182818\n", 0, "--version");
	CLIE("", "usage:", 1, "-x");
	CLIE("", "1+*2\n  ^--- syntax error\n", 1, "1+*2");
	CLIE("", "1+2+3+4+5+6+7+8+9+\nunexpected end ---^\n", 1, "1+2+3+4+5+6+7+8+9+");
	CLIE("", "unknown", 1, "-xg", "255");  /* -g cannot be combined */

	SECTION("default output");
	CLI("0.3\n", 0, "0.1+0.2");
	CLI("0.333333333333333\n", 0, "1/3");
	CLI("1.4142135623731\n", 0, "sqrt 2");
	CLI("1e-25\n", 0, "1e-25");
	CLI("1e+300\n", 0, "1e300");
	CLI("9007199254740992\n", 0, "2^53");
	CLI("1e+16\n", 0, "1e16+1");                      /* rounded: not in full */
	CLI("1.23456789012346e+17\n", 0, "123456789012345677+1"); /* rounded */
	CLI("1000000000000000000\n", 0, "1e18");
	CLI("18446744073709551616\n", 0, "2^64");     /* exact, printed in full */
	CLI("3.68934881474191e+19\n", 0, "2^65");
	CLI("2432902008176640000\n", 0, "20!");
	CLI("5.10909421717094e+19\n", 0, "21!");
	CLI("0\n", 0, "-0");
	CLI("0\n", 0, "-1*0");
	CLI("inf\n", 2, "1/0");
	CLI("-inf\n", 2, "-1/0");
	CLI("nan\n", 2, "sqrt(-1)");
	CLI("nan\n", 2, "0/0");
	CLI("5\n10\n", 0, "2+3; ans*2");
	CLI("6\n", 0, "a=2; b=3; a*b");
	CLI("3\n", 0, "x=3");
	CLI("1\nnan\n", 2, "1; 0/0");
	CLIE("", "unexpected end", 1, "1; 2+");  /* nothing printed on error */

	SECTION("hex, binary, octal");
	CLI("0xff\n", 0, "-x", "255");
	CLI("0x0\n", 0, "-x", "0");
	CLI("-0xff\n", 0, "-x", "-255");
	CLI("0xffffffff\n", 0, "-x", "2^32-1");
	CLI("0x8000000000000000\n", 0, "-x", "2^63");
	CLI("0xdead_beef\n", 0, "-x", "-g", "0xdeadbeef");
	CLI("0x1_0000\n", 0, "-x", "-g", "0x10000");
	CLI("0b1010\n", 0, "-b", "10");
	CLI("0b1111_1111\n", 0, "-b", "-g", "255");
	CLI("0b1_0000_0000\n", 0, "-b", "-g", "256");
	CLI("0b1.0000.0000\n", 0, "-b", "-g.", "256");
	CLI("0o10\n", 0, "-o", "8");
	CLI("0o7_777\n", 0, "-o", "-g", "4095");
	CLI("0x1\n", 0, "-xd", "sin", "90");
	CLI("0xff\n", 0, "-o", "-x", "255");   /* last base wins */
	CLI("inf\n", 2, "-x", "1/0");
	CLIE("1.5\n", "not an integer", 0, "-x", "1.5");
	CLIE("18446744073709551616\n", "too large", 0, "-x", "2^64");

	SECTION("scientific and fixed");
	CLI("1.234e+03\n", 0, "-s", "1234");
	CLI("1.234e+03\n", 0, "-s", "-p", "3", "1234");
	CLI("0e+00\n", 0, "-s", "0");
	CLI("-1.5e-07\n", 0, "-s", "-p1", "-1.5e-7");
	CLI("3.14\n", 0, "-p", "2", "pi");
	CLI("3.142\n", 0, "-p3", "pi");
	CLI("3\n", 0, "-p0", "2.6");
	CLI("0.00\n", 0, "-p2", "-0.001");
	CLI("2.50\n", 0, "-p", "2", "2.5");
	CLI("3.00\n", 0, "-p", "2", "3");
	CLI("0.3000000000000000444\n", 0, "-p19", "0.1+0.2");  /* the real value */
	CLIE("", "-p needs", 1, "-p");
	CLIE("", "-p needs", 1, "-p", "x");
	CLIE("", "-p needs", 1, "-p", "41");

	SECTION("digit grouping");
	CLI("1,234,567\n", 0, "-g", "1234567");
	CLI("-1,234,567.5\n", 0, "-g", "-1234567.5");
	CLI("999\n", 0, "-g", "999");
	CLI("1,000\n", 0, "-g", "1000");
	CLI("100,000\n", 0, "-g", "1e5");
	CLI("1'234'567\n", 0, "-g'", "1234567");
	CLI("1.234.567\n", 0, "-g.", "1234567");
	CLI("1 234 567\n", 0, "-g ", "1234567");
	CLI("1,234.57\n", 0, "-g", "-p2", "1234.567");
	CLI("1e+20\n", 0, "-g", "1e20");
	CLI("0.333333333333333\n", 0, "-g", "1/3");
	CLI("1.234e+03\n", 0, "-g", "-s", "1234");

	SECTION("degrees option");
	CLI("0.5\n", 0, "-d", "sin", "30");
	CLI("45\n", 0, "-d", "atan", "1");

	SECTION("test mode");
	CLI("", 0, "-t", "1<2");
	CLI("", 1, "-t", "1>2");
	CLI("", 0, "-t", "5");
	CLI("", 1, "-t", "0");
	CLI("", 1, "-t", "x=0");
	CLI("", 0, "-t", "1/0");
	CLI("", 2, "-t", "0/0");
	CLIE("", "syntax error", 2, "-t", "1+*2");
	CLI("", 0, "-dt", "sin 30 == 0.5");
}

/* The EXAMPLES and README files that came with the original e */
static void test_original_examples(void)
{
	SECTION("original EXAMPLES file");
	CLI("2.71828182845905\n", 0, "e");
	CLI("2\n", 0, "1+1");
	CLI("4.60552052343747\n", 0, "log((5+3)!)");
	CLI("12.1164996111234\n", 0, "log[15!]");
	CLI("1\n", 0, "1/2+1/3+1/6");
	CLI("4.260820476357\n", 0, "e!");
	CLI("0.4\n", 0, "sin[asin[0.4]]");
	CLI("3.14159265358979\n", 0, "e^ln[pi]");
	CLI("18446744073709551616\n", 0, "2^64");

	SECTION("original README");
	VAL("3*log(pi+10!)", 3 * log10(M_PI + 3628800));
	VAL("5*log(2+3)", 5 * log10(5));
	VAL("5*log[2+3]", 5 * log10(5));
	EXACT("5e7", 5e7);
	VAL("log1+log2+log3", 0 + log2(log10(3)));  /* log2 is a function now */
	VAL("log 1+log 2+log 3", log10(6));
	/* "zero-digit numbers": the README says "e +" is 0, "e 5+" is 5 and
	   "e^" is 1. Undefined behaviour in 2001, defined in 2018, errors
	   since 2026. */
	ERR("+", "unexpected end", 1);
	ERR("5+", "unexpected end", 2);
	ERR("e^", "unexpected end", 2);
	ERR("--.+*.*^.+.--e^", "bad number", 2);
	/* other differences from the 2001 code */
	ERR("(1+2]", "expected closing bracket", 4);   /* original: 3 */
	VAL("1e[2+1]", 3 * M_E);                       /* original: 1000 */
	VAL("0.5!", sqrt(M_PI) / 2);                   /* original: 1 */
}

/* Fixes and additions of version 0.027182818 */
static void test_0027182818(void)
{
	char s[200000];
	int i;

	SECTION("gcd and lcm with nan and inf (used to hang)");
	EXACT("gcd(nan,1)", NAN);
	EXACT("gcd(1,nan)", NAN);
	EXACT("gcd(inf,2)", NAN);
	EXACT("gcd(2,-inf)", NAN);
	EXACT("lcm(1,inf)", NAN);
	EXACT("lcm(nan,4)", NAN);
	EXACT("gcd(12,18)", 6);
	EXACT("lcm(4,6)", 12);

	SECTION("ncr and npr with huge arguments (used to give 1)");
	EXACT("ncr(1e12,5e11)", INFINITY);
	EXACT("npr(1e12,3e9)", INFINITY);
	EXACT("ncr(2000,1000)", INFINITY);
	EXACT("ncr(1e300,1e300)", 1);
	EXACT("npr(5e9,1)", 5e9);
	EXACT("npr(3e9,0)", 1);
	VAL("ncr(1e10,2)", 1e10 * (1e10 - 1) / 2);
	EXACT("ncr(50,25)", 126410606437752.0);
	EXACT("npr(10,10)", 3628800);

	SECTION("nesting limit (used to crash)");
	s[0] = 0;
	for (i = 0; i < 25000; i++) strcat(s, "sqrt ");
	strcat(s, "2");
	ERR(s, "nested too deeply", -1);
	s[0] = 0;
	for (i = 0; i < E_MAXDEPTH + 1; i++) strcat(s, "-");
	strcat(s, "1");
	ERR(s, "nested too deeply", -1);
	s[0] = 0;
	for (i = 0; i < E_MAXDEPTH - 1; i++) strcat(s, "-");
	strcat(s, "1");
	EXACT(s, -1);                          /* 1999 signs: allowed */
	s[0] = 0;
	for (i = 0; i < 1500; i++) strcat(s, "(");
	strcat(s, "7");
	for (i = 0; i < 1500; i++) strcat(s, ")");
	EXACT(s, 7);
	EXACT("x=1; x", 1);                    /* the limit resets for each run */

	SECTION("round with extreme decimals");
	EXACT("round(1.5,400)", 1.5);
	EXACT("round(1e300,20)", 1e300);
	EXACT("round(5,-400)", 0);
	EXACT("round(-5,-400)", 0);
	EXACT("round(1234.5678,20)", 1234.5678);
	VAL("round(3.14159,2)", 3.14);
	EXACT("round(1234.5,-2)", 1200);
	EXACT("round(nan,2)", NAN);
	EXACT("round(inf,2)", INFINITY);

	SECTION("-p with too many digits");
	CLIE("", "-p needs", 1, "-p", "4294967298", "pi");
	CLIE("", "-p needs", 1, "-p", "123", "pi");
	CLIE("", "-p needs", 1, "-p4294967298", "pi");
	CLI("3.14159\n", 0, "-p", "05", "pi");
	CLI("3.1\n", 0, "-p1", "pi");

	SECTION("whole numbers in full only when exact");
	CLI("18446744073709551616\n", 0, "2^64");
	CLI("18446744073709551616\n", 0, "pow(2,64)");
	CLI("18446744073709551616\n", 0, "2^63*2");
	CLI("1152921504606846976\n", 0, "2^60");
	CLI("1152921504606846976\n", 0, "1Ei");
	CLI("1000000000000000000\n", 0, "10^18");
	CLI("-9223372036854775808\n", 0, "(-2)^63");
	CLI("2432902008176640000\n", 0, "20!");
	CLI("1.84467440737096e+19\n", 0, "2^64-1");   /* would be 2^64 itself */
	CLI("1.21576654590569e+19\n", 0, "3^40");     /* last digits unknown */
	CLI("3.33333333333333e+17\n", 0, "1e18/3");
	CLI("5.10909421717094e+19\n", 0, "21!");
	CLI("9007199254740992\n", 0, "2^53");
	CLI("9007199254740992\n", 0, "2^53+1");       /* up to 2^53 always */
	CLI("4503599627370497\n", 0, "2^52+1");
	CLI("0.125\n", 0, "2^-3");
	CLI("18446744073709551616\n2\n", 0, "2^64; 3-1"); /* per statement */
	CLI("1.21576654590569e+19\n2\n", 0, "3^40; 3-1");

	SECTION("pi, root and operator signs");
	VAL("2\xcf\x80", 2 * M_PI);                       /* 2pi */
	VAL("\xcf\x80", M_PI);
	VAL("\xcf\x80^2", M_PI * M_PI);
	EXACT("6\xc3\xb7" "3", 2);                       /* division sign */
	EXACT("2\xc3\x97" "3", 6);                       /* multiplication sign */
	EXACT("2\xc2\xb7" "3", 6);                       /* middle dot */
	EXACT("7\xe2\x88\x92" "2", 5);                   /* minus sign */
	EXACT("\xe2\x88\x92" "2^2", -4);                 /* also unary */
	EXACT("\xe2\x88\x9a" "16", 4);                   /* root sign */
	EXACT("\xe2\x88\x9a" "4^2", 4);                  /* like sqrt 4^2 */
	VAL("2\xe2\x88\x9a" "2", 2 * sqrt(2));
	EXACT("\xe2\x88\x9a" "(9)+1", 4);
	VAL("r=2; \xcf\x80 r^2", 4 * M_PI);
	ERR("2\xcf\x80+\xc3\xa4", "syntax error", 4);   /* byte column */
	CLIE("", "2\xcf\x80+\xc3\xa4\n   ^--- syntax error\n", 1, "2\xcf\x80+\xc3\xa4");
	CLI("0.5\n", 0, "-d", "sin(\xcf\x80/6*180/\xcf\x80)");

	SECTION("exact angles in degree mode");
	opt.degrees = 1;
	EXACT("asin 0.5", 30);
	EXACT("asin 0.5 == 30", 1);
	EXACT("acos 0.5", 60);
	EXACT("acos(-1)", 180);
	EXACT("atan 1", 45);
	EXACT("atan2(1,1)", 45);
	EXACT("atan2(1,-1)", 135);
	EXACT("atan2(-1,-1)", -135);
	EXACT("asin(sin 30)", 30);
	VAL("asin 0.3", 17.457603123722095);   /* not near a whole degree */
	reset_options();
	VAL("asin 0.5", M_PI / 6);             /* radians unchanged */

	SECTION("-s without trailing zeros");
	CLI("1e+00\n", 0, "-s", "1");
	CLI("-1.2e-04\n", 0, "-s", "-0.00012");
	CLI("1e+300\n", 0, "-s", "1e300");
	CLI("3.14159265358979e+00\n", 0, "-s", "pi");
	CLI("1.234e+03\n", 0, "-s", "-p3", "1234");
	CLI("1.00e+00\n", 0, "-s", "-p2", "1");  /* -p keeps the digits */
	CLI("inf\n", 2, "-s", "1/0");
}

static void test_help(void)
{
	char out_s[16384];
	char *argv[] = { "e", "-h", NULL };
	FILE *out = tmpfile();
	const struct func *f;
	int status;

	SECTION("help");
	status = e_run(2, argv, out, stderr);
	slurp(out, out_s, sizeof out_s);
	reset_options();
	report(status == 0, __LINE__, "-h exit status %d", status);
	for (f = funcs; f->name; f++)
	{
		char sig[40];
		snprintf(sig, sizeof sig, "%s(%s)", f->name, f->args);
		report(strstr(out_s, sig) != NULL, __LINE__, "-h does not list %s", sig);
	}
	report(strstr(out_s, "-p N") != NULL, __LINE__, "-h does not list -p");
	report(strstr(out_s, "\xcf\x80") != NULL, __LINE__, "-h does not list the pi sign");
	CLIE("", "usage:", 1, "-d");
}

int main(void)
{
	test_numbers();
	test_suffixes();
	test_operators();
	test_constants();
	test_functions();
	test_arg_limits();
	test_degrees();
	test_variables();
	test_cli();
	test_original_examples();
	test_0027182818();
	test_help();

	printf("%d tests, %d failed\n", n_tests, n_failed);
	return n_failed != 0;
}
