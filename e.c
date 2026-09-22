/* vi:set ts=2: */
/* tab size is 2 */

#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef M_E
#define M_E 2.71828182845904523536
#endif

typedef double type;  

char c;

/* Renamed to prevent global shadowing warnings with main arguments */
int g_argc, g_arg;
char **g_argv, *p;

void next()
{
	do
	{
		if (g_arg != g_argc && !*p) p = g_argv[++g_arg];
		if (g_arg != g_argc) c = *p++; else c = 0;
	}
	while (c == ' ');
}

void syntax()
{
	int tc = 0, idx = 0, g = 1;
	char *t = g_argv[g];
	
	while (1)
	{
		if (t == p) tc = idx;
		idx++;
		
		if (g != g_argc && !*t) t = g_argv[++g];
		if (g != g_argc) putchar(*t++); else break;
	}
		
	putchar('\n');
	
	if (tc > 16)
	{
		for (idx = 0; idx < tc - 16; idx++) putchar(' ');
		printf("syntax error ---^\n");
	}
	else
	{
		for (idx = 0; idx < tc; idx++) putchar(' ');
		printf("^--- syntax error\n");
	}
		
	exit(1);
}

void unknown(char *s)
{
	printf("'%s': unknown function\n", s);
	exit(1);	
}

type E();
type term();

type constant()
{
	type r = 0;
	
	while (c >= '0' && c <= '9') 
	{ 
		r = 10 * r + (c - '0'); 
		next(); 
	}
	
	if (c == '.')
	{
		type dec_p = 0.1;
		next();
		
		while (c >= '0' && c <= '9') 
		{ 
			r += dec_p * (c - '0'); 
			dec_p /= 10; 
			next(); 
		}
	}
	
	if (c == 'e' || c == 'E')
	{ 
		type m = 1;			
		next();
		if (c == '-') { m = -m; next(); } else if (c == '+') next();

		r *= pow(10, m * term());
	}
		
	return r;
}

type function()
{
	char f[32], *p_f;
	type v;
	
	p_f = f;
	/* Read letters and numbers to allow log10, log2, etc. safely bounded at 31 chars */
	while ((p_f - f) < 31 && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) 
	{ 
		*p_f++ = c; 
		next(); 
	}
	*p_f = 0;
	
	/* Constants check */
	if (!strcmp(f, "pi"))  return M_PI;
	if (!strcmp(f, "e"))   return M_E;
	if (!strcmp(f, "tau")) return M_PI * 2.0;

	/* Evaluate internal token argument */
	v = term();
	
	#define mathfunc(a, b) if (!strcmp(f, a)) return b;

	mathfunc("abs",    fabs(v));
	mathfunc("fabs",   fabs(v));
	mathfunc("floor",  floor(v));
	mathfunc("ceil",   ceil(v));
	mathfunc("round",  round(v));
	mathfunc("trunc",  trunc(v));
	mathfunc("sqrt",   sqrt(v));
	mathfunc("cbrt",   cbrt(v));
	mathfunc("exp",    exp(v));

	mathfunc("sin",    sin(v));
	mathfunc("cos",    cos(v));
	mathfunc("tan",    tan(v));
	mathfunc("asin",   asin(v));
	mathfunc("acos",   acos(v));
	mathfunc("atan",   atan(v));

	mathfunc("sinh",   sinh(v));
	mathfunc("cosh",   cosh(v));
	mathfunc("tanh",   tanh(v));
	mathfunc("asinh",  asinh(v));
	mathfunc("acosh",  acosh(v));
	mathfunc("atanh",  atanh(v));

	mathfunc("ln",     log(v));
	mathfunc("log",    log10(v)); /* Standard mapped to Base 10 */
	mathfunc("log10",  log10(v));
	mathfunc("log2",   log2(v));

	unknown(f);
	return 0;
}

type term()
{
	type m = 1.0;
		
	/* FIXED: Unary minus handler loop now safely flips multiplier signs */
	while (c == '-' || c == '+') 
	{
		if (c == '-') m = -m;
		next();
	}
		
	if (c == '(' || c == '[')
	{
		type r;
		char open_delim = c;
		char expected_close = (open_delim == '(') ? ')' : ']';
		
		next();
		r = E();
		if (c != expected_close) syntax();
			
		next();
		return m * r;
	}
	else if ((c >= '0' && c <= '9') || c == '.') 
	{
		return m * constant();
	}
	else if (c >= 'a' && c <= 'z') 
	{
		return m * function();
	}
	else 
	{
		syntax();
		return 0;
	}
}

type H()
{
	type r = term();
	
	if (c == '!') 
	{ 
		next(); 
		/* Using the built-in tgamma function handles floats and large values natively */
		r = tgamma(r + 1.0); 
	}
	return r;
}

type G()
{
	type q, r = H();
	
	while (c == '^')
	{ 
		next(); 
		q = G(); 
		r = pow(r, q); 
	}
	
	return r;
}

type F()
{
	type r = G();

	while (1)
	{
		if (c == '*') { next(); r *= G(); }
		else if (c == '/') { next(); r /= G(); }
		else if (c == '%') { next(); r = fmod(r, G()); }
		else break;
	}
	
	return r;
}

type E()
{
	type r = F();

	while (1)
	{
		if (c == '+') { next(); r += F(); }
		else if (c == '-') { next(); r -= F(); }
		else break;
	}
	
	return r;
}

type S()
{
	type r = E();
	if (c != 0) syntax();
	return r;
}

void format(type X)
{
	type i, f;
	int d;
	
	if (!isfinite(X)) { printf("%f", X); return; }
	
	f = fabs(modf(X, &i));
	
	if (X == 0.0) d = 1;
	else d = (int)floor(log10(fabs(X))) + 1;
	
	if (isfinite(f) && f != 0.0)
	{
		char *p_str, s[2000], t[64];
		int precision = 15 - d;
		
		/* Bounds protection on precision variable strings */
		if (precision < 0) precision = 0;
		if (precision > 20) precision = 20;
			
		snprintf(t, sizeof(t), "%%.%df", precision);
		snprintf(s, sizeof(s), t, f);

		/* Safe trailing zero removal string truncation */
		p_str = s; 
		while (*p_str) p_str++; 
		p_str--;
		while (p_str > s && *p_str == '0') *p_str-- = 0; 
			
		if (s[0] == '1') 
		{
			printf("%.0f", i + (X >= 0 ? 1 : -1));
		}
		else
		{			
			printf("%.0f", i);
			if (s[2] != 0) printf("%s", s + 1);
		}
	}
	else
	{
		printf("%.0f", i);
	}
}

int main(int argc_val, char **argv_val)
{
	g_argc = argc_val;
	g_argv = argv_val;
	g_arg = 1;
	
	if (g_argc < 2) 
	{
		printf("Usage: %s \"<expression>\"\n", g_argv[0]);
		return 1;
	}
	
	p = g_argv[g_arg];
	
	next();
	format(S());	
	printf("\n");
	
	return 0;
}
